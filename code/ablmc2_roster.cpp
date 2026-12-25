// ABL bindings: debug print, trigger areas, scans, refit, the player's roster and pilots, brains, money and resources.
// Declared in ablmc2_internal.h with the other bindings; registered in initABL (ablmc2.cpp).
#include "ablmc2_internal.h"
#include "abl_list.h"
#include "utils/mc2log.h"
#include "gos_presentation.h"

//*****************************************************************************

// tdebugstring(string): a debug print, from the Vulkan remaster
// (ablmc2_roster.cpp at c5bc87466), to the ABL debug window like
// setdebugstring. Magic's corebrain library 1.45 calls it with
// "[MAGIC_ATTACK] tactic=<n>" on every attack decision; stock brains never
// do. Theirs also copies those lines to stderr; ours waits for the logging
// facade (REMASTER-ALIGNMENT.md step 11).
void execTDebugString (void) {

	const char* s = ABLi_popCharPtr();
	if (s)
		DEBUGWINS_print(s, 0);
}

//*****************************************************************************

void execMCPrint (void) {

	ABLStackItem value;
	ABLi_popAnything(&value);
	char s[256];
	switch (value.type) {
		case ABL_STACKITEM_CHAR:
			sprintf(s, "char=%c", value.data.character);
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_INTEGER:
			sprintf(s, "int=%d", value.data.integer);
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_REAL:
			sprintf(s, "real=%.2f", value.data.real);
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_BOOLEAN:
			sprintf(s, "bool=%s", value.data.boolean ? "true" : "false");
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_CHAR_PTR:
			snprintf(s,sizeof(s), "char*=%s", (char*)value.data.characterPtr);
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_INTEGER_PTR:
			sprintf(s, "int*=%d,%d,%d", value.data.integerPtr[0], value.data.integerPtr[1], value.data.integerPtr[2]);
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_REAL_PTR:
			sprintf(s, "real*=%.2f,%.2f,%.2f", value.data.realPtr[0], value.data.realPtr[1], value.data.realPtr[2]);
			DEBUGWINS_print(s, 0);
			break;
		case ABL_STACKITEM_BOOLEAN_PTR:
			sprintf(s, "bool*=%d,%d,%d", value.data.booleanPtr[0], value.data.booleanPtr[1], value.data.booleanPtr[2]);
			DEBUGWINS_print(s, 0);
			break;	
	}
}

//*****************************************************************************

void execGetMissionStatus (void) {

	ABLi_pushInteger(mission->getStatus());
}

//*****************************************************************************

void execAddTriggerArea (void) {

	long ULrow = ABLi_popInteger();
	long ULcol = ABLi_popInteger();
	long LRrow = ABLi_popInteger();
	long LRcol = ABLi_popInteger();
	long type = ABLi_popInteger();
	long param = ABLi_popInteger();

	long handle = Mover::triggerAreaMgr->add(ULrow, ULcol, LRrow, LRcol, type, param);
	if (handle == 0)
		Fatal(0, " Too many Trigger Areas ");
	ABLi_pushInteger(handle);
}

//*****************************************************************************

void execIsTriggerAreaHit (void) {

	long handle = ABLi_popInteger();
	ABLi_pushBoolean(Mover::triggerAreaMgr->isHit(handle));
}

//*****************************************************************************

void execResetTriggerArea (void) {

	long handle = ABLi_popInteger();
	Mover::triggerAreaMgr->reset(handle);
}

//*****************************************************************************

void execRemoveTriggerArea (void) {

	long handle = ABLi_popInteger();
	Mover::triggerAreaMgr->remove(handle);
}

//*****************************************************************************

void execGetWeapons (void) {

	int* scriptList = ABLi_popIntegerPtr();
	// the brains declare a 20-entry list and a unit can carry more weapons (abl_list.h)
	const long listBytes = ABLi_lastPointerSize();
	long infoType = ABLi_popInteger();

	int weaponList[MAX_MOVER_INVENTORY_ITEMS] = {};
	long numWpns = 0;
	if (CurObject->isMover()) {
		MoverPtr mover = (MoverPtr)CurObject;
		switch (infoType) {
			case 0: {
				for (long curWeapon = mover->numOther; curWeapon < (mover->numOther + mover->numWeapons); curWeapon++)
					weaponList[numWpns++] = mover->inventory[curWeapon].masterID;
				}
				break;
			case 1: {
				for (long curWeapon = mover->numOther; curWeapon < (mover->numOther + mover->numWeapons); curWeapon++) {
					if (!mover->inventory[curWeapon].disabled && (mover->getWeaponShots(curWeapon) > 0))
						weaponList[numWpns++] = mover->inventory[curWeapon].masterID;
				}
				#ifdef BUGLOG
				if ((numWpns != mover->numFunctionalWeapons) && BugLog) {
					char s[50];
					snprintf(s,sizeof(s), "[%.2f] ablmc2.execGetWeapons: numWpns != numFunctionalWeapons (%05d)%s", scenarioTime, mover->getPartId(), mover->getName());
					BugLog->write(s);
					BugLog->write(" ");
				}
				#endif
				}
				break;
		}
	}
	const long given = mc2::abl::giveList(scriptList, listBytes, weaponList, numWpns);
	if (given < numWpns)
		MC2_LOG_ONCE(Ai, Warn, "getweapons: {} weapons, the script's list holds {} (said once)", numWpns, given);
	ABLi_pushInteger(given);
}

//*****************************************************************************

void execGetWeaponsStatus (void) {

	int* weaponList = ABLi_popIntegerPtr();

	long status = 0;
	if (CurObject && CurObject->isMover()) {
		MoverPtr mover = (MoverPtr)CurObject;
		status = mover->getPilot()->getWeaponsStatus(weaponList);
	}
	ABLi_pushInteger(status);
}

//*****************************************************************************

void execSetMoveArea (void) {

	float* center = ABLi_popRealPtr();
	float radius = ABLi_popReal();

	if (CurObject->isMover()) {
		glm::vec3 loc;
		loc.x = center[0];
		loc.y = center[1];
		loc.z =  land->getTerrainElevation(loc);
		((MoverPtr)CurObject)->moveCenter = loc;
		((MoverPtr)CurObject)->moveRadius = radius;
	}
}

