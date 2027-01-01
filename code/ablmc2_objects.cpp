// ABL bindings: object damage, distance, existence and status, timers, objectives, music, sound, video and radio.
// Declared in ablmc2_internal.h with the other bindings; registered in initABL (ablmc2.cpp).
#include "ablmc2_internal.h"

//*****************************************************************************

void execDamageObject (void) {

	//----------------------------------------------------------------------
	//
	//	DAMAGE OBJECT function:
	//
	//		Directly damages an object as if it were a weapon shot.
	//		Returns error code.
	//
	//		PARAMS:	integer				target object id
	//
	//				integer				attacker object id
	//
	//				integer				weapon master component id
	//
	//				real				damage points
	//
	//				integer				hit location
	//
	//				real				hit roll
	//
	//				real				entry angle
	//
	//		RETURN: integer				error code (always returns 0, for now)
	//
	//									-1 = bad target
	//
	//									-2 = bad attacker
	//
	//----------------------------------------------------------------------

	long targetId = ABLi_popInteger();
	long attackerId = ABLi_popInteger();
	long weaponMasterId = ABLi_popInteger();
	float damage = ABLi_popReal();
	long hitLocation = ABLi_popInteger();
	float hitRoll = ABLi_popReal();
	float entryAngle = ABLi_peekReal();

	GameObjectPtr attacker = getObject(attackerId);

	ABLi_pokeInteger(-1);
	if (attacker) {
		if ((targetId >= MIN_UNIT_PART_ID) && (targetId <= MAX_UNIT_PART_ID)) {
			//--------------------------------------------
			// We have a group.  Act accordingly.
			long numObjects = getMovers(targetId, moverList, true);
			WeaponShotInfo shotInfo;
			shotInfo.init(attacker->getWatchID(), weaponMasterId, damage, hitLocation, entryAngle);
			if (MPlayer) {
				if (MPlayer->isServer()) {
					for (long i = 0; i < numObjects; i++) {
						moverList[i]->handleWeaponHit(&shotInfo, true);
					}
				}
				}
			else
				for (long i = 0; i < numObjects; i++)
					moverList[i]->handleWeaponHit(&shotInfo);
			ABLi_pokeInteger(numObjects);
			}
		else {
			GameObjectPtr target = getObject(targetId, true);
			if (target) {
				WeaponShotInfo shotInfo;
				shotInfo.init(attacker->getWatchID(), weaponMasterId, damage, hitLocation, entryAngle);
				if (MPlayer) {
					if (MPlayer->isServer()) {
						target->handleWeaponHit(&shotInfo, true);
					}
					}
				else
					target->handleWeaponHit(&shotInfo);
				ABLi_pokeInteger(1);
				}
			else
				ABLi_pokeInteger(-2);
		}
	}
}

//*****************************************************************************

void execSetAttackRadius (void) {

	//-----------------------------------------------------
	//
	//	SET ATTACK RADIUS tactical order:
	//
	//		Sets the range at which the pilot will break off attack from its
	//		last target. Returns previous attack radius.
	//
	//		PARAMS:	real				attack radius in meters
	//
	//		RETURN: real				previous attack radius
	//
	//-----------------------------------------------------

	float radius = ABLi_peekReal();
	ABLi_pokeReal(CurWarrior ? CurWarrior->getAttackRadius() : 0.0f);
	if (CurWarrior)
		CurWarrior->setAttackRadius(radius);
}

//*****************************************************************************

void execObjectChangeSides (void) {

	//Object Change Side Function.
	//
	//		PARAMS:	integer, integer
	//
	//		Returns: nothing!
	
	long objectId = ABLi_popInteger();
	long newObjectSide = ABLi_popInteger();

	GameObjectPtr object = NULL;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		Fatal(0, " Cannot ABL:ObjectChangeSides for Mover Units ");

		}
	else {
		object = getObject(objectId);
		// setTeam() is a no-op that no class overrides, so the stock call
		// never changed anything; setTeamId() is what each object type
		// implements (buildings, turrets, gates). Movers stay a no-op, as
		// before: their setTeamId(..., false) leaves them off every roster.
		// -1 is no side; anything outside -1..MAX_TEAMS-1 is a script error.
		if ((newObjectSide < -1) || (newObjectSide >= MAX_TEAMS))
			PAUSE(("ABL objectChangeSides: object %ld, bad side %ld", objectId, newObjectSide));
		else if (object && !object->isMover())
			object->setTeamId(newObjectSide, false);
	}
}

