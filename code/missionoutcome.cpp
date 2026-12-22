// code/missionoutcome.cpp: see missionoutcome.h

#include "missionoutcome.h"

// the 2001 headers in angle brackets: the strict warnings then skip them
#include <mclib.h>
#include <comndr.h>
#include <logisticsdata.h>
#include <mech.h>
#include <mech3d.h>
#include <mission.h>
#include <mover.h>
#include <objective.h>
#include <objmgr.h>
#include <team.h>
#include <warrior.h>

namespace mc2 {

static PilotOutcome pilotOutcome(MechWarrior& warrior)
{
	PilotOutcome pilot;
	pilot.name = warrior.getName();
	pilot.dead = warrior.getStatus() == WARRIOR_STATUS_DEAD;
	pilot.wounded = warrior.getWounds() != 0.0f;

	const PilotSkills skills = skillsAfterMission({ warrior.skillRank[MWS_GUNNERY], warrior.skillRank[MWS_PILOTING] },
	                                              { warrior.skillPoints[MWS_GUNNERY], warrior.skillPoints[MWS_PILOTING] });
	pilot.gunnery = skills.gunnery;
	pilot.piloting = skills.piloting;
	pilot.rank = warrior.getRank();
	for (int i = 0; i < NUM_SPECIALTY_SKILLS; i++)
		if (warrior.specialtySkills[i])
			pilot.specialtySkills.push_back(i);

	pilot.infantryKills = warrior.numMechKills[VEHICLE_CLASS_ELEMENTAL][COMBAT_STAT_MISSION];
	pilot.vehicleKills = warrior.numMechKills[VEHICLE_CLASS_GROUND][COMBAT_STAT_MISSION];
	for (const int weight : { VEHICLE_CLASS_LIGHTMECH, VEHICLE_CLASS_MEDIUMMECH, VEHICLE_CLASS_HEAVYMECH, VEHICLE_CLASS_ASSAULTMECH })
		pilot.mechKills += warrior.numMechKills[weight][COMBAT_STAT_MISSION];

	for (int i = 0; i < warrior.numKilled; i++) {
		GameObject* dead = ObjectManager->getByWatchID(warrior.killed[i]);
		if (!dead)	// the kill has since been removed from the world
			continue;
		pilot.kills.push_back(warrior.killed[i]);
		if ((dead->getObjectClass() == BATTLEMECH) && (static_cast<Mover*>(dead)->getMoveType() != MOVETYPE_AIR))
			pilot.mechsDown++;
	}
	return pilot;
}

MissionOutcome captureMissionOutcome()
{
	MissionOutcome outcome;
	outcome.mission = static_cast<const char*>(LogisticsData::instance->getCurrentMission());
	outcome.won = scenarioResult == mis_PLAYER_WIN_BIG;

	Team* team = Team::home;
	if (!team)
		return outcome;

	for (CObjectives::EIterator it = team->objectives.Begin(); !it.IsDone(); it++) {
		ObjectiveOutcome objective;
		objective.resourcePoints = (*it)->ResourcePoints();
		objective.successful = (*it)->Status(team->objectives) == OS_SUCCESSFUL;
		outcome.objectives.push_back(objective);
	}

	for (long i = team->getRosterSize() - 1; i > -1; i--) {
		Mover* mover = team->getMover(i);
		// on the GUI: it linked up with the player at some point
		if (!mover->isOnGUI() || (mover->getObjectType()->getObjectTypeClass() != BATTLEMECH_TYPE)
			|| (mover->getCommanderId() != Commander::home->getId()) || (mover->getMoveType() == MOVETYPE_AIR))
			continue;
		UnitOutcome unit;
		unit.name = mover->getName();
		unit.variant = static_cast<BattleMech*>(mover)->variantName;
		unit.lost = mover->isDestroyed() || mover->isDisabled();
		DWORD base = 0, highlight1 = 0, highlight2 = 0;
		static_cast<Mech3DAppearance*>(mover->getAppearance())->getPaintScheme(base, highlight1, highlight2);
		unit.baseColor = base;
		unit.highlight1 = highlight1;
		unit.highlight2 = highlight2;
		unit.pilot = pilotOutcome(*mover->getPilot());
		outcome.units.push_back(unit);
	}
	return outcome;
}

} // namespace mc2
