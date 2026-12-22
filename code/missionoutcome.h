// code/missionoutcome.h: what a finished mission came to, as plain values
//
// Read once from the battle while its units still exist (captureMissionOutcome),
// then handed to whatever moves the player on: LogisticsData::settleMission for
// a campaign. It holds what happened, not what it is worth: pay goes through
// the campaign's rules, and the roster is the campaign's own.

#ifndef MISSIONOUTCOME_H
#define MISSIONOUTCOME_H

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace mc2 {

struct ObjectiveOutcome {
	int resourcePoints = 0;		// what the mission file pays, before the rules
	bool successful = false;
};

struct PilotSkills {
	float gunnery = 0.0f;
	float piloting = 0.0f;
};

struct PilotOutcome {
	std::string name;
	bool dead = false;
	bool wounded = false;
	PilotSkills skills;		// those it went in with
	PilotSkills skillPoints;	// earned: skillsAfterMission makes skills of them
	long rank = 0;
	long infantryKills = 0;
	long mechKills = 0;
	long vehicleKills = 0;
	long mechsDown = 0;		// of its kills, 'Mechs on the ground still in the world: what a medal counts
	std::vector<long> kills;	// watch ids, for their pictures: they mean nothing once the mission has gone
	std::vector<int> specialtySkills;
};

// One of the player's own 'Mechs, deployed or taken over during the mission.
struct UnitOutcome {
	std::string name;
	std::string variant;
	bool lost = false;		// destroyed or disabled
	uint32_t baseColor = 0;
	uint32_t highlight1 = 0;
	uint32_t highlight2 = 0;
	PilotOutcome pilot;
};

struct MissionOutcome {
	std::string mission;
	bool won = false;
	std::vector<ObjectiveOutcome> objectives;
	std::vector<UnitOutcome> units;		// in the order the roster is rebuilt in
};

// A pilot's skills after a mission, from those it began with and the points it
// earned: a point of piloting just for coming along, and none past 80.
inline PilotSkills skillsAfterMission(PilotSkills before, PilotSkills points)
{
	constexpr float kMost = 80.0f;
	PilotSkills after = before;
	after.gunnery += points.gunnery * 0.01f;
	after.piloting += 1.0f;
	after.piloting += points.piloting;
	after.gunnery = std::min(after.gunnery, kMost);
	after.piloting = std::min(after.piloting, kMost);
	return after;
}

// Reads the mission that has just ended. It changes nothing, so reading it
// twice gives the same. Before Mission::destroy.
MissionOutcome captureMissionOutcome();

} // namespace mc2

#endif
