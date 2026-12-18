#include "doctest.h"
#include "weapon_supply.h"

using namespace mc2::rules;

TEST_SUITE("WeaponSupply") {

TEST_CASE("the difference between two loadouts, per weapon") {
    CHECK(weaponDelta({}, {}).empty());
    CHECK(weaponDelta({7, 7, 8}, {7, 8}) == std::map<long, long>{{7, 1}});
    CHECK(weaponDelta({8}, {7, 7, 8}) == std::map<long, long>{{7, -2}});
    CHECK(weaponDelta({9, 9}, {7}) == std::map<long, long>{{7, -1}, {9, 2}});
    CHECK(weaponDelta({7, 8}, {8, 7}).empty());     // moved, not changed
}

TEST_CASE("unlimited supply allows anything") {
    const WeaponSupply supply;
    CHECK(supplyCovers(supply, 0, {{7, 50}}, [](long) { return false; }));
}

TEST_CASE("a weapon on sale counts against the mission's limit and the spares") {
    WeaponSupply supply;
    const auto sold = [](long) { return true; };
    CHECK(supplyCovers(supply, 1, {{7, 1}}, sold));
    CHECK_FALSE(supplyCovers(supply, 1, {{7, 2}}, sold));
    supply.spare[7] = 1;
    CHECK(supplyCovers(supply, 1, {{7, 2}}, sold));
    supply.bought[7] = 1;
    CHECK(supplyCovers(supply, 1, {{7, 1}}, sold));
    CHECK_FALSE(supplyCovers(supply, 1, {{7, 2}}, sold));
}

TEST_CASE("a weapon not on sale comes from spares alone") {
    WeaponSupply supply;
    const auto notSold = [](long id) { return id != 9; };
    CHECK_FALSE(supplyCovers(supply, 2, {{9, 1}}, notSold));
    supply.spare[9] = 1;
    CHECK(supplyCovers(supply, 2, {{9, 1}}, notSold));
    CHECK_FALSE(supplyCovers(supply, 2, {{9, 2}}, notSold));
    CHECK(supplyCovers(supply, 2, {{9, -1}}, notSold));    // taking one off is always allowed
}

TEST_CASE("stripping a weapon and saving keeps it as a spare for the next design") {
    WeaponSupply supply;
    const auto sold = [](long) { return true; };
    const auto strip = weaponDelta({8}, {7, 8});
    CHECK(supplyCovers(supply, 1, strip, sold));
    supply.settle(strip);
    CHECK(supply.spare[7] == 1);
    const auto refit = weaponDelta({7, 7}, {});
    CHECK(supplyCovers(supply, 1, refit, sold));     // one spare, one bought
    supply.settle(refit);
    CHECK(supply.spare[7] == 0);
    CHECK(supply.bought[7] == 1);
}

}
