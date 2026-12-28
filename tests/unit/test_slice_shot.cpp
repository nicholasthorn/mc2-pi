// tests/unit/test_slice_shot.cpp
//
// WeaponShotInfo (code/gameobj.h): init() scales the damage by the difficulty
// setting, and so does an assignment. A shot in a save has been scaled already,
// and is copied as it is (remaster ed1f849e6).
#include "doctest.h"

namespace
{

using GameObjectWatchID = unsigned long;

#include "shot_info.inc"

// as the difficulty setting does
void _WeaponShotInfo::init(GameObjectWatchID _attackerWID, long _masterId, float _damage, long _hitLocation, float _entryAngle)
{
	attackerWID = _attackerWID;
	masterId = _masterId;
	damage = _damage * 0.5f;
	hitLocation = _hitLocation;
	entryAngle = _entryAngle;
}

} // namespace

TEST_CASE("weapon shot: saving and loading one leaves its damage alone")
{
	WeaponShotInfo fired;
	fired.init(12, 34, 10.0f, 5, 90.0f);
	REQUIRE(fired.damage == 5.0f);
	WeaponShotInfo saved, loaded;
	saved.copyExact(fired);
	loaded.copyExact(saved);
	CHECK(loaded.damage == 5.0f);
	CHECK(loaded.attackerWID == 12);
	CHECK(loaded.masterId == 34);
	CHECK(loaded.hitLocation == 5);
	CHECK(loaded.entryAngle == 90.0f);
}
