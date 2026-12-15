// Shared surface of the group.cpp translation units (group.cpp, group_{goals,orders}.cpp).
//
// group.cpp keeps the group membership and selection methods and the copy / init; the goal-cell search and the
// order handling are split out (planning/future-features/FILE-SPLITS.md).
#ifndef GROUP_INTERNAL_H
#define GROUP_INTERNAL_H

#ifndef MCLIB_H
#include"mclib.h"
#endif

#ifndef GROUP_H
#include"group.h"
#endif

#ifndef GAMEOBJ_H
#include"gameobj.h"
#endif

#ifndef MOVER_H
#include"mover.h"
#endif

#ifndef OBJMGR_H
#include"objmgr.h"
#endif

#ifndef GVEHICL_H
#include"gvehicl.h"
#endif

#ifndef UNITDESG_H
#include"unitdesg.h"
#endif

#ifndef TACORDR_H
#include"tacordr.h"
#endif

#ifndef MOVE_H
#include"move.h"
#endif
#include"groupgoals.h"
#include"formation.h"
#include"mc2xunits.h"
#include"team.h"
#include<utils/str_bounded.h>

// Globals defined elsewhere in the game that the split pieces share.
extern float	DelayedOrderTime;
extern long		tileMulMAPCELL_DIM[MAX_MAP_CELL_WIDTH];
extern char OverlayIsBridge[NUM_OVERLAY_TYPES];

#endif // GROUP_INTERNAL_H
