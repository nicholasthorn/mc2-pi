// tests/unit/test_slice_refit.cpp
//
// Small rules of units, cut from their files and compiled against stubs; from
// the Vulkan remaster:
//
// - d2288650f: a mech shut down for a repair wakes when its truck is lost.
// - 889c27431: a mech with no way to the repair bay leaves the bay free.
// - 5dc68215e: a leg's status follows its damage, and a gate keeps the unit
//   nearest to it, not the last one asked.
#include "doctest.h"

#include <math/glm_config.h>

#include <map>

namespace
{

enum { BUILDING, BATTLEMECH, GROUNDVEHICLE, ELEMENTAL };
enum { OBJECT_STATUS_NORMAL, OBJECT_STATUS_DISABLED, OBJECT_STATUS_DESTROYED, OBJECT_STATUS_SHUTDOWN, OBJECT_STATUS_SHUTTING_DOWN };
enum { ORDER_ORIGIN_SELF };
enum { TACTICAL_ORDER_NONE, TACTICAL_ORDER_GETFIXED };
enum { RADIO_MOVE_BLOCKED, RADIO_CRIPPLED };
enum { IS_DAMAGE_NONE, IS_DAMAGE_DESTROYED };
enum { MECH_BODY_LOCATION_LLEG, MECH_BODY_LOCATION_RLEG };
enum { LEG_STATUS_NORMAL, LEG_STATUS_IMPAIRED_RIGHT, LEG_STATUS_IMPAIRED_LEFT, LEG_STATUS_DESTROYED };
enum { PILOT_ALARM_VEHICLE_INCAPACITATED };
#ifndef NO_ERR
#define NO_ERR 0
#endif
#ifndef TRUE
#define TRUE 1
#endif

struct GameObject
{
	int kind = BATTLEMECH;
	int status = OBJECT_STATUS_NORMAL;
	long team = 0;
	glm::vec3 position{0.0f};
	unsigned long refitBuddyWID = 0;
	int getObjectClass() const { return kind; }
	bool isDestroyed() const { return status == OBJECT_STATUS_DESTROYED; }
	bool isDisabled() const { return status == OBJECT_STATUS_DISABLED || isDestroyed(); }
	bool isMover() const { return kind != BUILDING; }
	long getTeamId() const { return team; }
	glm::vec3 getPosition() const { return position; }
};
using GameObjectPtr = GameObject*;
struct Mover : GameObject
{
	bool jumping = false;
	bool isJumping() const { return jumping; }
};
using MoverPtr = Mover*;
struct GroundVehicle : Mover { bool refitting = false; };
using GroundVehiclePtr = GroundVehicle*;
struct Building : GameObject {};
using BuildingPtr = Building*;

std::map<unsigned long, GameObject*> objects;
struct ObjectManagerStub
{
	GameObject* getByWatchID(unsigned long wid)
	{
		const auto it = objects.find(wid);
		return it == objects.end() ? nullptr : it->second;
	}
};
ObjectManagerStub objectManager;
ObjectManagerStub* ObjectManager = &objectManager;

struct Order { int code = TACTICAL_ORDER_NONE; };
struct MechWarrior
{
	Mover* vehicle = nullptr;
	Order order;
	int poweredUp = 0;
	int messages = 0;
	MoverPtr getVehicle() { return vehicle; }
	int getVehicleStatus() { return vehicle->status; }
	void orderPowerUp(bool, long) { ++poweredUp; }
	Order* getCurTacOrder() { return &order; }
	void clearCurTacOrder() { order.code = TACTICAL_ORDER_NONE; }
	void radioMessage(int) { ++messages; }
	void triggerAlarm(int, int) {}
	void releaseLostRefitBuddy(void);
	void releaseRefitBuddy(void);
	long handleNoMovePath(void);
};

struct BodyPart { int damageState = IS_DAMAGE_NONE; };
struct BattleMech
{
	BodyPart body[2];
	long legStatus = LEG_STATUS_NORMAL;
	bool sentCrippledMsg = false;
	bool inRecoverUpdate = false;
	MechWarrior* pilot = nullptr;
	long calcLegStatus(void);
};

struct Gate : GameObject
{
	MoverPtr closestObject = nullptr;
	bool reasonToOpen = false;
};
using GatePtr = Gate*;
struct GateType
{
	float openRadius = 10.0f;
	bool handleCollision(GameObjectPtr collidee, GameObjectPtr collider);
};

#include "lost_refit_buddy.inc"
#include "no_move_path.inc"
#include "leg_status.inc"
#include "gate_collision.inc"

} // namespace

