// ABL bindings: ids, time, selection, contacts, targets, weapons, memory cells, attackers and tac orders.
// Declared in ablmc2_internal.h with the other bindings; registered in initABL (ablmc2.cpp).
#include "ablmc2_internal.h"
#include "abl_list.h"

//*****************************************************************************

// A list function gave a script fewer entries than it had, because the
// script's array is shorter: said once a function, these run every frame.
void noteClippedList (bool& said, std::string_view function, long wanted, long given) {

	if (said || (given >= wanted))
		return;
	said = true;
	fprintf(stderr, "%.*s: %ld entries, the script's list holds %ld (said once)\n", static_cast<int>(function.size()), function.data(), wanted, given);
}

//*****************************************************************************

void execGetId (void) {

	//-----------------------------------------------------
	//
	//	GET ID function:
	//
	//		Returns object id of current object.
	//
	//		PARAMS:	none
	//
	//		RETURN: integer
	//
	//-----------------------------------------------------

	long partID = 0;
	if (CurObject)
		partID = CurObject->getPartId();
	ABLi_pushInteger(partID);
}

//***************************************************************************

void execGetTime (void) {

	//-----------------------------------------------------
	//
	//	GET TIME function:
	//
	//		Returns current mission(scenario) time.
	//
	//		PARAMS:	none
	//
	//		RETURN: real
	//
	//-----------------------------------------------------

	ABLi_pushReal(mission->actualTime);
}

//***************************************************************************

void execGetCutTime (void) {

	//-----------------------------------------------------
	//	GET CUT TIME: getTime, and the time a cut has held the battle
	//		still (holdAction), which the mission's clock does not count.
	//		PARAMS:	none
	//		RETURN: real
	//-----------------------------------------------------

	ABLi_pushReal(mission->actualTime + mission->heldTime);
}

//***************************************************************************

void execGetTimeLeft (void) {

	//-----------------------------------------------------
	//
	//	GET TIME function:
	//
	//		Returns mission(scenario) time left.
	//
	//		PARAMS:	none
	//
	//		RETURN: real
	//
	//-----------------------------------------------------

	if (mission->m_timeLimit > -1)
		if (mission->m_timeLimit - mission->actualTime > 0)
			ABLi_pushReal(mission->m_timeLimit - mission->actualTime);
		else
			ABLi_pushReal(0.0);
	else
		ABLi_pushReal(-1.0);
}

//*****************************************************************************

void execSelectObject (void) {

	//-----------------------------------------------------
	//
	//	SELECT OBJECT function:
	//
	//		Sets the specified object as the Current Object.
	//		It returns an error code if it fails, else it returns the
	//		id of the previous current object.
	//
	//				integer		object id
	//
	//		RETURN: integer		object id or error code (-1 = not an object)
	//
	//-----------------------------------------------------

	long objectID = ABLi_peekInteger();

	//---------------------------------------
	// Remember what the current object is...
	long curObjectID = 0;
	if (CurObject)
		curObjectID = CurObject->getPartId();

	GameObjectPtr newObject = getObject(objectID);
	if (newObject) {
		CurObject = newObject;
		ABLi_pokeInteger(curObjectID);
		}
	else
		ABLi_pokeInteger(-1);
}

//***************************************************************************

void execSelectWarrior (void) {

	//----------------------------------------------------------------------
	//
	//	SELECT WARRIOR function:
	//
	//		Sets the specified warrior as the Current Pilot. All pilot-assumed
	//		ABL functions reference the Current Pilot(Warrior).
	//		It returns an error code if it fails, else it returns the
	//		warrior id of the previous current pilot.
	//
	//				integer				warrior id
	//
	//		RETURN: integer				warrior id or error code (-1 = not a pilot)
	//
	//----------------------------------------------------------------------


	long warriorIndex = ABLi_popInteger();

	//---------------------------------------
	// Remember who the current warrior is...
	long curWarriorIndex = 0;
	if (CurWarrior)
		curWarriorIndex = CurWarrior->getIndex();

	CurWarrior = getWarrior(warriorIndex);
	ABLi_pushInteger(curWarriorIndex);
}

