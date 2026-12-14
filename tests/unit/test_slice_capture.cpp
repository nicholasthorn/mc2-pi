// tests/unit/test_slice_capture.cpp
//
// GroundVehicleType::handleCollision (code/gvehicl.cpp), compiled from a source
// slice against stubs. A mech or vehicle that touches an enemy vehicle crushes
// it, and that included the vehicle it had been ordered to capture: closing
// in to capture a truck ran it over. As in the Vulkan remaster (ffd214382),
// the vehicle a unit is capturing is spared, if it can still be captured.

#include "doctest.h"

#include <cstddef>

namespace
{

enum ObjectClass { BATTLEMECH = 1, GROUNDVEHICLE, ELEMENTAL, BUILDING, TREEBUILDING, TERRAINOBJECT, TREE };
enum TacticalOrderCode { TACTICAL_ORDER_NONE, TACTICAL_ORDER_ATTACK_OBJECT, TACTICAL_ORDER_CAPTURE };
constexpr long ATTACKSOURCE_COLLISION = 3;
constexpr long MECH_COLLIDE = 9;

struct MultiPlayer
{
	bool isServer() { return true; }
};
MultiPlayer* MPlayer = nullptr;
float scenarioTime = 10.0f;
long turn = 1;
float gvTonnageCollisionThreshold = 10.0f;
float gvTreeDeflection = 1.0f;

namespace Stuff
{
struct Vector3D
{
	float x = 0.0f, y = 0.0f, z = 0.0f;
};
} // namespace Stuff

struct SoundSystem
{
	void playDigitalSample(long, Stuff::Vector3D) {}
};
SoundSystem sounds;
SoundSystem* soundSystem = &sounds;

struct WeaponShotInfo
{
	long damage = 0;
	void init(unsigned long, long, long dmg, long, float) { damage = dmg; }
};

struct GameObject;
using GameObjectPtr = GameObject*;

struct TacticalOrder
{
	TacticalOrderCode code = TACTICAL_ORDER_NONE;
	unsigned long targetWID = 0;
	GameObjectPtr ramTarget = nullptr;
	GameObjectPtr getRamTarget() { return ramTarget; }
};
using TacticalOrderPtr = TacticalOrder*;

struct Pilot
{
	TacticalOrder order;
	TacticalOrder* getCurTacOrder() { return &order; }
};

// A mech or vehicle: the one stub stands for GameObject, Mover and GroundVehicle.
struct GameObject
{
	ObjectClass objectClass = GROUNDVEHICLE;
	unsigned long wid = 0;
	long team = 0;
	bool captureable = true;
	bool pathLocks = false;
	bool deadByCrushed = false;
	long damageTaken = 0;
	unsigned long collisionFreeFromWID = 0;
	float collisionFreeTime = 0.0f;
	Pilot pilot;
	Stuff::Vector3D position;

	ObjectClass getObjectClass() { return objectClass; }
	unsigned long getWatchID(bool = true) { return wid; }
	long getTeamId() { return team; }
	long getCommanderId() { return team; }
	bool isFriendly(GameObjectPtr other) { return other->team == team; }
	bool isCaptureable(long capturingTeamID) { return captureable && (team != capturingTeamID); }
	Pilot* getPilot() { return &pilot; }
	unsigned long getCollisionFreeFromWID() { return collisionFreeFromWID; }
	float getCollisionFreeTime() { return collisionFreeTime; }
	void setCollisionFreeFromWID(unsigned long id) { collisionFreeFromWID = id; }
	void setCollisionFreeTime(float time) { collisionFreeTime = time; }
	void rotate(float) {}
	void bounceToAdjCell() {}
	long calcHitLocation(GameObjectPtr, long, long, long) { return 0; }
	float getTonnage() { return 40.0f; }
	Stuff::Vector3D& getPosition() { return position; }
	float relFacingTo(Stuff::Vector3D&) { return 0.0f; }
	void handleWeaponHit(WeaponShotInfo* shot, bool) { damageTaken += shot->damage; }
	long getWindowsVisible() { return turn; }
};
using MoverPtr = GameObject*;
using GroundVehiclePtr = GameObject*;

struct GroundVehicleType
{
	struct
	{
		struct
		{
			struct
			{
				float speed = 50.0f;
			} groundVehicle;
		} max;
	} dynamics;

	bool handleCollision(GameObjectPtr collidee, GameObjectPtr collider);
};

#include "vehicle_collision.inc"

// An enemy truck (team 1) and a mech of team 0 that runs into it.
struct Scene
{
	GroundVehicleType type;
	GameObject truck;
	GameObject mech;
	GameObject otherTruck;
	Scene()
	{
		truck.wid = 11;
		truck.team = 1;
		otherTruck.wid = 12;
		otherTruck.team = 1;
		mech.wid = 21;
		mech.objectClass = BATTLEMECH;
	}
	void orderCapture(GameObject& target)
	{
		mech.pilot.order.code = TACTICAL_ORDER_CAPTURE;
		mech.pilot.order.targetWID = target.wid;
	}
	bool crushed()
	{
		type.handleCollision(&truck, &mech);
		return truck.deadByCrushed && (truck.damageTaken > 0);
	}
};

} // namespace

TEST_CASE("vehicle collision: an enemy vehicle in the way is crushed")
{
	Scene scene;
	CHECK(scene.crushed());
}

TEST_CASE("vehicle collision: the vehicle being captured is not crushed")
{
	Scene scene;
	scene.orderCapture(scene.truck);
	CHECK_FALSE(scene.crushed());
	CHECK(scene.truck.damageTaken == 0);
}

TEST_CASE("vehicle collision: capturing another vehicle, or one that cannot be captured, still crushes")
{
	Scene other;
	other.orderCapture(other.otherTruck);
	CHECK(other.crushed());

	Scene locked;
	locked.truck.captureable = false;
	locked.orderCapture(locked.truck);
	CHECK(locked.crushed());
}

TEST_CASE("vehicle collision: a unit ramming the vehicle it captures still hits it")
{
	Scene scene;
	scene.orderCapture(scene.truck);
	scene.mech.pilot.order.ramTarget = &scene.truck;
	CHECK(scene.crushed());
}
