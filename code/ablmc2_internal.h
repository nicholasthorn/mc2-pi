// Shared surface of the ABL native-binding translation units (ablmc2*.cpp).
//
// ablmc2.cpp owns the globals, initABL and the one ordered ABLi_addFunction list: registration order is
// state, so the list stays in one place. The exec* bindings live in ablmc2_<domain>.cpp
// (planning/future-features/FILE-SPLITS.md).
#ifndef ABLMC2_INTERNAL_H
#define ABLMC2_INTERNAL_H

#include<cfloat>

#ifndef ABL_H
#include"abl.h"
#endif

#ifndef MCLIB_H
#include"mclib.h"
#endif

#ifndef MISSION_H
#include"mission.h"
#endif

#ifndef MOVE_H
#include"move.h"
#endif

#ifndef MOVEMGR_H
#include"movemgr.h"
#endif

#ifndef GAMESOUND_H
#include"gamesound.h"
#endif

#ifndef SOUNDS_H
#include"sounds.h"
#endif

#ifndef COLLSN_H
#include"collsn.h"
#endif

#ifndef CMPONENT_H
#include"cmponent.h"
#endif

#ifndef OBJMGR_H
#include"objmgr.h"
#endif

#ifndef MOVER_H
#include"mover.h"
#endif

#ifndef MECH_H
#include"mech.h"
#endif

#ifndef GVEHICL_H
#include"gvehicl.h"
#endif

#include"train.h"

#ifndef CONTACT_H
#include"contact.h"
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

#ifndef GAMECAM_H
#include"gamecam.h"
#endif

#ifndef MULTPLYR_H
#include"multplyr.h"
#endif

#ifndef WEAPONFX_H
#include"weaponfx.h"
#endif

#ifndef TURRET_H
#include"turret.h"
#endif

#ifndef GATE_H
#include"gate.h"
#endif

#ifndef ARTLRY_H
#include"artlry.h"
#endif

#ifndef GAMELOG_H
#include"gamelog.h"
#endif

#ifndef MISSIONBEGIN_H
#include"missionbegin.h"
#endif

#ifndef LOGISTICS_H
#include"logistics.h"
#endif

#include"bldng.h"
#include"logisticsdata.h"
#include"mc2xsupport.h"
#include"msglines.h"
#include<string>
#include<vector>

// Globals defined in ablmc2.cpp (or elsewhere in the game) that the split pieces share.
extern float			MaxVisualRadius;
extern float			WeaponRange[NUM_FIRERANGES];
extern GameLog*			BugLog;
extern bool				GeneralAlarm;
extern bool 			friendlyDestroyed;
extern float			cameraLookHeight;		//mclib/camera.cpp
extern bool				neverEndingStory;		//code/mission.cpp
extern bool 			enemyDestroyed;
extern bool 			invulnerableON;		//Used for tutorials so mechs can take damage, but look like they are taking damage!  Otherwise, I'd just use NOPAIN!!
void DEBUGWINS_setGameObject (long debugObj, GameObjectPtr obj);
void DEBUGWINS_print (const char* s, long window);
extern GameObjectPtr LastCoreAttackTarget;
extern long					CurAlarm;
extern GameObjectPtr			CurContact;
extern long					CurMultiplayCode;
extern long					CurMultiplayParam;
extern GameObjectPtr			CurObject;
extern MechWarriorPtr			CurWarrior;
extern bool					TacOrderOrigin;
extern MoverPtr				moverList[256];