//*****************************************************************************

void execDistanceToObject (void) {

	//Distance to Object From Object Function.
	//
	//		PARAMS:	integer, integer
	//
	//		Returns: (real) distance in meters
	
	long objectId1 = ABLi_popInteger();
	long objectId2 = ABLi_peekInteger();

	ABLi_pokeReal(-1.0);

	GameObjectPtr object2 = getObject(objectId2);
	if (object2) {
		glm::vec3 position2 = object2->getPosition();
		if ((objectId1 >= MIN_UNIT_PART_ID) && (objectId1 <= MAX_UNIT_PART_ID)) {
			//--------------------------------------------
			// We have a group.  Act accordingly.
			// Run through all objects fitting the group.
			float minDistance = 3.4E38f;
			float distance = 3.4E38f;
			long numObjects = getMovers(objectId1, moverList);
			for (long i = 0; i < numObjects; i++) {
				MoverPtr mover = moverList[i];
				if (!mover->getExistsAndAwake())
					continue;
				glm::vec3 position1 = mover->getPosition();
				position2.z = position1.z;
		
				glm::vec3 resultVector;
				resultVector = position2 - position1;
		
				distance = glm::length(resultVector);
				if (distance < minDistance)
					minDistance = distance;
			}
			if (minDistance < 3.4E38)
				ABLi_pokeReal(minDistance * metersPerWorldUnit);
			}
		else {
			GameObjectPtr object1 = getObject(objectId1);
			if (object1) {
				glm::vec3 position1 = object1->getPosition();
				position2.z = position1.z;
			
				glm::vec3 resultVector;
				resultVector = position2 - position1;
			
				ABLi_pokeReal(glm::length(resultVector) * metersPerWorldUnit);
			}
		}
	}
}
			
//***************************************************************************

void execDistanceToPosition (void) {

	//Distance to Object From Position Function.
	//
	//		PARAMS:	integer, real[3]
	//
	//		Returns: (real) distance in meters
	
	long objectId = ABLi_popInteger();
	float* coordList = ABLi_popRealPtr();

	ABLi_pushReal(-1.0);

	//---------------------------------------
	// For now, we only care about x and y...
	glm::vec3 position2;
	position2 = glm::vec3(0.0f);

	if (!isnan(coordList[0]))
		position2.x = coordList[0];

	if (!isnan(coordList[1]))
		position2.y = coordList[1];
	
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		long numObjects = getMovers(objectId, moverList);
		float minDistance = 3.4E38f;
		float distance = 3.4E38f;
		for (long i = 0; i < numObjects; i++) {
			MoverPtr mover = moverList[i];
			if (!mover->getExistsAndAwake())
				continue;
			glm::vec3 position1 = mover->getPosition();
			position2.z = position1.z;
		
			glm::vec3 resultVector;
			resultVector = position2 - position1;
		
			distance = glm::length(resultVector);
			if (distance < minDistance)
				minDistance = distance;
		}
		if (minDistance < 3.4E38)
			ABLi_pokeReal(minDistance * metersPerWorldUnit);
		}
	else {
		GameObjectPtr obj = getObject(objectId);
		if (obj) {
			glm::vec3 position1 = obj->getPosition();
			position2.z = position1.z;
			
			glm::vec3 resultVector;
			resultVector = position2 - position1;
			ABLi_pokeReal(glm::length(resultVector) * metersPerWorldUnit);
		}
	}
}
			
//*****************************************************************************

void execObjectSuicide (void) {

	//Cause object to destroy itself Function.
	//
	//		PARAMS:	integer
	//
	//		Returns: nothing
	
	//-----------------
	long objectId = ABLi_popInteger();
	
	GameObjectPtr object1 = NULL;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		long numObjects = getMovers(objectId, moverList);
		for (long i = 0; i < numObjects; i++)
			moverList[i]->setExists(false);
		}
	else {
		object1 = getObject(objectId);
		if (object1)
			object1->setExists(false);
	}
}
			
//***************************************************************************

void execSetObjectHidden (void) {

	//---------------------------------------------------------------------
	//	SetObjectHidden
	//		Keeps a building or terrain object out of the world render, or
	//		puts it back: staged cutscene shots hide a map's own markers.
	//		It stays in play; not saved. A unit is hidden only while a cut
	//		plays (movie mode): a lance that has gone aboard its ship.
	//		PARAMS:	integer			object id
	//				boolean			true = hidden
	//		RETURN:	NONE
	//---------------------------------------------------------------------

	long objectId = ABLi_popInteger();
	bool hidden = ABLi_popBoolean();

	GameObjectPtr object = getObject(objectId);
	if (object)
		setObjectHidden(object, hidden);
}