//*****************************************************************************

void execClearTacOrder (void) {

	if (CurObject)
		CurObject->getPilot()->clearCurTacOrder();
}

//*****************************************************************************

void execPlayWave (void) {

	char* fileName = ABLi_popCharPtr();
	long type = ABLi_popInteger();

	soundSystem->playSupportSample(-1, fileName);

	ABLi_pushInteger(0);
}

//*****************************************************************************

void execSetWillHelp (void) {

	bool willHelp = ABLi_popBoolean();

	bool wasHelping = CurWarrior->getWillHelp();
	CurWarrior->setWillHelp(willHelp);

	ABLi_pushInteger(wasHelping);
}

//*****************************************************************************

void execGetLastScan (void) {

	GameObjectPtr lastScanTarget = ObjectManager->getByWatchID(CurWarrior->getCoreScanTargetWID());
	long lastScanTargetID = 0;
	if (lastScanTarget)
		lastScanTargetID = lastScanTarget->getPartId();

	ABLi_pushInteger(lastScanTargetID);
}

//*****************************************************************************

void execGetMapInfo (void) {

	int* mapInfo = ABLi_popIntegerPtr();

	mapInfo[0] = GameMap->getHeight();
	mapInfo[1] = GameMap->getWidth();
}

//*****************************************************************************

void execIsOffMap (void) {

	float* worldPos = ABLi_popRealPtr();

	glm::vec3 pos;
	pos.x = worldPos[0];
	pos.y = worldPos[1];
	if (pos.x > 999000) {
		if (CurObject)
			pos = CurObject->getPosition();
		else {
			ABLi_pushBoolean(false);
			return;
		}
	}
	int row, col;
	land->worldToCell(pos, row, col);
	ABLi_pushBoolean(GameMap->getOffMap(row, col) ? true : false);
}

//*****************************************************************************

void execSetGoalPlanning (void) {

	bool setting = ABLi_popBoolean();

	bool oldSetting = false;
	if (CurObject) {
		oldSetting = ((MoverPtr)CurObject)->getPilot()->getUseGoalPlan();
		((MoverPtr)CurObject)->getPilot()->setUseGoalPlan(setting);
		if (oldSetting != setting)
			((MoverPtr)CurObject)->getPilot()->setMainGoal(GOAL_ACTION_NONE, NULL, NULL, -1.0);
	}
	ABLi_pushBoolean(oldSetting);
}

//*****************************************************************************

void execSetEject (void) {

	bool setting = ABLi_popBoolean();

	bool oldSetting = false;
	if (CurObject) {
		oldSetting = ((MoverPtr)CurObject)->getPilot()->getEscapesThruEjection();
		((MoverPtr)CurObject)->getPilot()->setEscapesThruEjection(setting);
	}
	ABLi_pushBoolean(oldSetting);
}

//*****************************************************************************

void execSetKeepMoving (void) {

	bool setting = ABLi_popBoolean();

	bool oldSetting = false;
	if (CurObject) {
		oldSetting = ((MoverPtr)CurObject)->getPilot()->getKeepMoving();
		((MoverPtr)CurObject)->getPilot()->setKeepMoving(setting);
	}
	ABLi_pushBoolean(oldSetting);
}

//*****************************************************************************
// MechCommander Omnitech commands
//
// The base brains Omnitech ships (corebrain.abx, warriors/pbrain.abl), which
// every Omnitech mission loads, call these. Written from the descriptions
// in the 6.28 changelog (version.txt) and how the brains use them; see
// planning/future-features/MOD-COMPAT.md. Stock missions never call them.
//*****************************************************************************

// Movers of other teams within radiusMeters of obj that are still fighting.
static long countEnemiesWithin (GameObjectPtr obj, float radiusMeters) {

	long count = 0;
	glm::vec3 pos = obj->getPosition();
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || (mover == obj) || !mover->getExistsAndAwake() || mover->isDisabled() || mover->isDestroyed())
			continue;
		if (!mover->getTeam() || !obj->isEnemy(mover->getTeam()))
			continue;
		if (mover->distanceFrom(pos) <= radiusMeters)
			count++;
	}
	return(count);
}

//*****************************************************************************

void execGetTargetRelativePosition (void) {

	//-----------------------------------------------------
	//	GET TARGET RELATIVE POSITION function (Omnitech):
	//		Like getcontactrelativeposition, for a given object.
	//		PARAMS:	integer				target id
	//				@real				set to the range (meters)
	//				@real				set to the angle (degrees)
	//		RETURN: integer				error code
	//-----------------------------------------------------

	long targetId = ABLi_popInteger();
	float* range = ABLi_popRealPtr();
	float* angle = ABLi_popRealPtr();

	*range = -1.0;
	*angle = 0.0;

	long result = 1;
	GameObjectPtr target = getObject(targetId);
	if (target && CurObject) {
		*range = CurObject->distanceFrom(target->getPosition());
		*angle = CurObject->relFacingTo(target->getPosition());
		result = NO_ERR;
	}

	ABLi_pushInteger(result);
}

//*****************************************************************************

void execGetRelativePositionToTarget (void) {

	//-----------------------------------------------------
	//	GET RELATIVE POSITION TO TARGET function (Omnitech):
	//		A point on the line from the current object to the
	//		target, distance meters from the target, found the way
	//		Mover::relativePosition finds a passable cell.
	//		PARAMS:	integer				target id
	//				real				distance from target (meters)
	//				integer				relativePosition flags
	//				real[3]				new point
	//		RETURN: NONE (point untouched if there is no answer)
	//-----------------------------------------------------

	long targetId = ABLi_popInteger();
	float distance = ABLi_popReal();
	long flags = ABLi_popInteger();
	float* newPoint = ABLi_popRealPtr();

	GameObjectPtr target = getObject(targetId);
	if (target && CurObject && CurObject->isMover()) {
		glm::vec3 targetPos = target->getPosition();
		float range = CurObject->distanceFrom(targetPos);
		float angle = CurObject->relFacingTo(targetPos);
		glm::vec3 pos = ((MoverPtr)CurObject)->relativePosition(angle, range - distance, flags);
		newPoint[0] = pos.x;
		newPoint[1] = pos.y;
		newPoint[2] = pos.z;
	}
}