// The bindings, defined in the ablmc2_<domain>.cpp pieces and registered in initABL.
void execSetMovieMode (void);
void execEndMovieMode (void);
void execEndMovieNow (void);
void execQuickFade (void);
void execGetGeneralAlarm (void);
void execSetGeneralAlarm (void);
void execFadeToColor (void);
void execForceMovieEnd (void);
void execGetCameraPosition (void);
void execSetCameraPosition(void);
void execSetCameraGoalPosition (void);
void execGetCameraGoalPosition (void);
void execGetCameraRotation (void);
void execGetCameraYaw (void);
void execSetCameraRotation (void);
void execSetCameraGoalRotation (void);
void execGetCameraGoalRotation (void);
void execGetCameraZoom (void);
void execSetCameraZoom (void);
void execGetCameraGoalZoom (void);
void execSetCameraGoalZoom (void);
void execSetCameraVelocity (void);
void execGetCameraVelocity (void);
void execSetCameraGoalVelocity (void);
void execGetCameraGoalVelocity (void);
void execSetCameraLookObject (void);
void execGetCameraLookObject (void);
void execGetCameraFrameLength (void);
void execAnimationCallout (void);
void execTutorialText (void);
void execGUIIsAOEStyle (void);
void execSetInvulnerable (void);
void execFreezeGUI (void);
void execLogisticsScreenId (void);
void execLogisticsAnimationCallout (void);
void execLogisticsInCallout (void);
void execInCallout (void);
void execIsPlayingVoiceOver(void);
void execStopVoiceOver(void);
void execGetLogisticsTime(void);
void execRequestHelp (void);
void execRequestTarget (void);
void execRequestShelter (void);
void execIsGateOpen (void);
void execGetUnitStatus (void);
void execRepair (void);
void execGetFixed (void);
void execGetRepairState (void);
void execIsTeamTargeting (void);
void execIsTeamCapturing (void);
void execSendMessage (void);
void execGetMessage (void);
void execGetHomeTeam (void);
void execIsServer (void);
void execCalcPartID (void);
void execSetDebugString (void);
void execBreak (void);
void execPathExists (void);
void execConvertCoords (void);
void execSetPilotState (void);
void execGetPilotState (void);
void execGetNextPilotEvent (void);
void execSetTargetPriority (void);
void execSetDebugWindow (void);
void execDamageObject (void);
void execSetAttackRadius (void);
void execObjectChangeSides (void);
void execDistanceToObject (void);
void execDistanceToPosition (void);
void execObjectSuicide (void);
void execSetObjectHidden (void);
void execSetObjectLift (void);
void execObjectCreate (void);
void execObjectExists (void);
void execObjectStatus (void);
void execObjectStatusCount (void);
void execObjectVisible (void);
void execObjectTeam (void);
void execObjectCommander (void);
void execObjectClass(void);
void execSetTimer (void);
void execCheckTimer (void);
void execEndTimer (void);
void execSetObjectiveStatus (void);
void execCheckObjectiveStatus (void);
void execSetObjectiveType (void);
void execCheckObjectiveType (void);
void execPlayDigitalMusic (void);
void execStopMusic(void);
void execPlaySoundEffect(void);
void execPlayVideo(void);
void execSetRadio (void);
void execPlaySpeech (void);
void execPlayBetty (void);
void execGetMissionWon (void);
void execGetMissionLost (void);
void execGetObjectiveSuccess (void);
void execGetObjectiveFailed (void);
void execGetEnemyDestroyed (void);
void execGetFriendlyDestroyed (void);
void execPlayerInCombat (void);
void execGetSensorsActive (void);
void execGetCurrentMusicId (void);
void execGetMissionTuneId (void);
void execGetObjects (void);
void execOrderWait (void);
void execOrderMoveTo (void);
void execOrderMoveToObject (void);
void execOrderMoveToContact (void);
void execOrderPowerDown (void);
void execOrderPowerUp (void);
void execOrderAttackObject (void);
void execOrderAttackContact (void);
void execOrderWithdraw(void);
void execObjectInWithdrawal(void);
void execCoreMoveTo (void);
void execCoreMoveToObject (void);
void execCorePower (void);
void execCoreAttack (void);
void execCoreCapture (void);
void execCoreScan (void);
void execCoreControl (void);
void execCoreEject (void);
void execGetRelativePositionToPoint (void);
void execGetRelativePositionToObject (void);
void execGetId (void);
void execGetTime (void);
void execGetCutTime (void);
void execGetTimeLeft (void);
void execSelectObject (void);
void execSelectWarrior (void);
void execGetWarriorStatus (void);
void execGetContacts (void);
void execGetEnemyCount (void);
void execSelectContact (void);
void execIsContact (void);
void execGetContactId (void);
void execGetContactStatus (void);
void execGetContactRelativePosition (void);
void execSetTarget (void);
void execGetTarget (void);
void execGetWeaponsReady (void);
void execGetWeaponsLocked (void);
void execGetWeaponsInRange (void);
void execGetWeaponShots (void);
void execGetWeaponRanges (void);
void execGetObjectPosition (void);
void execGetIntegerMemory (void);
void execGetRealMemory (void);
void execGetAlarmTriggers (void);
void execGetChallenger (void);
void execGetTimeWithoutOrders (void);
void execGetFireRanges (void);
void execGetAttackers (void);
void execGetAttackerInfo (void);
void execSetChallenger (void);
void execSetIntegerMemory (void);
void execSetRealMemory (void);
void execHasMoveGoal (void);
void execHasMovePath (void);
void execSortWeapons (void);
void execGetVisualRange (void);
void execGetUnitMates (void);
void execGetTacOrder(void);
void execGetLastTacOrder(void);
void execTDebugString (void);
void execMCPrint (void);
void execGetMissionStatus (void);
void execAddTriggerArea (void);
void execIsTriggerAreaHit (void);
void execResetTriggerArea (void);
void execRemoveTriggerArea (void);
void execGetWeapons (void);
void execGetWeaponsStatus (void);
void execSetMoveArea (void);
void execClearTacOrder (void);
void execPlayWave (void);
void execSetWillHelp (void);
void execGetLastScan (void);
void execGetMapInfo (void);
void execIsOffMap (void);
void execSetGoalPlanning (void);
void execSetEject (void);
void execSetKeepMoving (void);
void execGetTargetRelativePosition (void);
void execGetRelativePositionToTarget (void);
void execNewDistanceToPosition (void);
void execNumEnemiesWithinRadius (void);
void execNeedsRefit (void);
void execIsRefit (void);
void execIsSelected (void);
void execHasOrderFromPlayer (void);
void execScanAreaCapture (void);
void execScanAreaRepair (void);
void execNewPower (void);
void execTeleportToPoint (void);
void execSetPartId (void);
void execSetUnitForceGroup (void);
void execGetCampaignGlobalVar (void);
void execSetCampaignGlobalVar (void);
void execToggleRepairTruck (void);
void execToggleArtilleryPiece (void);
void execToggleDeployer (void);
void execSetDeployerEnabled (void);
void execAutoScan (void);
void execAutoMedicalWithinRadius (void);
void execAutoRepairWithinRadius (void);
void execAddMoverToPlayer (void);
void execRemoveMoverFromPlayer (void);
void execSetBrain (void);
void execSetTextMsg (void);
void execHirePilot (void);
void execAddNewPilotToPlayer (void);
void execAddResourcePoints (void);
void execAddMoney (void);
void execSetSalvageCraftEnabled (void);
void execToggleSalvageCraft (void);
void execSetTxtBuildingName (void);
void execSetFixedBuildingRP (void);
void execDamageMechArmor (void);
void execDestroyMechBodyLocation (void);
void execSetMechGesture (void);
void execGetCameraAltitude (void);
void execIsVR (void);
void execSetCinematicCamera (void);
void execHoldAction (void);
void execSetCutView (void);
void execGetObjectivesStatus (void);
void execSetTrainSpeed (void);
void execGetTrainSpeed (void);
void execGetTrainCarsAlive (void);
void execSetObjectActive(void);
void execObjectTypeID (void);
void execGetTerrainObjectPartID (void);
void execInArea (void);
void execObjectRemove (void);
void execCreateInfantry (void);
void execGetSensorsWorking (void);
void execGetCurrentBRValue (void);
void execSetCurrentBRValue (void);
void execGetArmorPts (void);
void execGetMaxArmor (void);
void execGetPilotID (void);
void execGetPilotWounds (void);
void execSetPilotWounds (void);
void execGetObjectActive (void);
void execGetObjectDamage (void);
void execGetObjectDmgPts (void);
void execGetObjectMaxDmg (void);
void execSetObjectDamage (void);
void execGetGlobalValue (void);
void execSetGlobalValue (void);
void execSetObjectivePos (void);
void execSetSensorRange (void);
void execSetTonnage (void);
void execSetExplosionDamage (void);
void execSetExplosionRadius (void);
void execSetSalvage (void);
void execSetSalvageStatus (void);
void execSetAnimation (void);
void execSetRevealed (void);
void execGetSalvage (void);
void execOrderRefit (void);
void execSetCaptured (void);
void execOrderCapture (void);
void execSetCapturable (void);
void execIsCaptured (void);
void execIsCapturable (void);
void execWasEverCapturable (void);
void execSetBuildingName (void);
void execCallStrike (void);
void execCallStrikeEx (void);
void execOrderLoadElementals (void);
void execOrderDeployElementals (void);
void execAddPrisoner (void);
void execLockGateOpen (void);
void execLockGateClosed (void);
void execReleaseGateLock (void);

