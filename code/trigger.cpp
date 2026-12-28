//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef TRIGGER_H
#include"trigger.h"
#endif

#ifndef MOVER_H
#include"mover.h"
#endif

//***************************************************************************

//---------------------------------------------------------------------------

void TriggerAreaManager::destroy (void) {
}

//---------------------------------------------------------------------------

// Keeps a trigger area's tile range inside the map array: the old bounds
// checks were gosASSERTs, off in release builds.
static void clampTileDims (long tileDims[4]) {
	for (long i = 0; i < 4; i++) {
		if (tileDims[i] < 0)
			tileDims[i] = 0;
		if (tileDims[i] > TRIGGER_MAP_TILES)
			tileDims[i] = TRIGGER_MAP_TILES;
	}
}

//---------------------------------------------------------------------------

void TriggerAreaManager::fillMap (const long dim[4], long areaHandle) {

	long tileDims[4];
	tileDims[0] = dim[0] / 3;
	tileDims[1] = dim[1] / 3 + 1;
	tileDims[2] = dim[2] / 3;
	tileDims[3] = dim[3] / 3 + 1;
	clampTileDims(tileDims);
	for (long r = tileDims[0]; r < tileDims[2]; r++)
		for (long c = tileDims[1]; c < tileDims[3]; c++) {
			//assert((map[r][c] == 0) || (map[r][c] == i), i," Duplicate Trigger ");
			map[r][c] = areaHandle;
		}
}

//---------------------------------------------------------------------------

long TriggerAreaManager::add (long ULrow, long ULcol, long LRrow, long LRcol, long type, long param) {

    int i;
	for (i = 1; i < MAX_TRIGGER_AREAS; i++)
		if (triggerAreas[i].type == TRIGGER_AREA_NONE)
			break;
	if (i < MAX_TRIGGER_AREAS) {
		triggerAreas[i].dim[0] = ULrow;
		triggerAreas[i].dim[1] = ULcol;
		triggerAreas[i].dim[2] = LRrow;
		triggerAreas[i].dim[3] = LRcol;
		triggerAreas[i].type = type;
		triggerAreas[i].param = param;
		triggerAreas[i].hit = false;

		fillMap(triggerAreas[i].dim, i);
		return(i);
	}
	return(0);
}

//---------------------------------------------------------------------------

// The handle comes from ABL: one outside the table is ignored (remaster
// e71cbad67). Handle 0 is "no area" (map cells hold 0 for none).
static bool triggerHandleValid (long areaHandle) {

	return((areaHandle > 0) && (areaHandle < MAX_TRIGGER_AREAS));
}

void TriggerAreaManager::remove (long areaHandle) {

	if (!triggerHandleValid(areaHandle))
		return;
	if (triggerAreas[areaHandle].type == TRIGGER_AREA_NONE)
		return;

	long tileDims[4];
	tileDims[0] = triggerAreas[areaHandle].dim[0] / 3;
	tileDims[1] = triggerAreas[areaHandle].dim[1] / 3 + 1;
	tileDims[2] = triggerAreas[areaHandle].dim[2] / 3;
	tileDims[3] = triggerAreas[areaHandle].dim[3] / 3 + 1;
	clampTileDims(tileDims);
	for (long r = tileDims[0]; r < tileDims[2]; r++)
		for (long c = tileDims[1]; c < tileDims[3]; c++)
			if (map[r][c] == areaHandle)
				map[r][c] = 0;
	triggerAreas[areaHandle].type = TRIGGER_AREA_NONE;
	triggerAreas[areaHandle].hit = false;
}

//---------------------------------------------------------------------------

void TriggerAreaManager::reset (long areaHandle) {

	if (!triggerHandleValid(areaHandle))
		return;
	triggerAreas[areaHandle].hit = false;
}

//---------------------------------------------------------------------------

bool TriggerAreaManager::isHit (long areaHandle) {

	if (!triggerHandleValid(areaHandle))
		return(false);
	if (triggerAreas[areaHandle].type == TRIGGER_AREA_NONE)
		return(false);
	return(triggerAreas[areaHandle].hit);
}

