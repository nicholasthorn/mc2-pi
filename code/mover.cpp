//******************************************************************************************
//
//	mover.cpp - This file contains the Mover Class code
//
//	MechCommander 2
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include "mover_internal.h"
#include "game_rules.h"
#include "weapon_ranges.h"

//--------
// DEFINES

//--------
// GLOBALS


long						MaxMoveGoalChecks = 60;
float						DelayedOrderTime = 1.0;
float						GroupOrderGoalOffset = 127.0;

//BaseObjectPtr				MoverRoster[MAX_MOVER_PART_ID - MIN_MOVER_PART_ID + 1];

long						goalMap[GOALMAP_CELL_DIM * GOALMAP_CELL_DIM];
long						goalMapRowStart[GOALMAP_CELL_DIM] = {
								-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
								-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
								-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
								-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1
							};
char						goalMapRowCol[GOALMAP_CELL_DIM * GOALMAP_CELL_DIM][2];
long						Mover::numMovers = 0;
SortListPtr					Mover::sortList = NULL;



//--------
// EXTERNS

//extern ObjectMapPtr			GameObjectMap;



//extern float				FireOddsTable[NUM_FIREODDS];
float WeaponFireModifiers[NUM_WEAPONFIRE_MODIFIERS] = {
	0.0,		// Short Range To Target
	-10.0,		// Medium Range To Target
	-20.0,		// Long Range To Target
	-98.0,		// Aimed Shot To Head
	-85.0,		// Aimed Shot To Torso
	-88.0,		// Aimed Shot To Arm/Leg
	50.0,		// Target is Stationary
	0.0,		// Green/Light
	-5.0,		// Green/Medium
	-15.0,		// Green/Heavy
	-25.0,		// Green/Assault
	5.0,		// Regular/Light
	0.0,		// Regular/Medium
	-5.0,		// Regular/Heavy
	-15.0,		// Regular/Assault
	10.0,		// Veteran/Light
	5.0,		// Veteran/Medium
	0.0,		// Veteran/Heavy
	-5.0,		// Veteran/Assault
	15.0,		// Elite/Light
	10.0,		// Elite/Medium
	5.0,		// Elite/Heavy
	0.0,		// Elite/Assault
	0.0,
	0.0,
	0.0,
	0.0,
	0.0,
	0.0,
	0.0
};


float						WeaponSpecialistModifier = 20.0f;

//extern float				ElementalTargetNoJumpDistance;

//extern long OverlayWeightIndex[NUM_OVERLAY_TYPES];





long TargetRolo = -1;
WeaponFireChunk CurMoverWeaponFireChunk;



float GroundVehiclePivotYawMultiplier = 0.25;



//**********************************************************************************

float Mover::newThreatMultiplier = 3.0;
float Mover::marginOfError[2] = {5.0, 10.0};
float Mover::refitRange;
float Mover::refitTime;
float Mover::refitCostArray[NUM_COSTS][NUM_FIXERS];
float Mover::refitAmount;
float Mover::recoverRange;
float Mover::recoverTime;
float Mover::recoverCost;
float Mover::recoverAmount;
long Mover::IndirectFireWeapons[MAX_INDIRECT_FIRE_WEAPONS] = {-1,-1,-1,-1,-1,
									   -1,-1,-1,-1,-1,  
									   -1,-1,-1,-1,-1, 
									   -1,-1,-1,-1,-1,
									   -1,-1,-1,-1,-1,
									   -1,-1,-1,-1,-1,
									   -1,-1};

long Mover::AreaEffectWeapons[20] 	= {-1,-1,-1,-1,-1,
									   -1,-1,-1,-1,-1,  
									   -1,-1,-1,-1,-1, 
									   -1,-1,-1,-1,-1};

bool Mover::inRecoverUpdate = false;

long StatusChunkUnpackErr = 0;