//*****************************************************************************

void execNewDistanceToPosition (void) {

	//-----------------------------------------------------
	//	NEW DISTANCE TO POSITION function (Omnitech):
	//		distancetoposition for a single object (x/y only).
	//		Omnitech does not document how it differs; the brains
	//		compare the result with meters, as here.
	//		PARAMS:	integer				object id (-1 = self)
	//				real[3]				position
	//		RETURN: real				distance (meters), -1 if none
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	float* coordList = ABLi_popRealPtr();

	float result = -1.0;
	GameObjectPtr obj = getObject(objectId);
	if (obj) {
		glm::vec3 position1 = obj->getPosition();
		glm::vec3 position2(position1);
		if (!isnan(coordList[0]))
			position2.x = coordList[0];
		if (!isnan(coordList[1]))
			position2.y = coordList[1];
		glm::vec3 resultVector;
		resultVector = position2 - position1;
		result = glm::length(resultVector) * metersPerWorldUnit;
	}
	ABLi_pushReal(result);
}

//*****************************************************************************

void execNumEnemiesWithinRadius (void) {

	//-----------------------------------------------------
	//	NUM ENEMIES WITHIN RADIUS function (Omnitech):
	//		PARAMS:	integer				object id (-1 = self)
	//				integer or real		radius (meters)
	//		RETURN: integer				enemy movers within radius
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	float radius = ABLi_popIntegerReal();

	long result = 0;
	GameObjectPtr obj = getObject(objectId);
	if (obj)
		result = countEnemiesWithin(obj, radius);
	ABLi_pushInteger(result);
}

//*****************************************************************************

void execNeedsRefit (void) {

	// NEEDS REFIT function (Omnitech): true if the current mover needs refit.
	bool result = false;
	if (CurObject && CurObject->isMover())
		result = ((MoverPtr)CurObject)->needsRefit();
	ABLi_pushBoolean(result);
}

//*****************************************************************************

void execIsRefit (void) {

	// IS REFIT function (Omnitech): true if the current mover is a refit vehicle.
	bool result = false;
	if (CurObject && CurObject->isMover())
		result = ((MoverPtr)CurObject)->isRefit();
	ABLi_pushBoolean(result);
}

//*****************************************************************************

void execIsSelected (void) {

	// IS SELECTED function (Omnitech): true if the player has the current
	// unit selected; pbrain leaves selected units to the player.
	bool result = false;
	if (CurObject)
		result = CurObject->isSelected();
	ABLi_pushBoolean(result);
}

//*****************************************************************************

void execHasOrderFromPlayer (void) {

	// HAS ORDER FROM PLAYER function (Omnitech): true if the current
	// warrior's tactical order was given by the player.
	bool result = false;
	if (CurWarrior) {
		TacticalOrderPtr order = CurWarrior->getCurTacOrder();
		result = order && (order->code != TACTICAL_ORDER_NONE) && (order->origin == ORDER_ORIGIN_PLAYER);
	}
	ABLi_pushBoolean(result);
}

//*****************************************************************************

void execScanAreaCapture (void) {

	//-----------------------------------------------------
	//	SCAN AREA CAPTURE function (Omnitech):
	//		The current mech is ordered to capture the nearest
	//		captureable building within radius.
	//		PARAMS:	integer or real		radius (meters)
	//		RETURN: integer				1 if an order was given, else 0
	//-----------------------------------------------------

	float radius = ABLi_popIntegerReal();

	long result = 0;
	if (CurObject && CurObject->isMover() && CurWarrior) {
		BuildingPtr best = NULL;
		float bestDistance = radius;
		for (long i = 0; i < ObjectManager->getNumBuildings(); i++) {
			BuildingPtr bldg = ObjectManager->getBuilding(i);
			if (!bldg || !bldg->isCaptureable(CurObject->getTeamId()))
				continue;
			float distance = CurObject->distanceFrom(bldg->getPosition());
			if (distance <= bestDistance) {
				bestDistance = distance;
				best = bldg;
			}
		}
		if (best) {
			CurWarrior->orderCapture(ORDER_ORIGIN_SELF, best);
			result = 1;
		}
	}
	ABLi_pushInteger(result);
}

//*****************************************************************************

void execScanAreaRepair (void) {

	//-----------------------------------------------------
	//	SCAN AREA REPAIR function (Omnitech):
	//		The current mover is ordered to the nearest friendly
	//		repair bay within radius that has refit points left.
	//		PARAMS:	integer or real		radius (meters)
	//		RETURN: integer				1 if an order was given, else 0
	//-----------------------------------------------------

	float radius = ABLi_popIntegerReal();

	long result = 0;
	if (CurObject && CurObject->isMover() && CurWarrior && ((MoverPtr)CurObject)->needsRefit()) {
		BuildingPtr best = NULL;
		float bestDistance = radius;
		for (long i = 0; i < ObjectManager->getNumBuildings(); i++) {
			BuildingPtr bldg = ObjectManager->getBuilding(i);
			if (!bldg || bldg->isDestroyed() || !bldg->getFlag(OBJECT_FLAG_CANREFIT) || !bldg->getFlag(OBJECT_FLAG_MECHBAY))
				continue;
			if (!bldg->getTeam() || !CurObject->isFriendly(bldg->getTeam()) || (bldg->getRefitPoints() <= 0.0))
				continue;
			float distance = CurObject->distanceFrom(bldg->getPosition());
			if (distance <= bestDistance) {
				bestDistance = distance;
				best = bldg;
			}
		}
		if (best) {
			CurWarrior->orderGetFixed(ORDER_ORIGIN_SELF, best);
			result = 1;
		}
	}
	ABLi_pushInteger(result);
}

//*****************************************************************************

