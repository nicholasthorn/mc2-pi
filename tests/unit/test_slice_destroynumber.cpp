// tests/unit/test_slice_destroynumber.cpp
//
// CDestroyNumberOfEnemyUnits::Status (code/objective.cpp), compiled from a
// source slice: an enemy that was beaten still counts once it is salvaged.
#include "doctest.h"

#include <cassert>
#include <utility>
#include <vector>

namespace
{

enum objective_status_type { OS_UNDETERMINED, OS_SUCCESSFUL };

struct Mover
{
	long team;
	bool dead;
	bool salvaged;
	long getTeamId() const { return team; }
};
using MoverPtr = Mover*;

bool MoverIsDeadOrDisabled(const Mover* mover) { return mover->dead; }
bool MoverIsCaptured(const Mover* mover, long team) { return !mover->dead && mover->team == team; }

struct Movers
{
	std::vector<Mover> list;
	long getNumMovers() const { return static_cast<long>(list.size()); }
	MoverPtr getMover(long index) { return &list[static_cast<size_t>(index)]; }
};
Movers movers;
Movers* ObjectManager = &movers;

struct CDestroyNumberOfEnemyUnits
{
	int m_num;
	long Alignment() const { return 0; }
	objective_status_type Status();
};

#include "objective_destroy_number.inc"

bool reached(int number, std::vector<Mover> list)
{
	movers.list = std::move(list);
	return CDestroyNumberOfEnemyUnits{number}.Status() == OS_SUCCESSFUL;
}

} // namespace

TEST_CASE("a number of enemies destroyed: a salvaged one still counts")
{
	const Mover own{0, false, false}, ownLost{0, true, false};
	const Mover enemy{1, false, false}, beaten{1, true, false};
	const Mover salvaged{0, false, true}, salvagedLost{0, true, true};
	CHECK(reached(1, {own, beaten, enemy}));
	CHECK(reached(2, {own, beaten, salvaged}));
	CHECK(reached(1, {own, salvagedLost}));		// it was beaten before it was ours
	CHECK_FALSE(reached(1, {own, ownLost, enemy}));
	CHECK_FALSE(reached(3, {own, beaten, salvaged, enemy}));
}