//*****************************************************************************

void execGetWarriorStatus (void) {

	//-----------------------------------------------------
	//
	//	GET WARRIOR STATUS function:
	//
	//		Returns the status of the warrior.
	//
	//		PARAMS:	integer				warrior id 
	//
	//		RETURN: integer				status
	//
	//-----------------------------------------------------

	long warriorId = ABLi_peekInteger();

	MechWarriorPtr warrior = getWarrior(warriorId);
	if (warrior)
		ABLi_pokeInteger(warrior->getStatus());
	else
		ABLi_pokeInteger(-1);
}

//*****************************************************************************

void execGetContacts (void) {

	//-----------------------------------------------------
	//
	//	GET CONTACTS function:
	//
	//		Returns a sorted list of all criteria'd contacts for the pilot.
	//
	//		PARAMS:	integer[]			contact list
	//
	//				integer				contact criteria
	//
	//				integer				sort criteria
	//
	//		RETURN: integer				result code
	//
	//-----------------------------------------------------

	int* contactList = ABLi_popIntegerPtr();
	// some brains declare a 30 or 32-entry list and a team can have more contacts (abl_list.h)
	const long listBytes = ABLi_lastPointerSize();
	int contactCriteria = ABLi_popInteger();
	int sortCriteria = ABLi_popInteger();
	
	long wanted = 0;
	long numContacts = mc2::abl::fillCounted<MAX_CONTACTS_PER_SENSOR>(contactList, listBytes, [&](int* list) {
		return CurObject->getContacts(list, contactCriteria, sortCriteria);
	}, &wanted);
	static bool said = false;
	noteClippedList(said, "getcontacts", wanted, numContacts);
	ABLi_pushInteger(numContacts);

	for (long i = 0; i < numContacts; i++) {
		GameObjectPtr obj = ObjectManager->get(contactList[i]);
		Assert(obj != NULL, 0, " NULL contact");
		contactList[i] = obj->getPartId();
	}
}

//*****************************************************************************

void execGetEnemyCount (void) {

	//-----------------------------------------------------
	//
	//	GET ENEMY COUNT function:
	//
	//		Returns number of sighted enemies.
	//
	//		PARAMS:	integer				object id
	//
	//		RETURN: integer				result code
	//
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();

	long result = -1;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		if ((objectId >= OBJ_ID_FIRST_TEAM) && (objectId <= OBJ_ID_LAST_TEAM)) {
			TeamPtr team = teamFromObjectId(objectId);
			if (team)
				result = SensorManager->getTeamSensor(team->getId())->numContacts;
		}
		}
	else {
		GameObjectPtr object = getObject(objectId);
		if (object) {
			if (object->isMover()) {
				if (object->getTeam())
					result = SensorManager->getTeamSensor(object->getTeamId())->numContacts;
				}
			else
				switch (object->getObjectClass()) {
					case BUILDING:
					case ARTILLERY:
						if (object->getTeamId() > -1)
							result = SensorManager->getTeamSensor(object->getTeamId())->numContacts;
						break;
				}
		}
	}

	ABLi_pushInteger(result);
}

//*****************************************************************************

void execSelectContact (void) {

	//-----------------------------------------------------
	//
	//	SELECT CONTACT function:
	//
	//		Sets the specified contact as the Current Contact. All pilot
	//		contact-related ABL functions reference the Current Contact.
	//		The Current Pilot's contact lists are referenced.
	//
	//		PARAMS:	integer				contact handle
	//
	//		RETURN: integer				error code (1 = not a contact)
	//
	//-----------------------------------------------------

	long type = ABLi_popInteger();
	long id = ABLi_popInteger();

	long code = -1;
	if (CurObject->isMover()) {
		MoverPtr me = (MoverPtr)CurObject;
		MoverPtr object = (MoverPtr)ObjectManager->findByPartId(id);
		//-------------------------------------------------------
		// Passed an object id, so select it if it's a contact...
		if (object && object->getTeam() && object->getContactStatus(me->getTeam()->getId(), true) != CONTACT_NONE) {
			CurContact = object;
			code = NO_ERR;
			}
		else
			code = 1;
	}

	ABLi_pushInteger(code);
}

