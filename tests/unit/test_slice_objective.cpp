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
// - 3652dd0c8: StatusChangedSuccess and StatusChangedFailed each cleared the
//   "status changed" flag whatever the outcome, so a script that asked about
//   success first never heard about a failure (and the other way round).

#include "doctest.h"

#include <cassert>
#include <map>
#include <vector>

namespace
{

enum objective_status_type { OS_UNDETERMINED, OS_SUCCESSFUL, OS_FAILED };
enum condition_species_type { DESTROY_ALL_ENEMY_UNITS, DESTROY_SPECIFIC_ENEMY_UNIT };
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

#include "objective_destroy_unit.inc"
#include "objective_status.inc"
#include "objective_changed.inc"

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