char AttackParameters[14][3] = {
	{ATTACK_TO_DESTROY, FIRERANGE_OPTIMAL, 1},		// DESTROY
	{ATTACK_TO_DESTROY, FIRERANGE_SHORT, 0},		// STOP AND HOLD FIRE
	{ATTACK_TO_DESTROY, FIRERANGE_SHORT, 1},		// DESTROY - SR
	{ATTACK_TO_DESTROY, FIRERANGE_MEDIUM, 1},		// DESTROY - MR
	{ATTACK_TO_DESTROY, FIRERANGE_LONG, 1},			// DESTROY - LR
	{ATTACK_TO_DESTROY, FIRERANGE_MEDIUM, 0},		// DESTROY FROM HERE
	{ATTACK_TO_DESTROY, FIRERANGE_MEDIUM, 1},		// DESTROY ALL OUT
	{ATTACK_TO_DISABLE, FIRERANGE_MEDIUM, 1},		// DISABLE
	{ATTACK_TO_DISABLE, FIRERANGE_SHORT, 0},		// STOP AND HOLD FIRE
	{ATTACK_TO_DISABLE, FIRERANGE_SHORT, 1},		// DISABLE - SR
	{ATTACK_TO_DISABLE, FIRERANGE_MEDIUM, 1},		// DISABLE - MR
	{ATTACK_TO_DISABLE, FIRERANGE_LONG, 1},			// DISABLE - LR
	{ATTACK_TO_DISABLE, FIRERANGE_MEDIUM, 0},		// DISABLE FROM HERE
	{ATTACK_TO_DISABLE, FIRERANGE_MEDIUM, 1}		// DISABLE MAX SALVAGE
};

long rearAttackTable[NUM_DIRECTIONS][3][2] = {
	{{1, 0}, {1, -1}, {0, 1}},
	{{1, -1}, {0, -1}, {1, 1}},
	{{0, -1}, {-1, -1}, {1, 0}},
	{{-1, -1}, {-1, 0}, {1, -1}},
	{{-1, 0}, {-1, 1}, {0, -1}},
	{{-1, 1}, {0, 1}, {-1, -1}},
	{{1, 0}, {1, 1}, {-1, 0}},
	{{1, 1}, {1, 0}, {-1, 1}}
};

//---------------------------------------------------------------------------
// Game System Tweakable Data
//---------------------------------------------------------------------------

float WeaponRange[NUM_FIRERANGES] = {
	250,
	500,
	1000
};

float WeaponRanges[NUM_WEAPON_RANGE_TYPES][2] = {
	{0, 100},
	{50, 150},
	{100, 225},
	{0, 0},
	{0, 0}
};

float OptimalRangePoints[NUM_WEAPON_RANGE_TYPES] = {
	25,		//Short
	125,	//Med
	200,	//Long
	75,		//Short-Med
	125		//Med-Long
};

bool OptimalRangePointInRange[NUM_WEAPON_RANGE_TYPES][3];

// The stock bands (gamesys.fit, as read at mission load) and the published rules' per-class overrides on top (code/weapon_range_rules.h).
// Computed per call from the published snapshot: it needs no cache to invalidate when a save load or a new mission publishes other rules.
static mc2::rules::StockBands stockBandsNow() {
	mc2::rules::StockBands s;
	for (int b = 0; b < mc2::rules::kRangeBands; ++b) { s.lo[b] = WeaponRanges[b][0]; s.hi[b] = WeaponRanges[b][1]; }
	return s;
}

// gamesys.fit's [WeaponRanges] bands, from the open file: a band it does not set keeps StockBands' own.
static mc2::rules::StockBands readWeaponRanges(FitIniFile& file) {
	mc2::rules::StockBands s;
	if (file.seekBlock("WeaponRanges") != NO_ERR)
		return s;
	for (int b = 0; b < mc2::rules::kRangeBands; ++b) {
		float span[2];
		if (file.readIdFloatArray(mc2::rules::kRangeBandKeys[b].data(), span, 2) == NO_ERR) {
			s.lo[b] = span[0];
			s.hi[b] = span[1];
		}
	}
	return s;
}

mc2::rules::StockBands readStockWeaponRanges() {
	FullPathFileName path;
	path.init(missionPath, "gamesys", ".fit");
	FitIniFile file;
	return file.open(path) == NO_ERR ? readWeaponRanges(file) : mc2::rules::StockBands{};
}