//*****************************************************************************

void execIsContact (void) {

	long objectId = ABLi_popInteger();
	long criteria = ABLi_popInteger();
	long select = ABLi_popInteger();

	long result = -1;
	if (CurObject->isMover() && CurObject->getTeam()) {
		GameObjectPtr object = getObject(objectId);
		if (object->isMover() && (SensorManager->getTeamSensor(CurObject->getTeamId())->meetsCriteria(CurObject, (MoverPtr)object, criteria))) {
			result = objectId;
			if (select)
				CurContact = object;
			}
		else
			result = 0;
	}

	ABLi_pushInteger(result);
}

//*****************************************************************************

void execGetContactId (void) {

	//-----------------------------------------------------
	//
	//	GET CONTACT ID function:
	//
	//		Retrieves the current contact's object id number.
	//
	//		PARAMS:	none
	//
	//		RETURN: integer				contact's object id
	//
	//-----------------------------------------------------

	long result = 0;
	if (CurContact)
		result = CurContact->getPartId();

	ABLi_pushInteger(result);
}

//*****************************************************************************

void execGetContactStatus (void) {

	//-----------------------------------------------------
	//
	//	GET CONTACT STATUS function:
	//
	//		Retrieves the contact status of the current contact.
	//
	//		PARAMS:	@integer			is set to tag state, if any
	//
	//		RETURN: integer				contact's status
	//
	//-----------------------------------------------------

	int* contactTagged = ABLi_popIntegerPtr();

	*contactTagged = 0;

	long status = 0;
	if (CurContact && CurObject->isMover())
		status = ((MoverPtr)CurContact)->getContactStatus(CurObject->getTeamId(), true);
	ABLi_pushInteger(status);
}

//*****************************************************************************

void execGetContactRelativePosition (void) {

	//-----------------------------------------------------
	//
	//	GET CONTACT RELATIVE POSITION function:
	//
	//		Retrieves the range and angle to the current contact.
	//
	//		PARAMS:	@real				is set to the range (in meters) to contact
	//
	//				@real				is set to the angle (in degrees) to contact
	//
	//		RETURN: integer				error code
	//
	//-----------------------------------------------------

	float* range = ABLi_popRealPtr();
	float* angle = ABLi_popRealPtr();

	*range = -1.0;
	*angle = 0.0;

	long result = 1;
	if (CurContact && CurObject) {
		*range = CurObject->distanceFrom(CurContact->getPosition());
		*angle = CurObject->relFacingTo(CurContact->getPosition());
		result = NO_ERR;
	}

	ABLi_pushInteger(result);
}

//***************************************************************************

void execSetTarget (void) {

	long attackerId = ABLi_popInteger();
	long targetId = ABLi_popInteger();

	GameObjectPtr target = getObject(targetId);
	if ((attackerId >= MIN_UNIT_PART_ID) && (attackerId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		long numObjects = getMovers(attackerId, moverList);
		for (long i = 0; i < numObjects; i++) {
			MechWarriorPtr pilot = moverList[i]->getPilot();
			if (pilot) {
				pilot->setCurrentTarget(target);
				pilot->getVehicle()->calcFireRanges();
			}
		}
		}
	else {
		GameObjectPtr attacker = getObject(attackerId);
		if (attacker) {
			MechWarriorPtr pilot = ((MoverPtr)attacker)->getPilot();
			if (pilot) {
				pilot->setCurrentTarget(target);
				pilot->getVehicle()->calcFireRanges();
			}
		}
	}
}

//*****************************************************************************

void execGetTarget (void) {

	long objectId = ABLi_popInteger();

	long partID = 0;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		}
	else {
		GameObjectPtr object = getObject(objectId);
		if (object && object->isMover()) {
			MechWarriorPtr pilot = ((MoverPtr)object)->getPilot();
			Assert(pilot != NULL, 0, " execHbGetTarget:No pilot in mover! ");
			GameObjectPtr target = pilot->getCurrentTarget();
			if (target)
				partID = target->getPartId();
		}
	}
	ABLi_pushInteger(partID);
}