//*****************************************************************************
// wolfman-MC2X commands its shipped missions call (R70 and REAP3; see
// planning/future-features/MC2X-COMPAT.md). Written from MC2X's scripting
// manual (MC2X Advanced Scripting Options.pdf) and the scripts' usage, on
// stock engine calls; MC2X's source is not public.
//*****************************************************************************

// Campaign variables 0 to 4 (getcampaignglobalvar / setcampaignglobalvar),
// saved with the campaign (code/campaignglobals.cpp). The shipped scripts
// also ask for index 5, which reads 0.
#include "campaignglobals.h"

void execNewPower (void) {

	//-----------------------------------------------------
	//	NEW POWER order: powers a unit up or down. Stock takes
	//		newpower(boolean) for the calling unit; wolfman-MC2X's
	//		mission scripts also call newpower(part id, boolean)
	//		for another unit (optional parameters, "?|b").
	//		PARAMS:	[integer	part id (-1 = self)]
	//				boolean		up
	//		RETURN: integer		1 when done (the order's result)
	//-----------------------------------------------------

	ABLStackItem first;
	ABLi_popAnything(&first);
	long partId = -1;
	bool up = false;
	if (ABLi_moreParams()) {
		if (first.type == ABL_STACKITEM_INTEGER)
			partId = first.data.integer;
		up = ABLi_popBoolean();
	}
	else if (first.type == ABL_STACKITEM_BOOLEAN)
		up = first.data.boolean;
	else if (first.type == ABL_STACKITEM_INTEGER)
		up = (first.data.integer != 0);

	if (ABLi_getSkipOrder()) {
		ABLi_pushInteger(1);
		return;
	}

	MechWarriorPtr warrior = CurWarrior;
	if (partId != -1) {
		GameObjectPtr obj = getObject(partId);
		warrior = obj ? obj->getPilot() : NULL;
	}
	long result = 0;
	if (warrior)
		result = warrior->corePower(up);
	ABLi_pushInteger(result);
}

//-----------------------------------------------------------------------------

void execTeleportToPoint (void) {

	//-----------------------------------------------------
	//	TELEPORT TO POINT (MC2X): moves a unit to a position at
	//		once (on the ground there), through the mover's own
	//		teleport, applied in its next update.
	//		PARAMS:	integer		part id (-1 = self)
	//				real[3]		position (x, y, z; z is ignored)
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	float* point = ABLi_popRealPtr();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover() || !point || !land)
		return;
	glm::vec3 position;
	position.x = point[0];
	position.y = point[1];
	position.z = 0.0f;
	// a position off the map would put the mover outside the move maps
	if (!Terrain::IsValidTerrainPosition(position))
		return;
	position.z = land->getTerrainElevation(position);
	((MoverPtr)obj)->setTeleportPosition(position);
}

//-----------------------------------------------------------------------------

void execSetPartId (void) {

	//-----------------------------------------------------
	//	SET PART ID (MC2X): gives a unit a new part id, so scripts
	//		can name units a dropship brought in (3330, 3331...).
	//		Movers only, within the mover id range.
	//		PARAMS:	integer		unit's part id (-1 = self)
	//				integer		new part id
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	long newPartId = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover())
		return;
	if ((newPartId < MIN_MOVER_PART_ID) || (newPartId > MAX_MOVER_PART_ID))
		return;
	// an id another unit has would make every later command on it ambiguous
	GameObjectPtr holder = ObjectManager->findByPartId(newPartId);
	if (holder && (holder != obj))
		return;
	obj->setPartId(newPartId);
}

//-----------------------------------------------------------------------------

void execSetUnitForceGroup (void) {

	//-----------------------------------------------------
	//	SET UNIT FORCE GROUP (MC2X): puts a unit in one of the
	//		player's selection groups (Ctrl + number).
	//		PARAMS:	integer		part id (-1 = self)
	//				integer		group, 1 to 9 (0 also works: key 0)
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	long group = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover() || (group < 0) || (group > 9))
		return;
	((MoverPtr)obj)->addToUnitGroup(group);
}

//-----------------------------------------------------------------------------

void execGetCampaignGlobalVar (void) {

	//-----------------------------------------------------
	//	GET CAMPAIGN GLOBAL VAR (MC2X)
	//		PARAMS:	integer		index, 0 to 4
	//		RETURN: integer		its value (0 for any other index)
	//-----------------------------------------------------

	long index = ABLi_popInteger();
	ABLi_pushInteger(campaignglobals::get(index));
}

void execSetCampaignGlobalVar (void) {

	//-----------------------------------------------------
	//	SET CAMPAIGN GLOBAL VAR (MC2X)
	//		PARAMS:	integer		index, 0 to 4
	//				integer		value
	//		RETURN: NONE
	//-----------------------------------------------------

	long index = ABLi_popInteger();
	long value = ABLi_popInteger();
	campaignglobals::set(index, (int)value);
}

//-----------------------------------------------------------------------------

void execToggleRepairTruck (void) {

	// TOGGLE REPAIR TRUCK (MC2X): flips the repair truck support option for
	// the rest of the mission, as togglesalvagecraft does the salvage craft.
	if (LogisticsData::instance)
		LogisticsData::instance->repairTruckOverride = LogisticsData::instance->canHaveRepairTruck() ? 0 : 1;
}

void execToggleArtilleryPiece (void) {

	// TOGGLE ARTILLERY PIECE (MC2X): the same for the artillery piece.
	if (LogisticsData::instance)
		LogisticsData::instance->artilleryPieceOverride = LogisticsData::instance->canHaveArtilleryPiece() ? 0 : 1;
}

//-----------------------------------------------------------------------------

void execToggleDeployer (void) {

	// TOGGLE DEPLOYER (MC2X): flips MC2X's Deployer support button for the
	// rest of the mission, as togglerepairtruck does the repair truck.
	if (LogisticsData::instance)
		LogisticsData::instance->deployerOverride = LogisticsData::instance->canHaveMC2XSupport(mc2xsupport::kDeployer) ? 0 : 1;
}

