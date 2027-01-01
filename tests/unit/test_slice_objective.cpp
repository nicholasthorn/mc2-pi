// tests/unit/test_slice_objective.cpp
//
// Mission objectives (code/objective.cpp), compiled from source slices against
// stubs. Ported from the Vulkan remaster:
//
// - ffd214382: a "destroy this unit" condition used as a failure condition
//   protects a unit of the player's own team. The unit counts as captured
//   (it is on the objective's team) from mission start, and capture is a
//   success for that condition, so the objective failed at once. As a failure
//   condition it now waits for the unit to be destroyed or disabled.
// - Not in the remaster: "capture or destroy this unit" and "capture or destroy
//   this structure" had the same flaw as failure conditions ("defend the base":
//   fail if it is captured or destroyed). Something the objective's own team
//   held from mission start counted as captured at once. As failure conditions
//   captured now means taken from whoever held it at mission start.
// - 3652dd0c8: StatusChangedSuccess and StatusChangedFailed each cleared the
//   "status changed" flag whatever the outcome, so a script that asked about
//   success first never heard about a failure (and the other way round).
// - 999073b851: "destroy a number of enemies" lost a beaten enemy from its count
//   when the player salvaged it, as it is on the player's team from then on.

#include "doctest.h"

#include <cassert>
#include <map>
#include <vector>