//*****************************************************************************

void execGetWeaponsReady (void) {

	int* weaponList = ABLi_popIntegerPtr();
	int listSize = ABLi_popInteger();

	long numWeapons = 0;
	if (CurObject->isMover())
		numWeapons = ((MoverPtr)CurObject)->getWeaponsReady(weaponList, listSize);

	ABLi_pushInteger(numWeapons);
}

//*****************************************************************************

void execGetWeaponsLocked (void) {

	int* weaponList = ABLi_popIntegerPtr();
	int listSize = ABLi_popInteger();

	long numWeapons = 0;
	if (CurObject->isMover())
		numWeapons = ((MoverPtr)CurObject)->getWeaponsLocked(weaponList, listSize);

	ABLi_pushInteger(numWeapons);
}

//*****************************************************************************

void execGetWeaponsInRange (void) {

	int* weaponList = ABLi_popIntegerPtr();
	int listSize = ABLi_popInteger();

	GameObjectPtr target = CurWarrior->getCurrentTarget();
	long numWeapons = 0;
	if (CurObject->isMover() && target)
		numWeapons = ((MoverPtr)CurObject)->getWeaponsInRange(weaponList, listSize, CurObject->distanceFrom(target->getPosition()));

	ABLi_pushInteger(numWeapons);
}

//*****************************************************************************

void execGetWeaponShots (void) {

	long weaponIndex = ABLi_popInteger();

	long numShots = 0;
	if (CurObject->isMover())
		numShots = ((MoverPtr)CurObject)->getWeaponShots(weaponIndex);

	ABLi_pushInteger(numShots);
}

//*****************************************************************************

void execGetWeaponRanges (void) {

	//-----------------------------------------------------
	//
	//	GET WEAPON RANGES function:
	//
	//		Returns the range in meters for the object's shortest,
	//		optimal and longest weapon ranges.
	//
	//		PARAMS:	integer				object id
	//
	//				real[3]				list to store weapon ranges
	//
	//		RETURN: none
	//
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	float* rangeList = ABLi_popRealPtr();

	GameObjectPtr object = getObject(objectId);
	if (object && object->isMover()) {
		rangeList[0] = ((MoverPtr)object)->getMinFireRange();
		rangeList[1] = ((MoverPtr)object)->getOptimalFireRange();
		rangeList[2] = ((MoverPtr)object)->getMaxFireRange();
		}
	else
		rangeList[0] = rangeList[1] = rangeList[2] = 0.0;
}

//*****************************************************************************

void execGetObjectPosition (void) {

	long objectId = ABLi_popInteger();
	float* coordList = ABLi_popRealPtr();

	coordList[0] = 0.0;
	coordList[1] = 0.0;
	coordList[2] = 0.0;
		
	GameObjectPtr obj = getObject(objectId);
	if (obj) {
		glm::vec3 pos = obj->getPosition();
		coordList[0] = pos.x;
		coordList[1] = pos.y;
		coordList[2] = pos.z;
	}
}

//*****************************************************************************

void execGetIntegerMemory (void) {

	//-----------------------------------------------------
	//
	//	GET MEMORY INTEGER function:
	//
	//		Returns current integer value in memory cell of pilot.
	//
	//		PARAMS:	integer
	//
	//		RETURN: integer
	//
	//-----------------------------------------------------

	long memIndex = ABLi_peekInteger();
	ABLi_pokeInteger(CurWarrior->getIntegerMemory(memIndex));
}

//*****************************************************************************

void execGetRealMemory (void) {

	//-----------------------------------------------------
	//
	//	GET MEMORY REAL function:
	//
	//		Returns current real value in memory cell of pilot.
	//
	//		PARAMS:	integer
	//
	//		RETURN: real
	//
	//-----------------------------------------------------

	long memIndex = ABLi_peekInteger();
	ABLi_pokeReal(CurWarrior->getRealMemory(memIndex));
}

//*****************************************************************************