void loadWeaponRanges(FitIniFile& gameSystemFile) {
	const mc2::rules::StockBands s = readWeaponRanges(gameSystemFile);
	for (int b = 0; b < mc2::rules::kRangeBands; ++b) {
		WeaponRanges[b][0] = s.lo[b];
		WeaponRanges[b][1] = s.hi[b];
	}
	const long result = gameSystemFile.readIdFloatArray("OptimalRangePoints", OptimalRangePoints, NUM_WEAPON_RANGE_TYPES);
	gosASSERT(result == NO_ERR);
	for (long i = 0; i < NUM_WEAPON_RANGE_TYPES; i++)
		for (long j = 0; j < 3; j++)
			OptimalRangePointInRange[i][j] = OptimalRangePoints[i] > WeaponRanges[j][0] && OptimalRangePoints[i] <= WeaponRanges[j][1];
}

bool weaponRangesCustom() {
	return !mc2::rules::rangesAreStock(mc2::rules::current().weaponRange);
}

void weaponRangeWindow(long masterId, float& lo, float& hi) {
	weaponBandWindow(masterId, MasterComponent::masterList[masterId].getWeaponRange(), lo, hi);
}

void weaponBandWindow(long masterId, long band, float& lo, float& hi) {
	if (band < 0 || band >= NUM_WEAPON_RANGE_TYPES) { lo = hi = 0.0f; return; }
	const mc2::rules::RangeValues& custom = mc2::rules::current().weaponRange;
	if (band >= mc2::rules::kRangeBands || mc2::rules::rangesAreStock(custom)) { lo = WeaponRanges[band][0]; hi = WeaponRanges[band][1]; return; }
	const mc2::rules::Window w = mc2::rules::weaponWindow(custom, masterId, band, stockBandsNow());
	lo = w.lo;
	hi = w.hi;
}

unsigned char OptimalRangeTieTable[32] = {
	255, 0, 1, 1,
	2, 2, 2, 2,
	3, 3, 3, 3,
	3, 3, 3, 3,
	4, 4, 4, 4,
	4, 4, 4, 4,
	4, 4, 4, 4,
	4, 4, 4, 4
};

float DefaultAttackRange = 75.0;

float DisableAttackModifier = 10.0;
float DisableGunneryModifier = 5.0;
float SalvageAttackModifier = 30.0;

float PilotingCheckFactor = 1.0;

long hitLevel[2] = {
	10,		// weak hit is damage of <10
	20		// moderate hit is damage <20, else heavy hit
};

long ClusterSizeSRM = 2;	// eventually, let's just kill clusters!
long ClusterSizeLRM = 5;	// eventually, let's just kill clusters!

long AntiMissileSystemStats[2][2] = {
	{1, 2},		// IS
	{2, 2}		// CLAN
};

float PilotCheckHalfRate = 5.0;

float DamageRateFrequency = 10.0;

char AttitudeEffect[NUM_ATTITUDES][6] = {
	{50, 75, 5, -2, 0, 3},
	{40, 60, 10, -1, 1, 5},
	{30, 50, 15, 0, 2, 10},
	{20, 40, 20, 1, 3, 15},
	{10, 25, 25, 1, 4, 20},
	{0, 0, 32, 2, 5, 127}
};

//extern bool SensorAutomaticSuccess;
//extern float SensorModifier[8];
float SensorBaseChance = 50.0;
float SensorSkillFactor = 10.0;


#ifdef USEHEAT
float SensorHeatMultiplier = 5.0;
float SensorWeaponHeatMultiplier = 5.0;
float SensorHeatSourceModifiers[2] = {10.0, -10.0};
#endif

float SensorBlockingObjectModifier = -5.0;
float SensorShutDownMechModifier = -50.0;
float SensorRangeModifier[4][2] = {
	{0.25f, 50.0},
	{0.15f, 20.0},
	{0.35f, 0.0},
	{0.25f, -25.0}
};
float SensorSizeModifier[3][2] = {
	{25.0, -10.0},
	{60.0, 0.0},
	{999.0, 15.0}
};
float SensorBlockingTerrain[2] = {-25.0, -5.0};