namespace
{

enum objective_status_type { OS_UNDETERMINED, OS_SUCCESSFUL, OS_FAILED };
enum condition_species_type
{
	DESTROY_ALL_ENEMY_UNITS,
	DESTROY_SPECIFIC_ENEMY_UNIT,
	CAPTURE_OR_DESTROY_SPECIFIC_ENEMY_UNIT,
	CAPTURE_OR_DESTROY_SPECIFIC_STRUCTURE
};
enum { BETTY_CANNOT_COMP_OBJ = 1, BETTY_OBJECTIVE_COMPLETE = 2 };

// EList's iteration, enough for the sliced code
template <class T>
struct List
{
	std::vector<T> items;
	struct EIterator
	{
		const std::vector<T>* v;
		size_t i;
		bool IsDone() const { return i >= v->size(); }
		EIterator operator++(int)
		{
			EIterator old = *this;
			i++;
			return old;
		}
		T operator*() const { return (*v)[i]; }
	};
	EIterator Begin() const { return EIterator{&items, 0}; }
	long Count() const { return static_cast<long>(items.size()); }
};

// Units by watch ID: the team each is on, and whether it is destroyed or
// disabled (or its pilot dead or ejected).
struct Unit
{
	long team = 0;
	bool dead = false;
};
std::map<long, Unit> units;

// as in objective.cpp: no unit behind the watch ID counts as destroyed
bool MoverIsDeadOrDisabled(const long wid)
{
	auto it = units.find(wid);
	return (it == units.end()) || it->second.dead;
}
bool MoverIsCaptured(const long wid, const long teamID)
{
	auto it = units.find(wid);
	return (it != units.end()) && !it->second.dead && (it->second.team == teamID);
}

// Objects by watch ID for the capture-or-destroy conditions
struct GameObject
{
	long team = 0;
	bool destroyed = false;
	long getTeamId() { return team; }
	bool isDestroyed() { return destroyed; }
};
enum { OBJECT_FLAG_SALVAGED = 1 };
struct Mover : GameObject
{
	bool salvaged = false;
	bool getFlag(long flag) { return flag == OBJECT_FLAG_SALVAGED && salvaged; }
};
using MoverPtr = Mover*;
struct Building : GameObject
{
};
std::map<long, GameObject*> objects;
std::vector<MoverPtr> movers;
struct ObjectManagerStub
{
	long getNumMovers() { return static_cast<long>(movers.size()); }
	MoverPtr getMover(long index) { return movers[static_cast<size_t>(index)]; }
	GameObject* getByWatchID(long wid)
	{
		auto it = objects.find(wid);
		return (it == objects.end()) ? nullptr : it->second;
	}
};
ObjectManagerStub objectManager;
ObjectManagerStub* ObjectManager = &objectManager;
bool MoverIsDeadOrDisabled(const MoverPtr mover)
{
	return mover->destroyed;
}
bool MoverIsDeadOrDisabledOrFled(const MoverPtr mover)
{
	return mover->destroyed;
}
bool MoverIsCaptured(const MoverPtr mover, const long teamID)
{
	return !mover->destroyed && mover->team == teamID;
}

struct CObjectiveCondition
{
	long alignment = 0;
	virtual ~CObjectiveCondition() = default;
	virtual condition_species_type Species() = 0;
	virtual objective_status_type Status() = 0;
	virtual objective_status_type FailureStatus() { return Status(); }
	long Alignment() const { return alignment; }
};

struct CDestroySpecificEnemyUnit : CObjectiveCondition
{
	long m_pUnitWID = 0;
	condition_species_type Species() override { return DESTROY_SPECIFIC_ENEMY_UNIT; }
	objective_status_type Status() override;
	objective_status_type FailureStatus() override;
};

struct CCaptureOrDestroySpecificEnemyUnit : CObjectiveCondition
{
	long m_pUnitWID = 0;
	long m_startTeam = -1;
	condition_species_type Species() override { return CAPTURE_OR_DESTROY_SPECIFIC_ENEMY_UNIT; }
	objective_status_type Status() override;
	objective_status_type FailureStatus() override;
};

struct CDeadOrFledSpecificEnemyUnit
{
	long m_pUnitWID = 0;
	objective_status_type Status();
};

struct CDestroyNumberOfEnemyUnits
{
	int m_num = 0;
	long Alignment() const { return 0; }
	objective_status_type Status();
};

struct CGuardSpecificUnit
{
	long m_pUnitWID = 0;
	long Alignment() const { return 0; }
	objective_status_type Status();
};

struct CCaptureOrDestroySpecificStructure : CObjectiveCondition
{
	long m_pBuildingWID = 0;
	long m_startTeam = -1;
	condition_species_type Species() override { return CAPTURE_OR_DESTROY_SPECIFIC_STRUCTURE; }
	objective_status_type Status() override { return OS_UNDETERMINED; }
	objective_status_type FailureStatus() override;
};

struct Pending : CObjectiveCondition
{
	condition_species_type Species() override { return DESTROY_ALL_ENEMY_UNITS; }
	objective_status_type Status() override { return OS_UNDETERMINED; }
};

struct CObjectiveAction
{
	void Execute() {}
};
using action_list_type = List<CObjectiveAction*>;

struct Title
{
	const char* Data() const { return "objective"; }
};

void logObjective(const char*, const char*) {}

struct SoundSystem
{
	int betty = 0;
	void playBettySample(int sample) { betty = sample; }
};
SoundSystem sounds;
SoundSystem* soundSystem = &sounds;

struct CObjective : List<CObjectiveCondition*>
{
	bool active = true;
	bool m_resolved = false;
	bool m_changedStatus = false;
	objective_status_type m_resolvedStatus = OS_UNDETERMINED;
	List<CObjectiveCondition*> m_failureConditionList;
	action_list_type m_actionList;
	action_list_type m_failureActionList;

	bool IsActive() const { return active; }
	bool IsHiddenTrigger() const { return true; }
	Title LocalizedTitle() const { return Title(); }