void execGetAlarmTriggers (void) {

	//-----------------------------------------------------
	//
	//	GET ALARM TRIGGERS function:
	//
	//		Returns number of triggers for the current combat event handler.
	//		It also fills the list with all of the trigger ids for this
	//		frame(call).
	//
	//		PARAMS:	integer[]
	//
	//		RETURN: integer
	//
	//-----------------------------------------------------

	int* triggerList = ABLi_popIntegerPtr();
	const long listBytes = ABLi_lastPointerSize();
	ABLi_pushInteger(mc2::abl::fillCounted<MAX_ALARM_TRIGGERS>(triggerList, listBytes, [&](int* list) {
		return CurWarrior->getEventHistory(CurAlarm, list);
	}));
}

//*****************************************************************************

void execGetChallenger (void) {

	//-----------------------------------------------------
	//
	//	GET CHALLENGER function:
	//
	//		Returns the challenger for the specified object.
	//
	//		PARAMS:	integer				object id
	//
	//		RETURN: integer				challenger object id
	//
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();

	long challengerPartID = 0;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		}
	else {
		GameObjectPtr object = getObject(objectId);
		if (object) {
			if (object->isMover()) {
				GameObjectPtr challenger = ((MoverPtr)object)->getChallenger();
				if (challenger)
					challengerPartID = challenger->getPartId();
			}
		}
	}

	ABLi_pushInteger(challengerPartID);
}

//*****************************************************************************

void execGetTimeWithoutOrders (void) {

	//-----------------------------------------------------
	//
	//	GET TIME WITHOUT ORDERS function:
	//
	//		Returns the current pilot's time (in secs) without orders.
	//
	//		PARAMS:	none
	//
	//		RETURN: real				time (in seconds)
	//
	//-----------------------------------------------------

	ABLi_pushReal(0.0);
	if (CurWarrior) {
		float lastTime = CurWarrior->getTimeOfLastOrders();
		if (lastTime >= 0.0)
			ABLi_pokeReal(scenarioTime - lastTime);
	}
}

//*****************************************************************************

void execGetFireRanges (void) {

	//-----------------------------------------------------
	//
	//	GET FIRE RANGES function:
	//
	//		Retrieves the current settings for SHORT, MEDIUM and LONG range,
	//		as well as MAX WEAPON range
	//
	//		PARAMS:	@real[4]			sets the game's current ranges (meters)				
	//
	//		RETURN: none
	//
	//-----------------------------------------------------

	float* ranges = ABLi_popRealPtr();

	ranges[0] = WeaponRange[FIRERANGE_SHORT];
	ranges[1] = WeaponRange[FIRERANGE_MEDIUM];
	ranges[2] = WeaponRange[FIRERANGE_LONG];
	ranges[3] = 250.0; //No one should use this in MC2!
}

//*****************************************************************************

void execGetAttackers (void) {

	//-----------------------------------------------------
	//
	//	GET ATTACKERS function:
	//
	//		Retrieves all objects that have attacked current pilot
	//		in the last x seconds.
	//
	//		PARAMS:	@integer[]			attacker list (make it big!)
	//
	//				real				seconds
	//
	//		RETURN: integer				num attackers
	//
	//-----------------------------------------------------


	int* attackers = ABLi_popIntegerPtr();
	const long listBytes = ABLi_lastPointerSize();
	float seconds = ABLi_popReal();

	long numAttackers = 0;
	if (CurWarrior) {
		long wanted = 0;
		numAttackers = mc2::abl::fillCounted<MAX_ATTACKERS>(attackers, listBytes, [&](int* list) {
			return CurWarrior->getAttackers((unsigned int*)list, seconds);
		}, &wanted);
		static bool said = false;
		noteClippedList(said, "getattackers", wanted, numAttackers);
	}
	ABLi_pushInteger(numAttackers);
}

//*****************************************************************************

