// tests/unit/test_slice_ordermove.cpp
//
// ABL's ordermovetoobject (code/ablmc2_orders.cpp), compiled from a source
// slice: an order that nobody can carry out is no success.
#include "doctest.h"

#include <cstddef>

namespace
{

constexpr long TACORDER_FAILURE = 0;
constexpr unsigned long MIN_UNIT_PART_ID = 1;
constexpr unsigned long MAX_UNIT_PART_ID = 100;
enum { ORDER_ORIGIN_COMMANDER };

struct GameObject {};
using GameObjectPtr = GameObject*;

struct MechWarrior
{
	long orderMoveToObject(bool, bool, long, GameObjectPtr, long, long, unsigned long) { return 7; }
};

MechWarrior pilot;
MechWarrior* CurWarrior = nullptr;
GameObject building;
long objectAsked = 0;
long answer = -1;

GameObjectPtr getObject(unsigned long id) { return id == 1000 ? &building : nullptr; }
long ABLi_popInteger() { return objectAsked; }
bool ABLi_popBoolean() { return true; }
bool ABLi_getSkipOrder() { return false; }
void ABLi_pushInteger(long value) { answer = value; }

#include "order_move_to_object.inc"

long order(MechWarrior* warrior, long object)
{
	CurWarrior = warrior;
	objectAsked = object;
	execOrderMoveToObject();
	return answer;
}

} // namespace

TEST_CASE("a move order to an object fails without a pilot or the object")
{
	CHECK(order(&pilot, 1000) == 7);		// the pilot's own answer
	CHECK(order(nullptr, 1000) == TACORDER_FAILURE);
	CHECK(order(&pilot, 1001) == TACORDER_FAILURE);
	CHECK(order(&pilot, 5) == 1);			// a group, as shipped
}