long AimedFireAbort;
long AimedFireHitTable[3];
float FireArc[3];

//bool LongRangeMovementEnabled[MAX_TEAMS];

//extern long OverlayWeightTable[NUM_OVERLAY_WEIGHT_CLASSES * NUM_OVERLAY_TYPES * MAPCELL_DIM * MAPCELL_DIM];
//extern long OverlayWeightIndex[NUM_OVERLAY_TYPES];
//extern float MoveMarginOfError[2];


float SkillTry[4];
float SkillSuccess[4];
float KillSkill[6];
float WeaponHit;
float SensorSkill;

long MoveChunk::err = 0;

float MaxStationaryTime = 0.0;
float MaxTimeRevealed = 0.0f;

#define CLAN_SEEN_FLAG		2
#define IS_SEEN_FLAG		1

char Mover::optimalCells[MAX_ATTACK_CELLRANGE][MAX_ATTACK_INCREMENTS][2];
long Mover::numOptimalIncrements = 0;
short Mover::rangedCellsIndices[MAX_ATTACK_CELLRANGE][2];
char Mover::rangedCells[RANGED_CELLS_DIM][2];
TriggerAreaManager* Mover::triggerAreaMgr = NULL;

unsigned long Mover::holdFireIconHandle = 0;

float HeadShotModifier = 0.0f;
float ArmShotModifier = 0.0f;
float LegShotModifier = 0.0f;

bool CalcValidAreaTable = true;

void DEBUGWINS_print (char* s, long window);

//---------------------------------------------------------------------------

void Mover::setPartId (long newPartId) {

	partId = newPartId;
	//MoverRoster[newPartId - MIN_MOVER_PART_ID] = (BaseObjectPtr)this;
}

//---------------------------------------------------------------------------

long Mover::setTeamId (long _teamId, bool setup) {

	if (teamId > -1) {
		//----------------------------------
		// Remove me from my current team...
		prevTeamId = teamId;
		TeamPtr team = Team::teams[teamId];
		if (sensorSystem)
			SensorManager->removeTeamSensor(teamId, sensorSystem);
		//if (ecm != 255)
		//	SensorManager->removeEcm(this,);
		if (pilot)
			pilot->setTeam(NULL);
		team->removeFromRoster(this);
	}

	teamId = _teamId;
	Assert(teamId > -2, teamId, " Mover.setTeamId: bad teamId ");

	if (setup) {
		if (teamId > -1) {
			TeamPtr team = Team::teams[teamId];
			Assert(team != NULL, 0, " Mover.setTeamId: NULL team ");
			if (sensorSystem)
				SensorManager->addTeamSensor(teamId, sensorSystem);
			if (pilot)
				pilot->setTeam(team);
		}
	}
	return(NO_ERR);
}

//---------------------------------------------------------------------------

TeamPtr Mover::getTeam (void) {

	if (teamId == -1)
		return(NULL);
	return(Team::teams[teamId]);
}

//---------------------------------------------------------------------------

CommanderPtr Mover::getCommander (void) {

	if (commanderId == -1)
		return(NULL);
	return(Commander::commanders[commanderId]);
}

//---------------------------------------------------------------------------

bool Mover::isFriendly (TeamPtr team) {

	if (teamId > -1 && team)
		return(Team::relations[teamId][team->getId()] == RELATION_FRIENDLY);
	return(false);
}

//---------------------------------------------------------------------------

bool Mover::isEnemy (TeamPtr team) {

	if (teamId > -1 && team)
		return(Team::relations[teamId][team->getId()] == RELATION_ENEMY);
	return(false);
}

//---------------------------------------------------------------------------

bool Mover::isNeutral (TeamPtr team) {

	if (teamId > -1 && team)
		return(Team::relations[teamId][team->getId()] == RELATION_NEUTRAL);
	return(true);
}

//---------------------------------------------------------------------------

