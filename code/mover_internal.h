// Shared surface of the Mover translation units (mover*.cpp).
//
// mover.cpp keeps the tuning globals and tables plus the small Mover accessors; the rest of the
// Mover implementation is split by responsibility (planning/future-features/FILE-SPLITS.md).
#ifndef MOVER_INTERNAL_H
#define MOVER_INTERNAL_H

#ifndef MCLIB_h
#include"mclib.h"
#endif

#ifndef GAMEOBJ_H
#include"gameobj.h"
#endif

#ifndef OBJMGR_H
#include"objmgr.h"
#endif

#ifndef MOVER_H
#include"mover.h"
#endif

#include"movemgr.h"

#ifndef MOVE_H
#include"move.h"
#endif

#ifndef MECH_H
#include"mech.h"
#endif

#ifndef GVEHICL_H
#include"gvehicl.h"
#endif

#ifndef MECH3D_H
#include"mech3d.h"
#endif

#ifndef CMPONENT_H
#include"cmponent.h"
#endif

#ifndef WARRIOR_H
#include"warrior.h"
#endif

#ifdef USE_DEBRIS
#ifndef DEBRIS_H
#include"debris.h"
#endif
#endif

#ifndef GAMELOG_H
#include"gamelog.h"
#endif

#ifndef TACORDR_H
#include"tacordr.h"
#endif

#ifndef GAMESOUND_H
#include"gamesound.h"
#endif

//#ifndef SOUNDSYS_H
#include"soundsys.h"
//#endif

//#ifndef SOUNDS_H
#include"sounds.h"
//#endif

#ifndef COLLSN_H
#include"collsn.h"
#endif

#ifndef MECHCLASS_H
#include"mechclass.h"
#endif

#ifndef UNITDESG_H
#include"unitdesg.h"
#endif

#ifndef MULTPLYR_H
#include"multplyr.h"
#endif

#ifndef TEAM_H
#include"team.h"
#endif

#ifndef COMNDR_H
#include"comndr.h"
#endif

#ifndef GROUP_H
#include"group.h"
#endif

#ifndef CONTACT_H
#include"contact.h"
#endif

#ifndef TRIGGER_H
#include"trigger.h"
#endif

#ifndef MISSION_H
#include"mission.h"
#endif

#ifndef LOGISTICSPILOT_H
#include"logisticspilot.h"
#endif
#include<utils/str_bounded.h>

// Globals defined in mover.cpp (or elsewhere in the game) that the split pieces share.
#define	GOALMAP_CELL_DIM	61
extern long					SimpleMovePathRange;
extern long					GroupMoveTrailLen[2];
extern long		tileMulMAPCELL_DIM[MAX_MAP_CELL_WIDTH];
extern long					RamObjectWID;
extern MoveMapPtr			PathFindMap[2/*NUM_PATHMAPS*/];
extern float				DefaultAttackRadius;
extern float WeaponFireModifiers[NUM_WEAPONFIRE_MODIFIERS];
extern void DebugWeaponFireChunk (WeaponFireChunkPtr chunk1, WeaponFireChunkPtr chunk2, GameObjectPtr attacker);
extern unsigned long		NextIdNumber;
extern bool					friendlyDestroyed;
#ifdef USE_SOUNDS
extern bool					enemyDestroyed;
#endif
extern TeamPtr				homeTeam;
extern bool					JumpOnBlocked;
extern bool					FindingEscapePath;
extern float				RankVersusChassisCombatModifier[NUM_WARRIOR_RANKS][NUM_MECH_CLASSES];
extern float				WarriorRankScale[NUM_WARRIOR_RANKS];
extern const char *			SpecialtySkillsTable[NUM_SPECIALTY_SKILLS];
extern float				MovementUpdateFrequency;
extern float				CombatUpdateFrequency;
extern float				CommandUpdateFrequency;
extern float				PilotCheckUpdateFrequency;
extern long					PilotCheckModifierTable[2];
extern long					MechSalvageChance;
extern float				MapCellDiagonal;
extern long NumLocationCriticalSpaces[NUM_BODY_LOCATIONS];
extern GlobalMapPtr			GlobalMoveMap[3];
extern long adjCellTable[MAPCELL_DIM * MAPCELL_DIM][8][4];
extern bool useUnlimitedAmmo;
extern bool CantBlowSalvage;
extern char* ExceptionGameMsg;
extern char ChunkDebugMsg[5120];
extern char OverlayIsBridge[NUM_OVERLAY_TYPES];
extern bool friendlyDestroyed;
extern bool enemyDestroyed;
extern GameLog* CombatLog;
extern long DebugMovePathType;
extern float WeaponHeatCheckDelay;
extern const char ProfessionalismOffsetTable[NUM_OFFSET_RANGES][2];
extern const char DecorumOffsetTable[NUM_OFFSET_RANGES][2];
extern const char AmmoConservationModifiers[2][2];
extern float MoveTimeOut;
extern float MoveYieldTime;
extern long DefaultMechJumpCost;
extern char SensorSkillMoveRange[4];
extern float SensorSkillMoveFactor[8];
extern float worldUnitsPerMeter;
extern bool InitWayPath;
extern __int64 MCTimeCalcGoal1Update;
extern __int64 MCTimeCalcGoal2Update;
extern __int64 MCTimeCalcGoal3Update;
extern __int64 MCTimeCalcGoal4Update;
extern __int64 MCTimeCalcGoal5Update;
#ifdef LAB_ONLY
extern __int64 MCTimeCalcGoal6Update;
#endif
#define	MOVECHUNK_CELLPOS_BITS		9
#define	MOVECHUNK_NUMSTEPS_BITS		2
#define	MOVECHUNK_RUN_BITS			1
#define	MOVECHUNK_MOVING_BITS		1
#define	MOVECHUNK_STEP_BITS			3

