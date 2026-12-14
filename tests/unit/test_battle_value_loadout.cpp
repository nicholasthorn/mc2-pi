// tests/unit/test_battle_value_loadout.cpp
//
// code/battle_value_loadout.h: a logistics variant's Battle Value from its
// loadout, the pure half of the remaster's code/logistics_battle_value.cpp
// (c5bc87466); and code/missile_volley.h, the missile volley it rates (their
// rackSize, from code/component_rules.h, with its cases).
#include "doctest.h"

#include "battle_value_loadout.h"
#include "missile_volley.h"
#include "test_repo_root.h"

#include <fstream>

using namespace mc2bv;

namespace {
Profile profile() {
    std::ifstream file(MC2_REPO_ROOT + "/data/defs/rules/battle_value.fit");
    const auto p = readProfile(file);
    REQUIRE(p.has_value());
    return *p;
}

Part weapon(double damage, double missiles, double recycle, int band, double heat) {
    return {PartKind::Weapon, 0, band, damage, missiles, recycle, heat};
}

// a jump jet, ECM or sensor: its strength (the damage column) and heat
Part equipment(PartKind kind, double value, double heat = 0) {
    Part p;
    p.kind = kind;
    p.value = value;
    p.heat = heat;
    return p;
}

// The stock Mad Cat Prime (madcat.csv and its components), the remaster's
// golden 3500 in test_battle_value.cpp's "v2 pins Atlas, Mad Cat and Urbanmech".
Loadout madCat() {
    Loadout l;
    l.armor = 226;
    l.structure = 114;
    l.speed = 23;
    l.maxHeat = 61;
    for (int i = 0; i < 2; ++i) l.parts.push_back(weapon(7, 1, 4.55, kLong, 15));
    for (int i = 0; i < 3; ++i) l.parts.push_back(weapon(2.5, 1, 3.3, kMedium, 5));
    for (int i = 0; i < 4; ++i) l.parts.push_back(weapon(3, 3, 4.75, kLong, 4));
    for (int i = 0; i < 4; ++i) l.parts.push_back(weapon(1, 1, 2.5, kShort, 0));
    l.parts.push_back(equipment(PartKind::Sensor, 1));
    return l;
}
}  // namespace

TEST_CASE("battle value loadout: the stock Mad Cat rates the remaster's 3500") {
    CHECK(loadoutValue(madCat(), profile(), mc2::rules::GameRules{}) == 3500);
}

TEST_CASE("battle value loadout: jump jets draw on the sink budget first and add the jump term") {
    const Profile p = profile();
    Loadout jumper = madCat();
    jumper.parts.push_back(equipment(PartKind::JumpJet, 0, 6));
    Loadout manual = madCat();
    manual.maxHeat -= 6;
    // the same as a mech with 6 less sink capacity, plus the value of jumping
    CHECK(loadoutValue(jumper, p, {}) > loadoutValue(manual, p, {}));
}

TEST_CASE("battle value loadout: a weapon with no recycle time is not rated") {
    const Profile p = profile();
    Loadout l = madCat();
    const int before = loadoutValue(l, p, {});
    l.parts.push_back(weapon(50, 1, 0, kShort, 0));
    CHECK(loadoutValue(l, p, {}) == before);
}

TEST_CASE("battle value loadout: ECM and sensors keep the strongest") {
    const Profile p = profile();
    Loadout one = madCat();
    one.parts.push_back(equipment(PartKind::Ecm, 2));
    Loadout two = one;
    two.parts.push_back(equipment(PartKind::Ecm, 1));
    CHECK(loadoutValue(one, p, {}) == loadoutValue(two, p, {}));
    CHECK(loadoutValue(one, p, {}) > loadoutValue(madCat(), p, {}));
}

TEST_CASE("battle value loadout: the Advanced rules' weights tune the profile, stock rules leave it") {
    const Profile p = profile();
    mc2::rules::GameRules rules;
    CHECK(tunedProfile(p, rules).weaponScale == p.weaponScale);
    rules.bvWeapon = 200;
    CHECK(tunedProfile(p, rules).weaponScale == doctest::Approx(p.weaponScale * 2));
    CHECK(loadoutValue(madCat(), p, rules) > loadoutValue(madCat(), p, {}));
    rules = {};
    rules.bvArmor = 50;
    CHECK(loadoutValue(madCat(), p, rules) < loadoutValue(madCat(), p, {}));
}
// Their test_component_rules.cpp "components/rack sizes and single-missile weapons".
TEST_CASE("battle value loadout: rack sizes and single-missile weapons") {
    CHECK(rackSize("LRM5 Rack") == 5);
    CHECK(rackSize("LR Missile/10") == 10);
    CHECK(rackSize("LR Missile/15") == 15);
    CHECK(rackSize("C LR Missile/20") == 20);
    CHECK(rackSize("Streak SRM2 Pack") == 2);
    CHECK(rackSize("SRM2 Pack") == 2);
    CHECK(rackSize("SRM4 Pack") == 4);
    CHECK(rackSize("SRM6 Pack") == 6);
    CHECK(rackSize("Swarm LRM5 Rack") == 5);
    CHECK(rackSize("C SR Missile Pack") == 2);
    CHECK(rackSize("C ST-SR Missile/6") == 6);
    CHECK(rackSize("Thunderbolt Missile") == 1);
    CHECK(rackSize("Anti-Missile System") == 1);
    CHECK(rackSize("LRM99999999") == 1);
}

TEST_CASE("battle value loadout: missiles that land per volley") {
    CHECK(missilesOnHit(5, false) == 3);    // half the rack, rounded
    CHECK(missilesOnHit(20, false) == 10);
    CHECK(missilesOnHit(2, true) == 2);     // a streak rack lands whole
    CHECK(missilesOnHit(1, false) == 1);
}