void execSetDeployerEnabled (void) {

	// SET DEPLOYER ENABLED (MC2X): see toggledeployer.
	bool enabled = ABLi_popBoolean();
	if (LogisticsData::instance)
		LogisticsData::instance->deployerOverride = enabled ? 1 : 0;
}

//-----------------------------------------------------------------------------

void execAutoScan (void) {

	// AUTOSCAN (MC2X): true when the player turned on MC2X's AutoScan
	// option (its idle units repair and capture on their own). This game has
	// no such option, so false, MC2X's default.
	ABLi_pushBoolean(false);
}

//-----------------------------------------------------------------------------

void execAutoMedicalWithinRadius (void) {

	//-----------------------------------------------------
	//	AUTO MEDICAL WITHIN RADIUS (MC2X): with no enemies within
	//		the radius, heals the wounds of the pilots of friendly
	//		units within it. MC2X's player brain calls it for refit
	//		vehicles, only with its AutoScan option on (autoscan).
	//		PARAMS:	integer				unit's part id (-1 = self)
	//				integer or real		radius (meters)
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	float radius = ABLi_popIntegerReal();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover())
		return;
	if (countEnemiesWithin(obj, radius) > 0)
		return;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || !mover->getExistsAndAwake() || mover->isDestroyed())
			continue;
		if (!mover->getTeam() || !obj->isFriendly(mover->getTeam()))
			continue;
		if (obj->distanceFrom(mover->getPosition()) > radius)
			continue;
		MechWarriorPtr pilot = mover->getPilot();
		if (pilot && (pilot->getStatus() == WARRIOR_STATUS_NORMAL) && (pilot->getWounds() > 0.0f))
			pilot->setWounds(0.0f);
	}
}

void execAutoRepairWithinRadius (void) {

	//-----------------------------------------------------
	//	AUTO REPAIR WITHIN RADIUS function (Omnitech):
	//		If no enemies are within radius, the refit vehicle is
	//		ordered to refit the nearest friendly mech within radius
	//		that needs it. Does nothing while it is already refitting.
	//		PARAMS:	integer				refit vehicle id (-1 = self)
	//				integer or real		radius (meters)
	//		RETURN: NONE
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	float radius = ABLi_popIntegerReal();

	GameObjectPtr obj = getObject(objectId);
	if (!obj || !obj->isMover() || !((MoverPtr)obj)->isRefit())
		return;
	MechWarriorPtr pilot = obj->getPilot();
	if (!pilot || (pilot->getCurTacOrder()->code == TACTICAL_ORDER_REFIT))
		return;
	if (countEnemiesWithin(obj, radius) > 0)
		return;

	MoverPtr best = NULL;
	float bestDistance = radius;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || (mover == obj) || (mover->getObjectClass() != BATTLEMECH) || !mover->getExistsAndAwake() || mover->isDestroyed())
			continue;
		if (!mover->getTeam() || !obj->isFriendly(mover->getTeam()) || !mover->needsRefit())
			continue;
		float distance = obj->distanceFrom(mover->getPosition());
		if (distance <= bestDistance) {
			bestDistance = distance;
			best = mover;
		}
	}
	if (best)
		pilot->orderRefit(ORDER_ORIGIN_SELF, best);
}

//*****************************************************************************
// More MechCommander Omnitech commands, used by its own campaigns (mw2_*,
// a_*, e_*, ...). Written from the 6.28 changelog (version.txt) and the
// missions' usage, on stock engine calls; no Omnitech code.
//*****************************************************************************

// Brain changes (setbrain, addmovertoplayer's switch to pbrain, and the new
// pilot and brain of addnewpilottoplayer) are queued: compiling a brain
// resets the ABL compiler's globals, and the unit asking may be running the
// brain being replaced. Mission::update applies the queue before any script
// runs that frame.
struct QueuedBrain {
	GameObjectWatchID	who;
	char				name[64];
	char				pilot[64];		// a new pilot's file name, or empty
};
static std::vector<QueuedBrain> QueuedBrains;

static void queueBrain (GameObjectPtr obj, const char* name, const char* pilot = NULL) {

	if (!obj || !name || !name[0])
		return;
	QueuedBrain q;
	if ((strlen(name) >= sizeof(q.name)) || (pilot && (strlen(pilot) >= sizeof(q.pilot)))) {
		fprintf(stderr, "setbrain: brain or pilot name too long (%s, %s); part %ld unchanged\n",
			name, pilot ? pilot : "", obj->getPartId());
		return;
	}
	q.who = obj->getWatchID();
	strncpy(q.name, name, sizeof(q.name) - 1);
	q.name[sizeof(q.name) - 1] = '\0';
	strncpy(q.pilot, pilot ? pilot : "", sizeof(q.pilot) - 1);
	q.pilot[sizeof(q.pilot) - 1] = '\0';
	QueuedBrains.push_back(q);
}

// addnewpilottoplayer: a new pilot from its file, with a brain, in a mover.
// The pilot joins the mover's team, the force bar shows the new picture, and
// a player's new pilot joins the campaign roster (Omnitech's "DO NOT add
// pilots used in the campaign before" warns that their record is replaced).
static void applyNewPilot (MoverPtr mover, const char* pilotName, const char* brainName) {

	FullPathFileName pilotFile;
	pilotFile.init(warriorPath, pilotName, ".fit");
	FullPathFileName brainFile;
	brainFile.init(warriorPath, brainName, ".abl");
	if (!fileExists(pilotFile) || !fileExists(brainFile)) {
		fprintf(stderr, "addnewpilottoplayer: no pilot %s or brain %s\n", (const char*)pilotFile, (const char*)brainFile);
		return;
	}
	const bool players = (mover->getCommanderId() == Commander::home->getId());
	if (players)
		mission->missionInterface->removeMover(mover);
	mover->loadPilot(pilotName, brainName, NULL);
	if (mover->getPilot() && mover->getTeam())
		mover->getPilot()->setTeam(mover->getTeam());
	if (players) {
		mission->missionInterface->addMover(mover);
		if (LogisticsData::instance && !LogisticsData::instance->hirePilot(pilotName))
			fprintf(stderr, "addnewpilottoplayer: %s is not in pilots.csv, not on the roster after the mission\n", pilotName);
	}
	fprintf(stderr, "addnewpilottoplayer: part %ld now has %s, running %s\n", mover->getPartId(), pilotName, brainName);
}