TEST_CASE("repairs: a mech wakes when its truck is lost, and not while it works")
{
	Mover mech;
	mech.status = OBJECT_STATUS_SHUTDOWN;
	mech.refitBuddyWID = 5;
	GroundVehicle truck;
	truck.kind = GROUNDVEHICLE;
	objects = {{5, &truck}};
	MechWarrior pilot;
	pilot.vehicle = &mech;

	pilot.releaseLostRefitBuddy();
	CHECK(mech.refitBuddyWID == 5);
	CHECK(pilot.poweredUp == 0);

	truck.status = OBJECT_STATUS_DESTROYED;
	mech.status = OBJECT_STATUS_SHUTTING_DOWN;	// it cannot start up until it is down
	pilot.releaseLostRefitBuddy();
	CHECK(mech.refitBuddyWID == 5);
	mech.status = OBJECT_STATUS_SHUTDOWN;
	pilot.releaseLostRefitBuddy();
	CHECK(mech.refitBuddyWID == 0);
	CHECK(pilot.poweredUp == 1);

	mech.refitBuddyWID = 6;	// removed from the mission
	mech.status = OBJECT_STATUS_NORMAL;
	pilot.releaseLostRefitBuddy();
	CHECK(mech.refitBuddyWID == 0);
	CHECK(pilot.poweredUp == 1);
	objects.clear();
}

TEST_CASE("repairs: a truck forgets a mech that is lost")
{
	GroundVehicle truck;
	truck.kind = GROUNDVEHICLE;
	truck.refitting = true;
	truck.refitBuddyWID = 7;
	Mover mech;
	mech.status = OBJECT_STATUS_DISABLED;
	objects = {{7, &mech}};
	MechWarrior driver;
	driver.vehicle = &truck;
	driver.releaseLostRefitBuddy();
	CHECK(truck.refitBuddyWID == 0);
	CHECK_FALSE(truck.refitting);
	objects.clear();
}

TEST_CASE("repairs: a destroyed bay is not a lost truck")
{
	Building bay;
	bay.kind = BUILDING;
	bay.status = OBJECT_STATUS_DESTROYED;
	Mover mech;
	mech.refitBuddyWID = 8;
	objects = {{8, &bay}};
	MechWarrior pilot;
	pilot.vehicle = &mech;
	pilot.releaseLostRefitBuddy();
	CHECK(mech.refitBuddyWID == 8);
	objects.clear();
}

TEST_CASE("repairs: no way to the bay leaves the bay free")
{
	Building bay;
	bay.kind = BUILDING;
	bay.refitBuddyWID = 3;
	Mover mech;
	mech.refitBuddyWID = 8;
	objects = {{8, &bay}, {3, &mech}};
	MechWarrior pilot;
	pilot.vehicle = &mech;
	pilot.order.code = TACTICAL_ORDER_GETFIXED;
	pilot.handleNoMovePath();
	CHECK(bay.refitBuddyWID == 0);
	CHECK(mech.refitBuddyWID == 0);
	CHECK(pilot.order.code == TACTICAL_ORDER_NONE);
	CHECK(pilot.messages == 1);
	objects.clear();
}

TEST_CASE("legs: the status follows the damage, the message comes once")
{
	MechWarrior pilot;
	BattleMech mech;
	mech.pilot = &pilot;
	mech.body[MECH_BODY_LOCATION_RLEG].damageState = IS_DAMAGE_DESTROYED;
	CHECK(mech.calcLegStatus() == LEG_STATUS_IMPAIRED_RIGHT);
	CHECK(pilot.messages == 1);

	mech.legStatus = LEG_STATUS_NORMAL;	// a loaded save: the message was sent before it
	CHECK(mech.calcLegStatus() == LEG_STATUS_IMPAIRED_RIGHT);
	mech.body[MECH_BODY_LOCATION_RLEG].damageState = IS_DAMAGE_NONE;	// repaired, then the other one
	CHECK(mech.calcLegStatus() == LEG_STATUS_NORMAL);
	mech.body[MECH_BODY_LOCATION_LLEG].damageState = IS_DAMAGE_DESTROYED;
	CHECK(mech.calcLegStatus() == LEG_STATUS_IMPAIRED_LEFT);
	CHECK(pilot.messages == 1);
}

TEST_CASE("gates: the nearest unit is kept, whatever the order they come in")
{
	Mover near_, far_;
	near_.position = {2.0f, 0.0f, 0.0f};
	far_.position = {8.0f, 0.0f, 0.0f};
	GateType type;
	for (bool nearFirst : {true, false})
	{
		CAPTURE(nearFirst);
		Gate gate;
		type.handleCollision(&gate, nearFirst ? &near_ : &far_);
		type.handleCollision(&gate, nearFirst ? &far_ : &near_);
		CHECK(gate.closestObject == &near_);
	}
	Gate gate;
	type.handleCollision(&gate, &near_);
	near_.status = OBJECT_STATUS_DESTROYED;	// a wreck is not under the gate
	type.handleCollision(&gate, &far_);
	CHECK(gate.closestObject == &far_);
}
