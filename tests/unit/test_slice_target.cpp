// tests/unit/test_slice_target.cpp
//
// calcBestTarget (code/ablmc2_camera.cpp, behind the ABL command that picks a unit's
// target from the enemies near its group), compiled from a source slice
// against stub movers. Each enemy is ranked by how much of the group already
// attacks it for its threat rating, lowest first. An enemy with a threat
// rating of 0 (no weapons left) was an integer divide by zero in the shipped
// game; the guard that stopped the crash gave it the ratio 0, which made it
// the first pick. As in the Vulkan remaster (7a3db8566), it is ranked last.

#include "doctest.h"

#include <cfloat>
#include <cstddef>

namespace
{

constexpr int MAX_MOVERS = 8;

struct GameObject
{
};
using GameObjectPtr = GameObject*;

struct Pilot
{
	GameObjectPtr target = nullptr;
	GameObjectPtr getCurrentTarget() { return target; }
};

struct Mover : GameObject
{
	long threat = 0;
	Pilot pilot;
	Pilot* getPilot() { return &pilot; }
	long getThreatRating() { return threat; }
};
using MoverPtr = Mover*;

// the 2001 code keeps a target[] array it never reads
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif
#include "best_target.inc"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

Mover moverWithThreat(long threat)
{
	Mover m;
	m.threat = threat;
	return m;
}

} // namespace

TEST_CASE("calcBestTarget: an enemy with no threat is picked last, wherever it is in the list")
{
	Mover attacker = moverWithThreat(10);
	Mover armed = moverWithThreat(10);
	Mover harmless = moverWithThreat(0);
	// two of the group already fire at the armed enemy: its ratio is 2
	Mover friends[2] = {moverWithThreat(10), moverWithThreat(10)};
	friends[0].pilot.target = &armed;
	friends[1].pilot.target = &armed;
	MoverPtr group[2] = {&friends[0], &friends[1]};

	MoverPtr harmlessLast[2] = {&armed, &harmless};
	CHECK(calcBestTarget(&attacker, 2, group, 2, harmlessLast) == &armed);
	MoverPtr harmlessFirst[2] = {&harmless, &armed};
	CHECK(calcBestTarget(&attacker, 2, group, 2, harmlessFirst) == &armed);
}

TEST_CASE("calcBestTarget: the least attacked enemy for its threat is picked")
{
	Mover attacker = moverWithThreat(10);
	Mover busy = moverWithThreat(5);
	Mover idle = moverWithThreat(5);
	Mover ally = moverWithThreat(10);
	ally.pilot.target = &busy;
	MoverPtr group[1] = {&ally};
	MoverPtr enemies[2] = {&busy, &idle};
	CHECK(calcBestTarget(&attacker, 1, group, 2, enemies) == &idle);
}

TEST_CASE("calcBestTarget: harmless enemies are still a target when there is nothing else")
{
	Mover attacker = moverWithThreat(10);
	Mover a = moverWithThreat(0);
	Mover b = moverWithThreat(0);
	MoverPtr enemies[2] = {&a, &b};
	GameObjectPtr pick = calcBestTarget(&attacker, 0, nullptr, 2, enemies);
	CHECK(((pick == &a) || (pick == &b)));
	CHECK(calcBestTarget(&attacker, 0, nullptr, 0, enemies) == nullptr);
}