void ablClearQueuedBrains (void) {

	QueuedBrains.clear();
}

void ablApplyQueuedBrains (void) {

	if (QueuedBrains.empty())
		return;
	std::vector<QueuedBrain> todo;
	todo.swap(QueuedBrains);
	for (size_t i = 0; i < todo.size(); i++) {
		GameObjectPtr obj = ObjectManager->getByWatchID(todo[i].who);
		if (todo[i].pilot[0]) {
			if (obj && obj->isMover() && !MPlayer)
				applyNewPilot((MoverPtr)obj, todo[i].pilot, todo[i].name);
			continue;
		}
		MechWarriorPtr pilot = obj ? obj->getPilot() : NULL;
		if (!pilot)
			continue;
		FullPathFileName brainFile;
		brainFile.init(warriorPath, todo[i].name, ".abl");
		if (!fileExists(brainFile)) {
			fprintf(stderr, "setbrain: no brain %s\n", (const char*)brainFile);
			continue;
		}
		long numErrors = 0, numLinesProcessed = 0;
		long handle = ABLi_preProcess(brainFile, &numErrors, &numLinesProcessed);
		if (handle < 0)
			continue;
		pilot->setBrainName(todo[i].name);
		pilot->setBrain(handle);
		fprintf(stderr, "setbrain: part %ld now runs %s\n", obj->getPartId(), todo[i].name);
	}
}

// Moves a mover to another team and commander: the steps of the stock
// GameObjectManager::tradeMover (team with its sensor and pilot, roster,
// group, mover lists), without marking it salvage or resetting its watch
// ID, plus the player's force bar. Single player only (multiplayer rosters
// are not kept here).
static void moveMoverToForce (MoverPtr mover, long teamId, long commanderId) {

	if (MPlayer ||
		(teamId < 0) || (teamId >= Team::numTeams) || !Team::teams[teamId] ||
		(commanderId < 0) || (commanderId >= Commander::numCommanders))
		return;
	// Its target goes while it is still on its old side. A pilot under the
	// home commander counts itself among its target's attackers
	// (MechWarrior::setLastTarget), so one that changed sides with a target
	// would later take off a count it never added (an Assert: the game
	// ends), or leave one it did.
	if (mover->getPilot())
		mover->getPilot()->setLastTarget(nullptr);
	// ControlGui only takes the home commander's units off the force bar
	mission->missionInterface->removeMover(mover);
	mover->setSelected(false);
	if (mover->getGroup())
		mover->getGroup()->remove(mover);
	// setup = true adds the sensor and pilot to the new team; it also takes
	// the mover off its old team's roster
	mover->setTeamId(teamId, true);
	Team::teams[teamId]->addToRoster(mover);
	mover->setCommanderId(commanderId);
	ObjectManager->modifyMoverLists(mover, MOVERLIST_TRADE);
	// orders and alarms from its old side (the new brain sets its own)
	if (mover->getPilot()) {
		mover->getPilot()->clearAlarms();
		mover->getPilot()->clearCurTacOrder();
	}
	// CONTROL_AI on either side, as every unit a mission file loads, the
	// player's own included: it runs the pilot's brain and the player's
	// orders. CONTROL_PLAYER is the 2001 keyboard debug mode, which runs
	// neither, so a unit under it never moves.
	mover->setControl(CONTROL_AI);
	if (commanderId == Commander::home->getId()) {
		mover->setLocalMoverId(0);
		mission->missionInterface->addMover(mover);
		mover->setOnGUI(true);
	}
}

void execAddMoverToPlayer (void) {

	//-----------------------------------------------------
	//	ADD MOVER TO PLAYER (Omnitech):
	//		Switches a mech or vehicle to the given team and
	//		commander (0, 0 = the player; 0, 2 = allied), adding
	//		it to the player's force, and gives it pbrain.
	//		PARAMS:	integer		part id
	//				integer		team id
	//				integer		commander id
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	long teamId = ABLi_popInteger();
	long commanderId = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover())
		return;
	moveMoverToForce((MoverPtr)obj, teamId, commanderId);
	queueBrain(obj, "pbrain");
}

void execRemoveMoverFromPlayer (void) {

	//-----------------------------------------------------
	//	REMOVE MOVER FROM PLAYER (Omnitech):
	//		Takes one of the player's mechs or vehicles off the
	//		player's force: it joins the first allied commander's
	//		force on the player's team (computer controlled).
	//		PARAMS:	integer		part id
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover() || (obj->getCommanderId() != Commander::home->getId()))
		return;
	long ally = -1;
	for (long i = 0; i < Commander::numCommanders; i++)
		if ((i != Commander::home->getId()) && Commander::commanders[i] &&
			(Commander::commanders[i]->getTeam() == Team::home)) {
			ally = i;
			break;
		}
	if (ally >= 0)
		moveMoverToForce((MoverPtr)obj, Team::home->getId(), ally);
	else
		fprintf(stderr, "removemoverfromplayer: no allied commander on the player's team; part %ld stays\n", partId);
}

void execSetBrain (void) {

	//-----------------------------------------------------
	//	SET BRAIN (Omnitech):
	//		Gives a unit a new brain (file name without .abl, from
	//		the warrior brains folder). Applied before the next
	//		frame's scripts run.
	//		PARAMS:	integer		part id
	//				char[]		brain name
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	char* brainName = ABLi_popCharPtr();

	queueBrain(getObject(partId), brainName);
}

