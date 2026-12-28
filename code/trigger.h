//---------------------------------------------------------------------------
//
//	trigger.h - This file contains the class declaration for TriggerArea
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef TRIGGER_H
#define TRIGGER_H

#ifndef TERRAIN_H
#include"terrain.h"
#endif

#ifndef DMOVER_H
#include"dmover.h"
#endif

//#ifndef DSTD_H
#include"dstd.h"
//#endif

#include"scriptstate.h"

#include<vector>

//---------------------------------------------------------------------------

#define	MAX_TRIGGER_AREAS			16
// tiles per side of the trigger map: the largest map, wolfman-MC2X's
// 300x300 (stock maps are at most 120, MAX_MAP_CELL_WIDTH / 3 is 240)
#define	TRIGGER_MAP_TILES			300

typedef enum {
	TRIGGER_AREA_NONE,
	TRIGGER_AREA_MOVER,
	TRIGGER_AREA_TEAM,
	TRIGGER_AREA_GROUP,
	TRIGGER_AREA_COMMANDER,
	NUM_TRIGGER_AREA_TYPES
} TriggerAreaType;

typedef struct {
	char	type;
	long	param;
	long	dim[4];
	bool	hit;
} TriggerArea;

class TriggerAreaManager {

	public:

		TriggerArea				triggerAreas[MAX_TRIGGER_AREAS];
		unsigned char			map[TRIGGER_MAP_TILES][TRIGGER_MAP_TILES];
		
	public:

		void init (void) {
			for (long i = 0; i < MAX_TRIGGER_AREAS; i++)
				triggerAreas[i].type = TRIGGER_AREA_NONE;
			for (long r = 0; r < TRIGGER_MAP_TILES; r++)
				for (long c = 0; c < TRIGGER_MAP_TILES; c++)
					map[r][c] = 0;
		}

		TriggerAreaManager (void) {
			init();
		}

		void destroy (void);

		~TriggerAreaManager (void) {
			destroy();
		}

		long add (long ULrow, long ULcol, long LRrow, long LRcol, long type, long param);

		void remove (long areaHandle);

		void reset (long areaHandle);

		bool isHit (long areaHandle);

		void setHit (MoverPtr mover);

		// The areas for a save, and back: each under its own number, as the
		// scripts know it. One with a number or type outside the table is left out.
		std::vector<mc2::save::ScriptState::Trigger> areas (void) const;

		void restore (const std::vector<mc2::save::ScriptState::Trigger>& saved);

	private:

		void fillMap (const long dim[4], long areaHandle);
};
// End of TriggerAreaManager


//---------------------------------------------------------------------------
#endif