void execGetAttackerInfo (void) {

	//-----------------------------------------------------
	//
	//	GET ATTACKER INFO function:
	//
	//		If the object has attacked the current pilot, it returns the #
	//		of seconds since the last attack (FUTURE: may return # of hits,
	//		damage done, etc. thru params). If the object never attacked
	//		'em, returns -1.0.
	//
	//		PARAMS:	integer				attacker id
	//
	//		RETURN: real				seconds since last attack
	//
	//-----------------------------------------------------

	unsigned long attackerId = ABLi_popInteger();

	float timeSince = 1000000.0;
	if ((attackerId >= MIN_UNIT_PART_ID) && (attackerId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		}
	else {
		if (CurWarrior) {
			AttackerRecPtr attackerRec = CurWarrior->getAttackerInfo(attackerId);
			if (attackerRec)
				timeSince = scenarioTime - attackerRec->lastTime;
		}
	}
	ABLi_pushReal(timeSince);
}

//*****************************************************************************

void execSetChallenger (void) {

	//-----------------------------------------------------
	//
	//	SET CHALLENGER function:
	//
	//		Sets the challenger for the specified object.
	//
	//		PARAMS:	integer				object1
	//
	//				integer				object2 (challenger)
	//
	//		RETURN: integer				error code
	//
	//-----------------------------------------------------

	long victimId = ABLi_popInteger();
	long challengerId = ABLi_popInteger();

	long result = NO_ERR;
	
	if ((challengerId >= MIN_UNIT_PART_ID) && (challengerId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		result = -1;
		}
	else {
		GameObjectPtr challenger = getObject(challengerId);
		GameObjectPtr victim = getObject(victimId);
		if (victim && victim->isMover())
			((MoverPtr)victim)->setChallenger(challenger);
		else
			result = -2;
	}
	ABLi_pushInteger(result);
}

//*****************************************************************************

void execSetIntegerMemory (void) {

	long memIndex = ABLi_popInteger();
	long memValue = ABLi_popInteger();
	CurWarrior->setIntegerMemory(memIndex, memValue);
}

//***************************************************************************

void execSetRealMemory (void) {

	long memIndex = ABLi_popInteger();
	float memValue = ABLi_popReal();
	CurWarrior->setRealMemory(memIndex, memValue);
}

//*****************************************************************************

void execHasMoveGoal (void) {

	bool result = false;
	if (CurWarrior)
		result = (CurWarrior->getMoveNewGoal() && CurWarrior->hasMoveGoal());
	ABLi_pushBoolean(result);
}

//*****************************************************************************

void execHasMovePath (void) {

	bool result = false;
	if (CurWarrior)
		result = (CurWarrior->getMovePath() && !CurWarrior->getMoveNewGoal());
	ABLi_pushBoolean(result);
}

//*****************************************************************************

void execSortWeapons (void) {


	int* weaponList = ABLi_popIntegerPtr();
	long listSize = ABLi_popInteger();
	long sortType = ABLi_popInteger();
	// registered with a result: leave one (it pushed none and unbalanced the stack)
	ABLi_pushInteger(0);

	long valueList[50];
	if (CurObject && CurObject->isMover())
		((MoverPtr)CurObject)->sortWeapons(weaponList, valueList, listSize, sortType, true);
}

//*****************************************************************************

void execGetVisualRange (void) {

	//-----------------------------------------------------
	//
	//	GET VISUAL RANGE function:
	//
	//		Returns visual range of the indicated object (taking into
	//		account the infamous Beagle Probe).
	//
	//		PARAMS:	integer				object id
	//
	//		RETURN: real				range in meters
	//
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();

	float range = 0.0;
	GameObjectPtr object = NULL;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		range = -1;
		}
	else {
		object = getObject(objectId);
		if (object && object->isMover())
			range = ((MoverPtr)object)->getVisualRange();
	}
	ABLi_pushReal(range);
}

//*****************************************************************************

void execGetUnitMates (void) {

	//-----------------------------------------------------
	//
	//	GET UNIT MATES function:
	//
	//		Returns number and list of unit mates of the specified object.
	//
	//		PARAMS:	integer			object (unit) id
	//
	//				integer[]		object list
	//
	//		RETURN: integer			num objects in unit
	//
	//-----------------------------------------------------


	long objectId = ABLi_popInteger();
	int* mateList = ABLi_popIntegerPtr();
	// the script's list may be shorter than the unit (Carver V Redux mission
	// 14 passes an integer[1]): fill what it holds, and say so
	const long listSize = ABLi_lastPointerSize();

	long numObjects = 0;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		numObjects = getMovers(objectId, moverList);
		}
	else {
		GameObjectPtr object = getObject(objectId);
		if (object && object->isMover()) {
			MoverGroupPtr group = ((MoverPtr)object)->getGroup();
			if (group)
				numObjects = group->getMovers(moverList);
		}
	}
	const long numObjs = mc2::abl::listEntries(listSize, numObjects);
	if (numObjs < numObjects)
		fprintf(stderr, "getunitmates: unit %ld has %ld movers, the script's list holds %ld\n", objectId, numObjects, numObjs);
	for (long i = 0; i < numObjs; i++)
		mateList[i] = moverList[i]->getPartId();
	ABLi_pushInteger(numObjs);		
}