void execSetTextMsg (void) {

	//-----------------------------------------------------
	//	SET TEXT MSG, SET LARGE MSG (Omnitech):
	//		Shows text in the mission's message lines; '*' starts a
	//		new line, and a line longer than a message line holds
	//		goes on in the next. Mode 1 (a box that waits for Enter)
	//		and the duration are not implemented: every message
	//		shows like mode 0, for the message lines' own time.
	//		setlargemsg (Omnitech's large message box) shows the same
	//		way.
	//		PARAMS:	integer		mode (0 timed, 1 wait for Enter)
	//				char[]		text
	//				integer		seconds (mode 0)
	//		RETURN: NONE
	//-----------------------------------------------------

	ABLi_popInteger();
	char* text = ABLi_popCharPtr();
	ABLi_popInteger();

	if (!text || !mission || !mission->missionInterface)
		return;
	// ControlGui chat lines hold 511 characters (ChatInfo::message)
	const std::vector<std::string> lines = msglines::split(text, 511);
	for (size_t i = 0; i < lines.size(); i++)
		mission->missionInterface->getControlGui()->setChatText("", lines[i].c_str(), 0x00ffffff, 0);
}

void execHirePilot (void) {

	//-----------------------------------------------------
	//	HIRE PILOT (Omnitech): puts a pilot (file name, as in
	//		pilots.csv) on the player's roster for the rest of
	//		the campaign.
	//		PARAMS:	char[]		pilot file name
	//		RETURN: NONE
	//-----------------------------------------------------

	char* pilotName = ABLi_popCharPtr();
	if (MPlayer || !LogisticsData::instance || !pilotName)
		return;
	if (LogisticsData::instance->hirePilot(pilotName))
		fprintf(stderr, "hirepilot: %s joins the roster\n", pilotName);
	else
		fprintf(stderr, "hirepilot: no pilot %s in pilots.csv\n", pilotName);
}

void execAddNewPilotToPlayer (void) {

	//-----------------------------------------------------
	//	ADD NEW PILOT TO PLAYER (Omnitech): a new pilot from
	//		its file, with a brain, in one of the player's units
	//		(applyNewPilot). Applied before the next frame's
	//		scripts run.
	//		PARAMS:	integer		part id
	//				char[]		pilot file name
	//				char[]		brain name
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	char* pilotName = ABLi_popCharPtr();
	char* brainName = ABLi_popCharPtr();

	GameObjectPtr obj = getObject(partId);
	if (!obj || !obj->isMover() || !pilotName || !pilotName[0])
		return;
	if (!brainName || !brainName[0]) {
		fprintf(stderr, "addnewpilottoplayer: no brain given for %s, using pbrain\n", pilotName);
		brainName = (char*)"pbrain";
	}
	queueBrain(obj, brainName, pilotName);
}

void execAddResourcePoints (void) {

	//-----------------------------------------------------
	//	ADD RESOURCE POINTS (Omnitech): + or -, for the mission.
	//		PARAMS:	integer		points
	//		RETURN: NONE
	//-----------------------------------------------------

	long points = ABLi_popInteger();
	if (LogisticsData::instance)
		LogisticsData::instance->addResourcePoints(points);
}

void execAddMoney (void) {

	//-----------------------------------------------------
	//	ADD MONEY (Omnitech): C-Bills, + or -.
	//		PARAMS:	integer		amount
	//		RETURN: NONE
	//-----------------------------------------------------

	long amount = ABLi_popInteger();
	if (LogisticsData::instance)
		LogisticsData::instance->addCBills(amount);
}

void execSetSalvageCraftEnabled (void) {

	//-----------------------------------------------------
	//	SET SALVAGE CRAFT ENABLED (Omnitech): the salvage craft
	//		support option for the rest of the mission.
	//		PARAMS:	boolean		enabled
	//		RETURN: NONE
	//-----------------------------------------------------

	bool enabled = ABLi_popBoolean();
	if (LogisticsData::instance)
		LogisticsData::instance->salvageCraftOverride = enabled ? 1 : 0;
}

void execToggleSalvageCraft (void) {

	//-----------------------------------------------------
	//	TOGGLE SALVAGE CRAFT (Omnitech): flips the salvage craft
	//		support option.
	//		PARAMS:	NONE
	//		RETURN: NONE
	//-----------------------------------------------------

	if (LogisticsData::instance)
		LogisticsData::instance->salvageCraftOverride = LogisticsData::instance->canHaveSalavageCraft() ? 0 : 1;
}

void execSetTxtBuildingName (void) {

	//-----------------------------------------------------
	//	SET TXT BUILDING NAME (Omnitech): a building's displayed
	//		name, as text (Omnitech also takes turrets and gates;
	//		not done here).
	//		PARAMS:	integer		building id
	//				char[]		name
	//		RETURN: NONE
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	char* name = ABLi_popCharPtr();

	GameObjectPtr obj = getObject(objectId);
	if (obj && (obj->getObjectClass() == BUILDING))
		((BuildingPtr)obj)->setCustomName(name);
}

void execSetFixedBuildingRP (void) {

	//-----------------------------------------------------
	//	SET FIXED BUILDING RP (Omnitech): resource points a
	//		building gives when captured; makes it capturable.
	//		PARAMS:	integer		building id
	//				integer		resource points
	//		RETURN: NONE
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	long points = ABLi_popInteger();

	GameObjectPtr obj = getObject(objectId);
	if (obj && (obj->getObjectClass() == BUILDING))
		((BuildingPtr)obj)->setFixedResourcePoints(points);
}

void execDamageMechArmor (void) {

	//-----------------------------------------------------
	//	DAMAGE MECH ARMOR (Omnitech): random damage to every
	//		front armor location of a mech (up to its current
	//		armor there).
	//		PARAMS:	integer		mech part id
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || (obj->getObjectClass() != BATTLEMECH))
		return;
	BattleMechPtr mech = (BattleMechPtr)obj;
	for (long loc = MECH_ARMOR_LOCATION_HEAD; loc <= MECH_ARMOR_LOCATION_RLEG; loc++) {
		long current = (long)mech->armor[loc].curArmor;
		if (current > 0)
			mech->armor[loc].curArmor -= (float)RandomNumber(current + 1);
	}
}