	objective_status_type Status();
	bool StatusChangedSuccess(void);
	bool StatusChangedFailed(void);
};

#include "objective_destroy_number.inc"
#include "objective_destroy_unit.inc"
#include "objective_status.inc"
#include "objective_changed.inc"
#include "objective_capture_failure.inc"
#include "objective_capture_status.inc"
#include "objective_fled_status.inc"
#include "objective_guard_status.inc"

// A protected unit of team 0 (watch ID 1), as the failure condition of a
// team 0 objective whose own condition is still open.
struct ProtectObjective
{
	Pending pending;
	CDestroySpecificEnemyUnit protectedUnit;
	CObjective objective;
	ProtectObjective()
	{
		units = {{1, Unit{0, false}}};
		protectedUnit.m_pUnitWID = 1;
		objective.items.push_back(&pending);
		objective.m_failureConditionList.items.push_back(&protectedUnit);
	}
};

} // namespace

TEST_CASE("objective: a protected unit of the player's team fails it only once destroyed")
{
	ProtectObjective p;
	CHECK(p.protectedUnit.Status() == OS_SUCCESSFUL);	// as a success condition: captured
	CHECK(p.objective.Status() == OS_UNDETERMINED);
	CHECK(p.objective.Status() == OS_UNDETERMINED);	// and on the next frame
	units[1].dead = true;
	CHECK(p.objective.Status() == OS_FAILED);
	CHECK(p.objective.m_changedStatus);
}

TEST_CASE("objective: destroying or capturing an enemy unit still succeeds")
{
	for (bool captured : {false, true})
	{
		CAPTURE(captured);
		units = {{7, Unit{captured ? 0 : 1, !captured}}};
		CDestroySpecificEnemyUnit target;
		target.m_pUnitWID = 7;
		CObjective objective;
		objective.items.push_back(&target);
		CHECK(objective.Status() == OS_SUCCESSFUL);
	}
	units.clear();
}

TEST_CASE("objective: a failure reaches StatusChangedFailed after StatusChangedSuccess was asked")
{
	CObjective objective;
	objective.m_resolvedStatus = OS_FAILED;
	objective.m_changedStatus = true;
	CHECK_FALSE(objective.StatusChangedSuccess());
	CHECK(objective.StatusChangedFailed());
	CHECK_FALSE(objective.StatusChangedFailed());	// reported once
}

TEST_CASE("objective: a success reaches StatusChangedSuccess after StatusChangedFailed was asked")
{
	CObjective objective;
	objective.m_resolvedStatus = OS_SUCCESSFUL;
	objective.m_changedStatus = true;
	CHECK_FALSE(objective.StatusChangedFailed());
	CHECK(objective.StatusChangedSuccess());
	CHECK_FALSE(objective.StatusChangedSuccess());
}

TEST_CASE("objective: an inactive objective reports no change")
{
	CObjective objective;
	objective.active = false;
	objective.m_resolvedStatus = OS_SUCCESSFUL;
	objective.m_changedStatus = true;
	CHECK_FALSE(objective.StatusChangedSuccess());
	objective.active = true;
	CHECK(objective.StatusChangedSuccess());
}

TEST_CASE("objective: a structure held from mission start fails it once taken or destroyed")
{
	Building base;
	base.team = 0;
	objects = {{5, &base}};
	CCaptureOrDestroySpecificStructure defend;
	defend.m_pBuildingWID = 5;
	defend.m_startTeam = 0;
	Pending pending;
	CObjective objective;
	objective.items.push_back(&pending);
	objective.m_failureConditionList.items.push_back(&defend);
	CHECK(objective.Status() == OS_UNDETERMINED);	// the team's own base: not yet lost
	base.team = 2;	// taken by the enemy
	CHECK(objective.Status() == OS_FAILED);

	CObjective again;
	again.items.push_back(&pending);
	again.m_failureConditionList.items.push_back(&defend);
	base.team = 0;
	base.destroyed = true;
	CHECK(again.Status() == OS_FAILED);
	objects.clear();
}