//*****************************************************************************

// A tac order's list: TacticalOrder::getParamData fills entries 0 to 13
// (getLastTacOrder), and getTacOrder adds the pilot's main goal as 17 and 18
constexpr std::size_t TACORDER_ORDER_ENTRIES = 14;
constexpr std::size_t TACORDER_PARAM_LIST_ENTRIES = 19;

void execGetTacOrder(void) {

	//-----------------------------------------------------
	//
	//	GET TACORDER:
	//
	//		Retrieves the current tactical order for the specified object.
	//		Also sets the order time and order parameters, which are passed
	//		as call-by-ref parameters.
	//
	//		PARAMS:	integer				object id
	//
	//				@real				time order was given
	//
	//				integer[]			order parameters (size of list varies by order)
	//
	//		RETURN: integer				tac order code
	//
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	float* time = ABLi_popRealPtr();
	int* paramList = ABLi_popIntegerPtr();
	// fill what the script's array holds (abl_list.h)
	const long listBytes = ABLi_lastPointerSize();
	
	long code = 0;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		}
	else {
		GameObjectPtr object = getObject(objectId);
		if (object && object->isMover()) {
			MechWarriorPtr pilot = ((MoverPtr)object)->getPilot();
			if (pilot) {
				mc2::abl::fillBounded<TACORDER_PARAM_LIST_ENTRIES>(paramList, listBytes, [&](int* list) {
					code = pilot->getCurTacOrder()->getParamData(time, list);
					GameObjectPtr goalObj = NULL;
					glm::vec3 goalLoc;
					float goalRange = 0.0;
					list[17] = pilot->getMainGoal(goalObj, goalLoc, goalRange);
					list[18] = goalObj ? goalObj->getPartId() : 0;
				});
			}
		}
	}

	ABLi_pushInteger(code);
}	

//*****************************************************************************

void execGetLastTacOrder(void) {

	//-----------------------------------------------------
	//
	//	GET LAST TACORDER:
	//
	//		Retrieves the last tactical order for the specified object.
	//		Also sets the order time and order parameters, which are passed
	//		as call-by-ref parameters.
	//
	//		PARAMS:	integer				object id
	//
	//				@real				time order was given
	//
	//				integer[]			order parameters (size of list varies by order)
	//
	//		RETURN: integer				tac order code
	//
	//-----------------------------------------------------

	long objectId = ABLi_popInteger();
	float* time = ABLi_popRealPtr();
	int* paramList = ABLi_popIntegerPtr();
	// fill what the script's array holds (abl_list.h)
	const long listBytes = ABLi_lastPointerSize();
	
	long code = 0;
	if ((objectId >= MIN_UNIT_PART_ID) && (objectId <= MAX_UNIT_PART_ID)) {
		//--------------------------------------------
		// We have a group.  Act accordingly.
		// Run through all objects fitting the group.
		}
	else {
		GameObjectPtr object = getObject(objectId);
		if (object && object->isMover()) {
			MechWarriorPtr pilot = ((MoverPtr)object)->getPilot();
			if (pilot)
				mc2::abl::fillBounded<TACORDER_ORDER_ENTRIES>(paramList, listBytes, [&](int* list) {
					code = pilot->getLastTacOrder()->getParamData(time, list);
				});
		}
	}

	ABLi_pushInteger(code);
}	
