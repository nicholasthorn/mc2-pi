// tests/unit/test_slice_explosion.cpp
//
// GameObjectManager::createExplosion (code/objmgr.cpp), compiled from a source
// slice against stubs. Ported from the Vulkan remaster (7d82975b1): an effect
// whose object type is missing, or is neither an explosion nor a fire, must be
// turned down before a carnage slot is recycled. Recycling finishes whatever
// the slot holds, so a wrong type used to put out a live fire or explosion.

#include "math/mc2_xform.h"
#include "doctest.h"

#include <cstddef>
#include <initializer_list>

namespace
{

constexpr long INVALID_OBJECT = -1;
enum ObjectClass { EXPLOSION = 1, FIRE = 2, BUILDING = 3 };
enum CarnageEnumType { CARNAGE_NONE, CARNAGE_FIRE, CARNAGE_EXPLOSION };

struct GameObject;
using GameObjectPtr = GameObject*;

struct ObjectType
{
	ObjectClass objectClass = EXPLOSION;
	ObjectClass getObjectClass() const { return objectClass; }
};
using ObjectTypePtr = ObjectType*;

struct Carnage
{
	CarnageEnumType carnageType = CARNAGE_NONE;
	int finished = 0;
	bool exists = false;
	void finishNow() { finished++; }
	void init(CarnageEnumType type) { carnageType = type; }
	void init(long) {}
	void init(bool, ObjectTypePtr) {}
	void setPosition(glm::vec3&) {}
	void setExtentRadius(float) {}
	void setExplDmg(float) {}
	void setExists(bool set) { exists = set; }
	void setOwner(GameObjectPtr) {}
};
using CarnagePtr = Carnage*;

struct WeaponEffects
{
	long objNum = INVALID_OBJECT;
	long GetEffectObjNum(long) const { return objNum; }
};
WeaponEffects effects;
WeaponEffects* weaponEffects = &effects;

struct GameObjectManager
{
	ObjectTypePtr type = nullptr;	// what every handle resolves to
	Carnage pool[2];
	long currentCarnageIndex = 0;

	// as in objmgr.cpp: the next slot is finished and handed out
	CarnagePtr getCarnage(CarnageEnumType carnageType)
	{
		currentCarnageIndex = (currentCarnageIndex + 1) % 2;
		pool[currentCarnageIndex].finishNow();
		pool[currentCarnageIndex].init(carnageType);
		return &pool[currentCarnageIndex];
	}
	ObjectTypePtr getObjectType(long) { return type; }

	CarnagePtr createExplosion(long effectId, GameObjectPtr owner, glm::vec3& position,
		float damage, float radius);
};

// the impact decal hook (render only, code/impactdecals.h): nothing to draw here
namespace impactdecals {
void explosion(const glm::vec3&, float) {}
}

#include "create_explosion.inc"

} // namespace

TEST_CASE("createExplosion: a missing or wrong object type recycles no carnage slot")
{
	GameObjectManager objects;
	objects.pool[1].carnageType = CARNAGE_FIRE;	// a fire burning in the next slot
	glm::vec3 position;
	effects.objNum = 7;

	// an effect-only entry whose type is not loaded
	CHECK(objects.createExplosion(0, nullptr, position, 10.0f, 20.0f) == nullptr);
	CHECK(objects.currentCarnageIndex == 0);
	CHECK(objects.pool[1].finished == 0);
	CHECK(objects.pool[1].carnageType == CARNAGE_FIRE);

	// a type that is neither an explosion nor a fire
	ObjectType building;
	building.objectClass = BUILDING;
	objects.type = &building;
	CHECK(objects.createExplosion(0, nullptr, position, 10.0f, 20.0f) == nullptr);
	CHECK(objects.currentCarnageIndex == 0);
	CHECK(objects.pool[1].finished == 0);
	effects.objNum = INVALID_OBJECT;
}

TEST_CASE("createExplosion: an explosion or fire type takes the next slot")
{
	GameObjectManager objects;
	glm::vec3 position;
	effects.objNum = 7;
	for (ObjectClass objectClass : {EXPLOSION, FIRE})
	{
		ObjectType type;
		type.objectClass = objectClass;
		objects.type = &type;
		CarnagePtr explosion = objects.createExplosion(0, nullptr, position, 10.0f, 20.0f);
		REQUIRE(explosion != nullptr);
		CHECK(explosion->exists);
		CHECK(explosion->carnageType == CARNAGE_EXPLOSION);
	}
	effects.objNum = INVALID_OBJECT;
	CHECK(objects.createExplosion(0, nullptr, position, 10.0f, 20.0f) == nullptr);
}