#define	MOVECHUNK_CELLPOS_MASK		0x000001FF
#define MOVECHUNK_NUMSTEPS_MASK		0x00000003
#define	MOVECHUNK_RUN_MASK			0x00000001
#define	MOVECHUNK_MOVING_MASK		0x00000001
#define	MOVECHUNK_STEP_MASK			0x00000007

#define	MOVECHUNK_NUM_STEPS			3
extern long AimedFireAbort;
extern long AimedFireHitTable[3];
extern long AntiMissileSystemStats[2][2];
extern float ArmShotModifier;
extern char AttitudeEffect[NUM_ATTITUDES][6];
extern bool CalcValidAreaTable;
extern long ClusterSizeLRM;
extern long ClusterSizeSRM;
extern WeaponFireChunk CurMoverWeaponFireChunk;
extern float DamageRateFrequency;
extern float						DelayedOrderTime;
extern float DisableAttackModifier;
extern float DisableGunneryModifier;
extern float FireArc[3];
extern float GroundVehiclePivotYawMultiplier;
extern float						GroupOrderGoalOffset;
extern float HeadShotModifier;
extern float KillSkill[6];
extern float LegShotModifier;
extern long						MaxMoveGoalChecks;
extern float MaxStationaryTime;
extern float MaxTimeRevealed;
extern bool OptimalRangePointInRange[NUM_WEAPON_RANGE_TYPES][3];
extern float OptimalRangePoints[NUM_WEAPON_RANGE_TYPES];
extern unsigned char OptimalRangeTieTable[32];
extern float PilotCheckHalfRate;
extern float PilotingCheckFactor;
extern float SalvageAttackModifier;
extern float SensorBaseChance;
extern float SensorBlockingObjectModifier;
extern float SensorBlockingTerrain[2];
extern float SensorHeatMultiplier;
extern float SensorRangeModifier[4][2];
extern float SensorShutDownMechModifier;
extern float SensorSizeModifier[3][2];
extern float SensorSkill;
extern float SensorSkillFactor;
extern float SkillSuccess[4];
extern float SkillTry[4];
extern long StatusChunkUnpackErr;
extern long TargetRolo;
extern float WeaponHit;
extern float WeaponRange[NUM_FIRERANGES];
extern float WeaponRanges[NUM_WEAPON_RANGE_TYPES][2];
extern float						WeaponSpecialistModifier;
extern long						goalMap[GOALMAP_CELL_DIM * GOALMAP_CELL_DIM];
extern char						goalMapRowCol[GOALMAP_CELL_DIM * GOALMAP_CELL_DIM][2];
extern long						goalMapRowStart[GOALMAP_CELL_DIM];
extern long hitLevel[2];
extern GameObjectPtr DebugGameObject[3];

// Chunk dumps defined in mover_diag.cpp, called from mover_chunks.cpp.
void DebugMoveChunk (MoverPtr mover, MoveChunkPtr chunk1, MoveChunkPtr chunk2);
void DebugStatusChunk (MoverPtr mover, StatusChunkPtr chunk1, StatusChunkPtr chunk2);

#endif // MOVER_INTERNAL_H