long Mover::setGroupId (long _groupId, bool setup) {

	groupId = _groupId;
	if (setup && (groupId > -1) && pilot) {
		pilot->clearCurTacOrder(false);
		pilot->setOrderState(ORDERSTATE_GENERAL);
	}

	return(NO_ERR);
}

//---------------------------------------------------------------------------

MoverGroupPtr Mover::getGroup (void) {

	if (groupId == -1)
		return(NULL);
	return(Commander::commanders[commanderId]->getGroup(groupId));
}

//---------------------------------------------------------------------------

void Mover::setPosition (Stuff::Vector3D& newPosition) {

	//-------------------------------------------
	// Confirm position as on map and move it
	// back on map if necessary
	float maxMap = Terrain::worldUnitsMapSide / 2.0;
	bool offMap = false;

	if (newPosition.x < -maxMap)
	{
		newPosition.x = -maxMap;
		offMap = true;
	}

	if (newPosition.x > maxMap)
	{
		newPosition.x = maxMap;
		offMap = true;
	}

	if (newPosition.y < -maxMap)
	{
		newPosition.y = -maxMap;
		offMap = true;
	}

	if (newPosition.y > maxMap)
	{
		newPosition.y = maxMap;
		offMap = true;
	}

	if (!offMap)
	{
		//--------------------------------------------------------------
		// New map clip code here.  Actually easy once thought out!
		float maxVisual = Terrain::worldUnitsPerVertex * Terrain::blocksMapSide * Terrain::verticesBlockSide / 2;
		maxVisual -= 1300.0;
		float clipChk1 = newPosition.y - newPosition.x;
		float clipChk2 = newPosition.y + newPosition.x;
		
		bool clipA = (clipChk1 > maxVisual);
		bool clipB = (clipChk1 < -maxVisual);
		bool clipC = (clipChk2 > maxVisual);
		bool clipD = (clipChk2 < -maxVisual);
		
		if (clipA || clipB || clipC || clipD)
			offMap = true;
	}
	
	//--------------------------------------------
	//-- Code to whack Object if it moves off of map
	//-- I.e. Withdrawing or a camera Drone.  hehehe.
	if (offMap && withdrawing)
	{
		ObjectManager->getObjectType(typeHandle)->handleDestruction(this,NULL);
	}

	GameObject::setPosition(newPosition);
	triggerAreaMgr->setHit(this);

	//-------------------------------------------------------------------------------------
	// If we've marked our cell as occupied, and our position has changed, then clear it...
	if (lastMapCell[0] != -1)
		if ((lastMapCell[0] != cellPositionRow) || (lastMapCell[1] != cellPositionCol)) {
			GameMap->setMover(lastMapCell[0], lastMapCell[1], false);
			lastMapCell[0] = -1;
			lastMapCell[1] = -1;
		}
	
	//--------------------------------------------------
	// Now, mark our current cell if we're NOT moving...
	if (pilot->getMovePath()->numSteps == 0) {
		lastMapCell[0] = cellPositionRow;
		lastMapCell[1] = cellPositionCol;
		GameMap->setMover(cellPositionRow, cellPositionCol, true);
	}

	//if (objPosition)
	//	GameObjectMap->updateObject(this);
}

//---------------------------------------------------------------------------

void Mover::rotate (float angle) 
{
	//Old function.  If only one is passed in, facing and rotation are equal!
	rotate(angle,angle);
}

//---------------------------------------------------------------------------
void Mover::rotate (float angle, float facingAngle)
{
	rotation += angle;
	if (rotation < -180.0)
		rotation += 360.0;
	else if (rotation > 180.0)
		rotation -= 360.0;
}

//---------------------------------------------------------------------------

void Mover::setAwake (bool set) {

	GameObject::setAwake(set);
	if (set && pilot && (getStatus() == OBJECT_STATUS_SHUTDOWN))
		pilot->orderPowerUp(false, ORDER_ORIGIN_SELF);
}

//---------------------------------------------------------------------------