//*****************************************************************************

void execSetObjectLift (void) {

	//---------------------------------------------------------------------
	//	SetObjectLift
	//		Draws a building above its place: a DropShip lifting off in a
	//		cut. Only the drawing moves; the building stays in play where
	//		it stands. Not saved.
	//		PARAMS:	integer			object id
	//				real			height over its place (0: back on it)
	//				integer			effect (effects.csv) that goes with it,
	//								from its foot, till the height is 0
	//								(below 0: none)
	//		RETURN:	NONE
	//---------------------------------------------------------------------

	long objectId = ABLi_popInteger();
	float height = ABLi_popReal();
	long effectId = ABLi_popInteger();

	GameObjectPtr object = getObject(objectId);
	if (!object || !object->isBuilding() || !object->getAppearance())
		return;
	setObjectLift(object, height);
	if (height <= 0.0f)
		object->getAppearance()->stopActivity();
	else if (effectId >= 0)
		object->getAppearance()->startActivity(effectId, true);
}

//***************************************************************************

void execObjectCreate (void) {

	//Cause object to create itself Function.
	//
	//		PARAMS:	integer
	//
	//		Returns: id of object created 
	
	long objectId = ABLi_popInteger();
	
	long result = 0;

	GameObjectPtr object = getObject(objectId);
	if (object && !object->getExists()) {
		object->setExists(true);
		for (long i = 0; i < Team::numTeams; i++)
			SensorManager->getTeamSensor(i)->scanBattlefield();
		result = objectId;
	}
	ABLi_pushInteger(result);
}
			
//***************************************************************************

void execObjectExists (void) {

	//test if object exists Function.
	//
	//		PARAMS:	integer
	//
	//		Returns: integer
	
	long objectId = ABLi_peekInteger();
	ABLi_pokeInteger(0);

	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		long numObjs = getMovers(objectId, moverList);
		long i = 0;
		while ((i < numObjs) && !moverList[i]->getExists())
			i++;
		ABLi_pokeInteger(i < numObjs);
		}
	else {
		GameObjectPtr obj = getObject(objectId);
		if (obj && obj->getExists())
			ABLi_pokeInteger(1);
	}
}
			
//***************************************************************************

void execObjectStatus (void) {

	//returns object's status.
	//
	//		PARAMS:	integer
	//
	//		Returns: integer
	
	long objectId = ABLi_popInteger();
	
	long result = -1;
	
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//-------------------------------------------------------
		// We have a group.  Act accordingly.
		// No Group Check of actual status, return -1.
		// If any unit member is still alive, then the unit is...
		bool disabled = true;
		long numObjects = getMovers(objectId, moverList);
		for (long i = 0; i < numObjects; i++) {
			long status = moverList[i]->getStatus();
			if ((status != OBJECT_STATUS_DESTROYED) && (status != OBJECT_STATUS_DISABLED)) {
				MechWarriorPtr pilot = moverList[i]->getPilot();
				if (pilot && (pilot->getStatus() != WARRIOR_STATUS_WITHDRAWN)) {
					disabled = false;
					break;
				}
			}
		}
		if (disabled)
			result = OBJECT_STATUS_DISABLED;
		else
			result = OBJECT_STATUS_NORMAL;
		}
	else {
		GameObjectPtr obj = getObject(objectId);
		if (obj)
			result = obj->getStatus();
	}
	ABLi_pushInteger(result);
}
			
//*****************************************************************************