void execDestroyMechBodyLocation (void) {

	//-----------------------------------------------------
	//	DESTROY MECH BODY LOCATION (Omnitech):
	//		PARAMS:	integer		mech part id
	//				integer		location (0 head, 1 ctorso, 2 ltorso,
	//							3 rtorso, 4 larm, 5 rarm, 6 lleg, 7 rleg)
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	long location = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || (obj->getObjectClass() != BATTLEMECH) || obj->isDestroyed() ||
		(location < MECH_BODY_LOCATION_HEAD) || (location >= NUM_MECH_BODY_LOCATIONS))
		return;
	((BattleMechPtr)obj)->destroyBodyLocation(location);
}

void execSetMechGesture (void) {

	//-----------------------------------------------------
	//	SET MECH GESTURE (Omnitech): poses a disabled mech;
	//		ignored for others, except with the cinematic camera (staged
	//		cutscene shots), which poses any mech. The id is taken as a mech state
	//		goal (MECH_STATE_*: 7 fallen forward, 8 fallen
	//		backward): Omnitech documents "7 (fallen backward)",
	//		which matches the states, not the gesture table (where
	//		7 is running). The appearance animates into it.
	//		PARAMS:	integer		mech part id
	//				integer		state id (0 to 9)
	//		RETURN: NONE
	//-----------------------------------------------------

	long partId = ABLi_popInteger();
	long state = ABLi_popInteger();

	GameObjectPtr obj = getObject(partId);
	if (!obj || (obj->getObjectClass() != BATTLEMECH) || !(obj->isDisabled() || Camera::isCinematic()) ||
		(state < MECH_STATE_PARKED) || (state > MECH_STATE_LIMPING_RIGHT) || !obj->getAppearance())
		return;
	obj->getAppearance()->setGestureGoal(state);
}

//*****************************************************************************

void execGetCameraAltitude (void) {

	//-----------------------------------------------------
	//	GET CAMERA ALTITUDE: the camera's distance from its look-at
	//		point, which getCameraRotation leaves at 0 (stock scripts
	//		restore that 0, and their view comes back at the nearest
	//		zoom: kept). setCameraRotation's third value takes it back.
	//		PARAMS:	NONE
	//		RETURN: real		the distance, in world units
	//-----------------------------------------------------

	ABLi_pushReal(eye ? eye->cameraAltitude : 0.0f);
}

//*****************************************************************************

void execIsVR (void) {

	//-----------------------------------------------------
	//	IS VR: true in the headset, where the player's head is the
	//		camera and a cut that moves it moves the player
	//		(planning/future-features/INGAME-CUTSCENES.md).
	//		PARAMS:	NONE
	//		RETURN: boolean
	//-----------------------------------------------------

	ABLi_pushBoolean(gos_GetPresentation().trackedView);
}

//*****************************************************************************

void execSetCinematicCamera (void) {

	//-----------------------------------------------------
	//	SET CINEMATIC CAMERA: on for a cut's staged shots near the
	//		ground (Camera::setCinematic): a 20 m near plane, a 25 m
	//		distance floor, the camera kept 8 m over the ground under
	//		it (the player's lift is higher), setCameraPosition's
	//		z as the look-at point's height above the ground, no unit
	//		bars in movie mode, setMechGesture on any mech. EndMovieMode
	//		turns it off; give the player's view back before then.
	//		PARAMS:	boolean		on
	//		RETURN: NONE
	//-----------------------------------------------------

	Camera::setCinematic(ABLi_popBoolean());
}

//*****************************************************************************

void execHoldAction (void) {

	//-----------------------------------------------------
	//	HOLD ACTION: the battle stands still under a cut: units, shots,
	//		sensors and the mission's clock, not the camera, the script
	//		or its voices. Time the cut with getCutTime. It lasts until
	//		it is turned off or movie mode ends; not in multiplayer.
	//		PARAMS:	boolean		on
	//		RETURN: NONE
	//-----------------------------------------------------

	Mission::actionHeld = ABLi_popBoolean();
}

//*****************************************************************************

void execSetCutView (void) {

	//-----------------------------------------------------
	//	SET CUT VIEW: in the headset, a cut seen at full size also by a
	//		player who has the battle on the tabletop, where it would be
	//		far away. Switch while the picture is black. EndMovieMode
	//		turns it off.
	//		PARAMS:	boolean		on
	//		RETURN: NONE
	//-----------------------------------------------------

	gos_SetVRCutView(ABLi_popBoolean());
}

//*****************************************************************************

void execGetCameraYaw (void) {

	//-----------------------------------------------------
	//	GET CAMERA YAW: the yaw (setCameraRotation) that puts the
	//		camera, looking at one point, on the side of it another
	//		point is: a shot of a unit from its enemy's side.
	//		PARAMS:	real[3]		the point looked at
	//				real[3]		the point on the camera's side
	//		RETURN: real		degrees, 0 to 360 (0 north, 90 west)
	//-----------------------------------------------------

	float* at = ABLi_popRealPtr();
	float* side = ABLi_popRealPtr();
	float yaw = atan2f(at[0] - side[0], side[1] - at[1]) * RADS_TO_DEGREES;
	ABLi_pushReal((yaw < 0.0f) ? (yaw + 360.0f) : yaw);
}

//*****************************************************************************

void execGetObjectivesStatus (void) {

	//-----------------------------------------------------
	//	GET OBJECTIVES STATUS: the player's objectives as the engine
	//		judges them to end the mission (CObjectives::Status):
	//		0 undetermined, 1 won, 2 lost. A script that sees 1 or 2
	//		and returns -1 holds the ending (Mission::update) while
	//		it plays a cut (INGAME-CUTSCENES.md). The stock
	//		getMissionStatus answers only once the 5 s countdown
	//		to the end has started, too late to hold it.
	//		PARAMS:	NONE
	//		RETURN: integer
	//-----------------------------------------------------

	//the same guards Mission::update applies before it ends a mission on
	//the objectives: a mission with no primary objectives, a never-ending
	//one (the tutorials) or multiplayer is never won or lost here
	long status = 0;
	if (!MPlayer && !neverEndingStory && Team::home && (Team::home->objectives.Count() >= 1) &&
		(Team::home->numPrimaryObjectives > 0))
		status = static_cast<long>(Team::home->objectives.Status());
	ABLi_pushInteger(status);
}