float Mover::relFacingDelta (Stuff::Vector3D goalPos, Stuff::Vector3D targetPos) {

	float relFacingToGoal = relFacingTo(goalPos);
	float relFacingToTarget = relFacingTo(targetPos);
	float facingDelta = 0.0;
	if (relFacingToGoal >= 0) {
		if (relFacingToTarget >= 0)
			if (relFacingToGoal > relFacingToTarget)
				facingDelta = relFacingToGoal - relFacingToTarget;
			else
				facingDelta = relFacingToTarget - relFacingToGoal;
		else {
			facingDelta = relFacingToGoal - relFacingToTarget;
			if (facingDelta > 180)
				facingDelta = 360.0 - facingDelta;
		}
		}
	else {
		if (relFacingToTarget >= 0) {
			facingDelta = -relFacingToGoal + relFacingToTarget;
			if (facingDelta > 180)
				facingDelta = 360.0 - facingDelta;
			}
		else
			if (relFacingToGoal > relFacingToTarget)
				facingDelta = relFacingToGoal - relFacingToTarget;
			else
				facingDelta = relFacingToTarget - relFacingToGoal;
	}
	return(facingDelta);
}

//---------------------------------------------------------------------------

float Mover::relFacingTo (Stuff::Vector3D goal, long bodyLocation) {

#if 1
	Stuff::Vector3D facingVec = getRotationVector();

	Stuff::Vector3D goalVec;
	goalVec.Subtract(goal, position);
	goalVec.z = 0.0;

	float angle = angle_from(facingVec, goalVec);
	Stuff::Vector3D angleSign;
	angleSign.Cross(facingVec, goalVec); 
	if (angleSign.z >= 0.0)
	{
		angle = -angle;
	}
	return(angle);
#else
	Stuff::Vector3D curPos = position;
	curPos.z = 0;
	goal.z = 0;

	//-------------------------
	// Create vector for facing
	frame_of_ref workFrame = frame;
	//float angle45 = 45.0;
	//workFrame.rotate_about_k(angle45);

 	Stuff::Vector3D velVect = -(workFrame.j);

	Stuff::Vector3D goalVec;
	goalVec = goal - curPos;
	goalVec.normalize();
	
	float resultAngle = velVect.angle_from(goalVec);

	Stuff::Vector3D angleSign = velVect CROSS goalVec; 
	if (angleSign.z >= 0.0)
	{
		resultAngle = -resultAngle;
	}

	/*
	if (angle < 180.0) {
		//---------------------------------------------------
		// Now, let's determine if it's to the right or left.
		// If to the right, return a positive angle.
		// If to the left, return a negative angle.
		// There has to be a cleaner way to get this, right?!
		float one = 1.0;
		workFrame.rotate_about_k(one);
 		velVect = -(workFrame.j);
		float angle2 = velVect.angle_from(goal - curPos);

		if (angle2 < angle)
			return(-angle);
	}
	*/
	return(resultAngle);
#endif
}

//------------------------------------------------------------------------------------------

float Mover::getTerrainAngle (void) {

	Stuff::Vector3D worldK(0.0, 0.0, 1.0);
	float result = positionNormal * worldK;
	result = my_acos(result) * RADS_TO_DEGREES;

	return(result);
}

//------------------------------------------------------------------------------------------

float Mover::getVelocityTilt (void) {

	//---------------------------
	// Create vector for velocity
	Stuff::Vector3D facingVec = getRotationVector();

	float result = positionNormal * facingVec;
	result = my_acos(result) * RADS_TO_DEGREES;

	return(result);
}

//------------------------------------------------------------------------------------------

float Mover::getFireArc (void) {

	switch (getObjectClass()) {
		case BATTLEMECH:
			return(FireArc[0]);
			break;
		case GROUNDVEHICLE:
			return(FireArc[1]);
			break;
		case ELEMENTAL:
			return(FireArc[2]);
			break;
	}
	return(45.0);
}

//------------------------------------------------------------------------------------------

void Mover::destroy (void) 
{
	//We only destroy on game end.  Most of this is caught in the heap frees!!

	//----------------------------------------------
	// This will free any memory the mover is using.
	if (appearance)
	{
		delete appearance;
		appearance = NULL;
	}

	if (contactInfo)
	{
		delete contactInfo;
		contactInfo = NULL;
	}
}