void execObjectStatusCount (void) {

	//return object status count for an object, unit or team.
	//
	//		PARAMS:	integer							partId
	//
	//				integer[9]						tally list
	//
	//		Returns: NONE

	long objectId = ABLi_popInteger();
	int* tallyList = ABLi_popIntegerPtr();
	
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// No Group Check of actual status, return -1.
		if ((objectId >= PlayerLance0) && (objectId < PlayerLance0 + MAX_MOVERGROUPS))
			//Fatal(0, " ABL.objectStatusCount: bad id ");
			Commander::commanders[0]->getGroup(objectId - PlayerLance0)->statusCount(tallyList);
		else if ((objectId >= AlliedLance0) && (objectId < AlliedLance0 + MAX_MOVERGROUPS))
			//Fatal(0, " ABL.objectStatusCount: bad id ");
			Commander::commanders[2]->getGroup(objectId - AlliedLance0)->statusCount(tallyList);
		else if ((objectId >= ClanStar0) && (objectId < ClanStar0 + MAX_MOVERGROUPS))
			//Fatal(0, " ABL.objectStatusCount: bad id ");
			Commander::commanders[1]->getGroup(objectId - ClanStar0)->statusCount(tallyList);
		else if ((objectId >= OBJ_ID_FIRST_TEAM) && (objectId <= OBJ_ID_LAST_TEAM)) {
			TeamPtr team = teamFromObjectId(objectId);
			if (team)
				team->statusCount(tallyList);
		}
		}
	else {
		GameObjectPtr object1 = getObject(objectId);
		if (object1)
			tallyList[object1->getStatus()]++;
	}
}
			
//*****************************************************************************

void execObjectVisible (void) {

	//test if object2 is visible from object1
	//
	//		PARAMS:	integer, integer
	//
	//		Returns: integer
	
	long objectId1 = ABLi_popInteger();
	long objectId2 = ABLi_popInteger();
	
	GameObjectPtr object1 = NULL;
	GameObjectPtr object2 = getObject(objectId2);
	long result = 0;
	
	if (object2) {
		if ((objectId1 >= MIN_UNIT_PART_ID) && (objectId1 <= MAX_UNIT_PART_ID)) {
			//--------------------------------------------
			// We have a group.  Act accordingly.
			// Run through all objects fitting the group.
			// Can anyone in the group see the object?
			long numObjects = getMovers(objectId1, moverList);
			// (was object1->lineOfSight(moverList[i]) with object1 still NULL)
			for (long i = 0; i < numObjects; i++)
				if (moverList[i]->lineOfSight(object2)) {
					result = 1;
					break;
				}
			}
		else {
			object1 = getObject(objectId1);
			if (object1)
				result = object1->lineOfSight(object2);
		}
	}

	ABLi_pushInteger(result);
}				
			
//*****************************************************************************

void execObjectTeam (void) {

	//return what side object plays for Function.
	//
	//		PARAMS:	integer
	//
	//		Returns: integer
	
	long objectId = ABLi_popInteger();

	long result = -1;
	GameObjectPtr object = getObject(objectId);
	if (object)
		result = MIN_TEAM_PART_ID + object->getTeamId();
	
	ABLi_pushInteger(result);
}

//*****************************************************************************

void execObjectCommander (void) {

	long objectId = ABLi_peekInteger();
	ABLi_pokeInteger(-1);
	
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//-----------------------------------
		// We have a group.  Act accordingly.
		}
	else {
		GameObjectPtr obj = getObject(objectId);
		if (obj)
			ABLi_pokeInteger(obj->getCommanderId());
	}
}

//*****************************************************************************

void execObjectClass(void) {

	//return what object class the obj is.
	//
	//		PARAMS:	integer
	//
	//		Returns: integer
	
	long objectId = ABLi_popInteger();
	
	long result = -1;
	GameObjectPtr object = getObject(objectId);
	if (object)
		result = object->getObjectClass();
	ABLi_pushInteger(result);
}
			
//*****************************************************************************

void execSetTimer (void) {

	//Creates a timer which counts down from time passed in
	//
	//		PARAMS:	integer, real
	//
	//		Returns: integer (ID of timer created)
	
	short timerNumber = ABLi_popInteger();
	float duration = ABLi_popIntegerReal();

	if (timerNumber < SCENARIO_TIMER_1 || timerNumber > SCENARIO_TIMER_8)
		timerNumber = 0;
	else {
		TimerPtr timer = timerManager->getTimer(timerNumber);
		Assert(timer != NULL, timerNumber, " ABL.execHbSetTimer: NULL timer ");
		timer->setTimer(duration);
	}

	ABLi_pushInteger(timerNumber);
}
			
//*****************************************************************************

void execCheckTimer (void) {

	//Checks a timer created and return time left
	//
	//		PARAMS:	integer
	//
	//		Returns: real (time left)
	
	short timerNumber = ABLi_popInteger();

	float timeLeft = 0.0;
	if ((timerNumber >= 0) && (timerNumber < MAX_TIMERS)) {
		TimerPtr timer = timerManager->getTimer(timerNumber);
		Assert(timer != NULL, timerNumber, " ABL.execHbSetTimer: NULL timer ");
		timeLeft = timer->getCurrentTime();
	}

	if (timeLeft < 0.0f)
		timeLeft = 0.0f;

	ABLi_pushReal(timeLeft);
}
			