// Team object ids run OBJ_ID_FIRST_TEAM..OBJ_ID_LAST_TEAM (500..508), one
// more than Team::teams[MAX_TEAMS] holds: a script passing 508 must get no
// team rather than whatever follows the array
inline TeamPtr teamFromObjectId (long objectId) {

	long index = objectId - OBJ_ID_FIRST_TEAM;
	if ((index < 0) || (index >= MAX_TEAMS))
		return(NULL);
	return(Team::teams[index]);
}

//*****************************************************************************

inline signed int double2long(double _in) {

	_in+=6755399441055744.0;
	signed int out;
	memcpy(&out, &_in, sizeof(out));	// low word of the mantissa (little-endian), without type punning
	return(out);
}

//-----------------------------------------------------------------------------

inline bool isObjectId (long partId) {

	return(partId > MAX_UNIT_PART_ID);
}

//---------------------------------------------------------------------------

inline bool isUnitId (long partId) {

	return((partId >= MIN_UNIT_PART_ID) && (partId <= MAX_UNIT_PART_ID));
}

//---------------------------------------------------------------------------

inline bool isTeamId (long partId) {

	return((partId >= MIN_TEAM_PART_ID) && (partId <= MAX_TEAM_PART_ID));
}

//---------------------------------------------------------------------------