//----------------------------------------------------------------------------------

Stuff::Vector3D Mover::relativePosition (float angle, float distance, unsigned long flags) {

	//--------------------------------------------------------
	// Note that the angle should be -180 <= angle <= 180, and
	// the distance is in meters...

	distance *= -worldUnitsPerMeter;
	
	//--------------------------------------------
	// Absolute facing, based upon north facing...
	Stuff::Vector3D shiftVect(0.0, 1.0, 0.0);
	if ((flags & RELPOS_FLAG_ABS) == 0) {
		//----------------------------------------------------
		// Create vector for facing, rotated to adjust for the
		// relative angle...
		shiftVect = getRotationVector();

	}
	Rotate(shiftVect, angle);
	shiftVect *= distance;

	Stuff::Vector3D curPos(position.x, position.y, 0.0);
	Stuff::Vector3D relPos(curPos.x + shiftVect.x, curPos.y + shiftVect.y, 0.0);

	Stuff::Vector3D start;
	Stuff::Vector3D goal;
	Stuff::Vector3D deltaVector;
	if (flags & RELPOS_FLAG_PASSABLE_START) {
		start  = curPos;
		goal = relPos;
		}
	else {
		start = relPos;
		goal = curPos;
	}
	deltaVector.Subtract(goal, start);

	//-------------------------------------------------------------
	// First, we need to calc the delta vector--how much we extend
	// the ray everytime we check the map cell for clear placement.
	deltaVector.Normalize(deltaVector);
	float cellLength = Terrain::worldUnitsPerCell;
	cellLength *= 0.5;
	deltaVector *= cellLength;
	if (deltaVector.GetLength() == 0.0)
		return(curPos);

	//-------------------------------------------------
	// Determine the max length the ray must be cast...
	float maxLength = distance_from(goal, start);

	//------------------------------------------------------------
	// We'll start at the target, and if it's blocked, we'll move
	// toward our start location, looking for the first valid/open
	// cell...
	Stuff::Vector3D curPoint = start;
	Stuff::Vector3D curRay;
	curRay.Zero();
	float rayLength = 0.0;

	int cellR, cellC;
	land->worldToCell(curPoint, cellR, cellC);
	bool cellClear = GameMap->getPassable(cellR, cellC);

	Stuff::Vector3D lastGoodPoint = curPoint;
	if (flags & RELPOS_FLAG_PASSABLE_START)
		while (cellClear && (rayLength < maxLength)) {
			lastGoodPoint = curPoint;
			curPoint += deltaVector;
			curRay.Subtract(curPoint, start);
			rayLength = curRay.GetLength();

			land->worldToCell(curPoint, cellR, cellC);
			cellClear = GameMap->getPassable(cellR, cellC);
		}
	else
		while (!cellClear && (rayLength < maxLength)) {
			lastGoodPoint = curPoint;
			curPoint += deltaVector;
			curRay.Subtract(curPoint, start);
			rayLength = curRay.GetLength();

			land->worldToCell(curPoint, cellR, cellC);
			cellClear = GameMap->getPassable(cellR, cellC);
		}

	curPoint.x = lastGoodPoint.x;
	curPoint.y = lastGoodPoint.y;
	curPoint.z = land->getTerrainElevation(curPoint);
	return(curPoint);
}

//---------------------------------------------------------------------------

void Mover::setSensorRange (float range) {

	if (sensorSystem)
		sensorSystem->setRange(range);
}

//---------------------------------------------------------------------------

bool Mover::hasActiveProbe (void) {

	return(probe != 255);
}

//---------------------------------------------------------------------------

float Mover::getEcmRange (void) {

	if ((ecm != 255))
		return 10.0f;		//ANY ECM means I am invisible!!

	return(0.0);
}

//---------------------------------------------------------------------------

bool Mover::hasNullSignature (void) {

	return(nullSignature != 255);
}

//---------------------------------------------------------------------------


//-----------------------------------------------------------------------------


//***************************************************************************