//*****************************************************************************

void execEndTimer (void) {

	//sets time to zero and destroys timer.
	//
	//		PARAMS:	integer
	//
	//		Returns: nothing
	
	long timerID = ABLi_popInteger();

// NOT REALLY NECESSARY ANYMORE--since the timers have no callback, they just
// keep counting down... no harm...
#if 0
	if ((timerId < SCENARIOTIMER1) || (timerId > SCENARIOTIMER8))
		timerId = 0;
	else
		application->RemoveTimer(application,timerId);
#endif
}
	
//*****************************************************************************

void execSetObjectiveTimer (void) {

	//Sets timer of objective passed in.
	//
	//		PARAMS:	integer, real
	//
	//		Returns: integer (result)
	
	long objectiveNum = ABLi_popInteger();
	float duration = ABLi_popReal();

	ABLi_pushInteger(mission->setObjectiveTimer(objectiveNum, duration));
}

//*****************************************************************************

void execCheckObjectiveTimer (void) {

	//Checks an objective timer passed in and returns time left
	//
	//		PARAMS:	integer
	//
	//		Returns: real (time left)
	
	long objectiveNum = ABLi_popInteger();
	
	ABLi_pushReal(mission->checkObjectiveTimer(objectiveNum));
}

//*****************************************************************************

void execSetObjectiveStatus (void) {

	//Sets status of objective passed in.
	//
	//		PARAMS:	integer, integer
	//
	//		Returns: integer (result)

	long objectiveNum = ABLi_popInteger();
	long status = ABLi_popInteger();
	
	ABLi_pushInteger(mission->setObjectiveStatus(objectiveNum,status));
}

//*****************************************************************************

void execCheckObjectiveStatus (void) {

	//Checks an objective status passed in and returns it
	//
	//		PARAMS:	integer
	//
	//		Returns: integer (status)

	long objectiveNum = ABLi_popInteger();
	
	ABLi_pushInteger(mission->checkObjectiveStatus(objectiveNum));
}

//*****************************************************************************

void execSetObjectiveType (void) {

	//Sets type of objective passed in.
	//
	//		PARAMS:	integer, integer
	//
	//		Returns: integer (result)

	long objectiveNum = ABLi_popInteger();
	long type = ABLi_popInteger();
	
	ABLi_pushInteger(mission->setObjectiveType(objectiveNum,type));
}

//*****************************************************************************

void execCheckObjectiveType (void) {

	//Checks an objective type passed in and returns it
	//
	//		PARAMS:	integer
	//
	//		Returns: integer (status)

	long objectiveNum = ABLi_popInteger();
	
	ABLi_pushInteger(mission->checkObjectiveType(objectiveNum));
}

//*****************************************************************************

void execPlayDigitalMusic (void) {

	//Starts playback of Digital music
	//
	//		PARAMS:	integer
	//
	//		Returns: integer (result)

	long soundNum = ABLi_popInteger();

	if (soundSystem)
		soundSystem->playABLDigitalMusic(soundNum);
		
	ABLi_pushInteger(0);	
}

//***************************************************************************

void execStopMusic(void) {

	//Stops playback of Digitalmusic
	//
	//		PARAMS:	None
	//
	//		Returns: None

	// registered with a result: leave one (it pushed none and unbalanced the stack)
	ABLi_pushInteger(0);
	if (soundSystem)
		soundSystem->stopABLMusic();
}

//*****************************************************************************

void execPlaySoundEffect(void) {

	//Starts playback of Digital sound effect
	//
	//		PARAMS:	integer, real
	//
	//		Returns: integer (result)

	long soundNum = ABLi_popInteger();
	
	if (soundSystem)
		soundSystem->playABLSFX(soundNum);
	ABLi_pushInteger(0);
}

//*****************************************************************************

void execPlayVideo(void) {

	//Starts playback of video sequence
	//
	//		PARAMS:	integer, real
	//
	//		Returns: integer (result)

	char* fileName = ABLi_popCharPtr();

	mission->missionInterface->playMovie(fileName);

	ABLi_pushInteger(0);
}

//*****************************************************************************