//---------------------------------------------------------------------------

std::vector<mc2::save::ScriptState::Trigger> TriggerAreaManager::areas (void) const {

	std::vector<mc2::save::ScriptState::Trigger> saved;
	for (long i = 1; i < MAX_TRIGGER_AREAS; i++) {
		const TriggerArea& area = triggerAreas[i];
		if (area.type != TRIGGER_AREA_NONE)
			saved.push_back({i, area.type, area.param, {area.dim[0], area.dim[1], area.dim[2], area.dim[3]}, area.hit});
	}
	return(saved);
}

//---------------------------------------------------------------------------

void TriggerAreaManager::restore (const std::vector<mc2::save::ScriptState::Trigger>& saved) {

	init();
	for (const mc2::save::ScriptState::Trigger& from : saved) {
		if (!triggerHandleValid(from.area) || (from.type <= TRIGGER_AREA_NONE) || (from.type >= NUM_TRIGGER_AREA_TYPES))
			continue;
		TriggerArea& area = triggerAreas[from.area];
		area.type = from.type;
		area.param = from.param;
		for (long d = 0; d < 4; d++)
			area.dim[d] = from.dim[d];
		area.hit = from.hit;
		fillMap(area.dim, from.area);
	}
}

//---------------------------------------------------------------------------
void DEBUGWINS_print (char* s, long window);

void TriggerAreaManager::setHit (MoverPtr mover) {

#if 1
	for (long i = 0; i < MAX_TRIGGER_AREAS; i++) {
		if (triggerAreas[i].type == TRIGGER_AREA_NONE)
			continue;
		if (mover->cellPositionRow >= triggerAreas[i].dim[0])
			if (mover->cellPositionRow < triggerAreas[i].dim[2])
				if (mover->cellPositionCol >= triggerAreas[i].dim[1])
					if (mover->cellPositionCol < triggerAreas[i].dim[3])
						switch (triggerAreas[i].type) {
							case TRIGGER_AREA_MOVER:
								if (triggerAreas[i].param > 0) {
									if (mover->getWatchID() == triggerAreas[i].param)
										triggerAreas[i].hit = true;
									}
								else
									triggerAreas[i].hit = true;
								break;
							case TRIGGER_AREA_TEAM:
								if (mover->getTeamId() == triggerAreas[i].param) {
									triggerAreas[i].hit = true;
								//sprintf(s, "AREA HIT: %d", i);
								//DEBUGWINS_print(s, 0);
								}
								break;
							case TRIGGER_AREA_GROUP:
								if (mover->getGroupId() == triggerAreas[i].param)
									triggerAreas[i].hit = true;
								break;
							case TRIGGER_AREA_COMMANDER:
								if (mover->getCommanderId() == triggerAreas[i].param)
									triggerAreas[i].hit = true;
								break;
						}
	}
#else
	long areaHandle = map[mover->cellPositionRow / 3][mover->cellPositionCol / 3];
	if (areaHandle > 0) {
		switch (triggerAreas[areaHandle].type) {
			case TRIGGER_AREA_MOVER:
				if (triggerAreas[areaHandle].param > 0) {
					if (mover->getWatchID() == triggerAreas[areaHandle].param)
						triggerAreas[areaHandle].hit = true;
					}
				else
					triggerAreas[areaHandle].hit = true;
				break;
			case TRIGGER_AREA_TEAM:
				if (mover->getTeamId() == triggerAreas[areaHandle].param)
					triggerAreas[areaHandle].hit = true;
				break;
			case TRIGGER_AREA_GROUP:
				if (mover->getGroupId() == triggerAreas[areaHandle].param)
					triggerAreas[areaHandle].hit = true;
				break;
			case TRIGGER_AREA_COMMANDER:
				if (mover->getCommanderId() == triggerAreas[areaHandle].param)
					triggerAreas[areaHandle].hit = true;
				break;
		}
	}
#endif
}

//***************************************************************************