GameObjectPtr getObject (long partId, bool existsOnly = false);

inline GameObjectPtr getObject (long partId, bool existsOnly) {

	GameObjectPtr obj = NULL;
	if (partId == -1)
		obj = CurObject;
	else
		obj = ObjectManager->findByPartId(partId);
	if (existsOnly) {
		if (obj && obj->getExists())
			return(obj);
		return(NULL);
	}
	return(obj);
}

//---------------------------------------------------------------------------

inline MechWarriorPtr getWarrior (long warriorIndex) {

	if (warriorIndex == -1)
		return(CurWarrior);
	else if ((warriorIndex >= 0) && (warriorIndex < MAX_WARRIORS))
		return(MechWarrior::warriorList[warriorIndex]);
	return(NULL);
}

//---------------------------------------------------------------------------

// NULL for no object, or one with no pilot: a script can select a building
inline MechWarriorPtr currentObjectPilot (void) {

	return(CurObject ? CurObject->getPilot() : NULL);
}

//---------------------------------------------------------------------------

long getMovers (long partId, MoverPtr* list, bool existsOnly = false);

inline long getMovers (long partId, MoverPtr* list, bool existsOnly) {

	//---------------------------------------------------------------------
	// NOTE: It should be safe to assume that all objects here are movers,
	// since only movers may be members of a unit/team.
	// ALSO NOTE: If a group is referenced, we better be in a single-player
	// game (and it better be a computer-commander, which won't re-arrange
	// its groups)!

	long numObjects = 0;
	if ((partId >= OBJ_ID_FIRST_COMMANDER) && (partId <= OBJ_ID_LAST_COMMANDER))
		Fatal(3, " ABL.getMovers: bad id ");
		//numObjects = Commander::commanders[partId - OBJ_ID_FIRST_COMMANDER]->getRoster((GameObjectPtr*)list);
	else if ((partId >= OBJ_ID_FIRST_TEAM) && (partId <= OBJ_ID_LAST_TEAM)) {
		TeamPtr team = teamFromObjectId(partId);
		if (team)
			numObjects = team->getRoster((GameObjectPtr*)list, existsOnly);
		}
	else {
		for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
			MoverPtr mover = ObjectManager->getMover(i);
			if (mover && (mover->getSquadId() == partId))
				list[numObjects++] = mover;
		}
	}

	return(numObjects);
}

#endif // ABLMC2_INTERNAL_H