TEST_CASE("objective: an enemy structure as a failure condition still fails once captured or destroyed")
{
	Building sensor;
	sensor.team = 1;
	objects = {{6, &sensor}};
	CCaptureOrDestroySpecificStructure dontTake;
	dontTake.m_pBuildingWID = 6;
	dontTake.m_startTeam = 1;
	CHECK(dontTake.FailureStatus() == OS_UNDETERMINED);
	sensor.team = 2;	// changes hands, but not to the objective's team
	CHECK(dontTake.FailureStatus() == OS_UNDETERMINED);
	sensor.team = 0;	// captured by the objective's team
	CHECK(dontTake.FailureStatus() == OS_SUCCESSFUL);
	sensor.team = 1;
	sensor.destroyed = true;
	CHECK(dontTake.FailureStatus() == OS_SUCCESSFUL);
	objects.clear();
}

TEST_CASE("objective: a unit held from mission start fails it once taken or destroyed")
{
	Mover escort;
	escort.team = 0;
	objects = {{8, &escort}};
	CCaptureOrDestroySpecificEnemyUnit protect;
	protect.m_pUnitWID = 8;
	protect.m_startTeam = 0;
	CHECK(protect.FailureStatus() == OS_UNDETERMINED);
	escort.team = 3;
	CHECK(protect.FailureStatus() == OS_SUCCESSFUL);
	escort.team = 0;
	escort.destroyed = true;
	CHECK(protect.FailureStatus() == OS_SUCCESSFUL);

	Mover enemy;
	enemy.team = 1;
	objects = {{9, &enemy}};
	CCaptureOrDestroySpecificEnemyUnit target;
	target.m_pUnitWID = 9;
	target.m_startTeam = 1;
	CHECK(target.FailureStatus() == OS_UNDETERMINED);
	enemy.team = 0;
	CHECK(target.FailureStatus() == OS_SUCCESSFUL);
	objects.clear();
}

TEST_CASE("objective: a capture-or-destroy failure condition with no object behind it waits")
{
	objects.clear();
	CCaptureOrDestroySpecificStructure structure;
	structure.m_pBuildingWID = 40;
	CHECK(structure.FailureStatus() == OS_UNDETERMINED);
	CCaptureOrDestroySpecificEnemyUnit unit;
	unit.m_pUnitWID = 41;
	CHECK(unit.FailureStatus() == OS_UNDETERMINED);
}

TEST_CASE("objective: a unit a script has removed leaves its conditions open")
{
	objects.clear();
	CCaptureOrDestroySpecificEnemyUnit take;
	CDeadOrFledSpecificEnemyUnit chase;
	CGuardSpecificUnit guard;
	take.m_pUnitWID = chase.m_pUnitWID = guard.m_pUnitWID = 9;
	CHECK(take.Status() == OS_UNDETERMINED);
	CHECK(chase.Status() == OS_UNDETERMINED);
	CHECK(guard.Status() == OS_UNDETERMINED);

	Mover unit;
	unit.team = 1;
	unit.destroyed = true;
	objects = {{9, &unit}};
	CHECK(take.Status() == OS_SUCCESSFUL);
	CHECK(chase.Status() == OS_SUCCESSFUL);
	CHECK(guard.Status() == OS_FAILED);
	objects.clear();
}

TEST_CASE("objective: a salvaged enemy still counts as one of a number destroyed")
{
	Mover own, ownLost, enemy, beaten;
	ownLost.destroyed = true;
	enemy.team = beaten.team = 1;
	beaten.destroyed = true;
	movers = {&own, &ownLost, &enemy, &beaten};
	CDestroyNumberOfEnemyUnits one{1}, two{2};
	CHECK(one.Status() == OS_SUCCESSFUL);
	CHECK(two.Status() == OS_UNDETERMINED);	// not the player's own loss
	beaten.team = 0;	// salvaged and repaired
	beaten.destroyed = false;
	beaten.salvaged = true;
	CHECK(one.Status() == OS_SUCCESSFUL);
	beaten.destroyed = true;	// and lost again
	CHECK(one.Status() == OS_SUCCESSFUL);
	movers.clear();
}