void execSetRadio (void) {

	//-----------------------------------------------------
	//
	//	SET RADIO function:
	//
	//		Turns the radio(s) on or off.
	//
	//		PARAMS:	integer					warrior id
	//
	//				integer					FALSE = off, TRUE= on
	//
	//		RETURN: none
	//
	//-----------------------------------------------------


	long warriorIndex = ABLi_popInteger();
	bool radioSetting = ABLi_popBoolean();
	// registered with a result: leave one (it pushed none and unbalanced the stack)
	ABLi_pushInteger(0);

	MechWarriorPtr pilot = getWarrior(warriorIndex);

	if (pilot && pilot->getRadio()) {
		if (radioSetting)
			pilot->getRadio()->turnOn();
		else
			pilot->getRadio()->turnOff();
	}
}

//*****************************************************************************

void execPlaySpeech (void) {

	//Starts playback of Digital speech
	//
	//		PARAMS:	integer, integer
	//
	//		Returns: integer (result)

	long warriorIndex = ABLi_popInteger();
	long message = ABLi_popInteger();

	MechWarriorPtr pilot = getWarrior(warriorIndex);
	if (pilot)
		pilot->radioMessage(message, true);

	ABLi_pushInteger(0);		
}

//*****************************************************************************

void execPlayBetty (void) {

	//Starts playback of betty message
	//
	//		PARAMS:	integer
	//
	//		Returns: integer (result)

	//-----------------------------------------------
	// Get the ID of the pilot whose speech this is
	long messageIndex = ABLi_popInteger();
	long result = soundSystem->playBettySample(messageIndex);
	
	ABLi_pushInteger(result);
}

//*****************************************************************************
void execGetMissionWon (void)
{
	if (Mission::terminationResult != -1)
	{
		ABLi_pushBoolean(Mission::terminationResult >= mis_PLAYER_WIN_SMALL);
	}
	else
	{
		ABLi_pushBoolean(false);
	}
}

//*****************************************************************************
void execGetMissionLost (void) 
{
	ABLi_pushBoolean((Mission::terminationResult == mis_PLAYER_LOST_BIG) || 
					(Mission::terminationResult == mis_PLAYER_LOST_SMALL));
}

//*****************************************************************************
void execGetObjectiveSuccess (void) 
{
	ABLi_pushBoolean(mission->checkObjectiveSuccess());
}

//*****************************************************************************
void execGetObjectiveFailed (void) 
{
	ABLi_pushBoolean(mission->checkObjectiveFailed());
}

//*****************************************************************************
void execGetEnemyDestroyed (void) 
{
	ABLi_pushBoolean(enemyDestroyed);
	enemyDestroyed = false;
}

//*****************************************************************************
void execGetFriendlyDestroyed (void) 
{
	ABLi_pushBoolean(friendlyDestroyed);
	friendlyDestroyed = false;
}

//*****************************************************************************
void execPlayerInCombat (void) 
{
	ABLi_pushBoolean(MechWarrior::anyPlayerInCombat());
}

//*****************************************************************************
void execGetSensorsActive (void) 
{
	ABLi_pushBoolean(SensorSystemManager::enemyInLOS);
}

//*****************************************************************************
void execGetCurrentMusicId (void) 
{
	ABLi_pushInteger(soundSystem->getCurrentMusicId());
}

void execGetMissionTuneId (void)
{
	ABLi_pushInteger(mission->getMissionTuneId());
}

//*****************************************************************************
// Trains (code/train.h, planning/future-features/TRAINS.md). The train is the
// number of its [Train<n>] block in the mission file; one that names no train
// does nothing and reads 0.

void execSetTrainSpeed (void) {

	//		PARAMS:	integer				train
	//				integer or real		speed wanted, metres a second (negative backs up)
	//
	//		Returns: nothing

	long train = ABLi_popInteger();
	float speed = ABLi_popIntegerReal();

	mc2::train::setSpeed(train, speed);
}

//*****************************************************************************

void execGetTrainSpeed (void) {

	//		PARAMS:	integer		train
	//
	//		Returns: real (its speed now, metres a second)

	long train = ABLi_popInteger();

	ABLi_pushReal(mc2::train::speed(train));
}

//*****************************************************************************

void execGetTrainCarsAlive (void) {

	//		PARAMS:	integer		train
	//
	//		Returns: integer (its cars neither destroyed nor disabled; 0: the whole train is dead)

	long train = ABLi_popInteger();

	ABLi_pushInteger(mc2::train::carsAlive(train));
}
