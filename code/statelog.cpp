// code/statelog.cpp: see statelog.h

#include "statelog.h"

#include <mclib.h>
#include <mission.h>
#include <objmgr.h>
#include <mech.h>
#include <multplyr.h>
#include <gvehicl.h>
#include <bldng.h>
#include <turret.h>
#include <gate.h>
#include <warrior.h>
#include <team.h>
#include <comndr.h>
#include <contact.h>
#include <objective.h>
#include <logisticsdata.h>
#include <game_rules.h>
#include <timing.h>
#include <trigger.h>
#include <mc2format.h>
#include "Gates/gate_cold.h"
#include "sim_tick_clock.h"

#include <cmath>
#include <concepts>
#include <cstdio>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>

extern bool neverEndingStory;
extern bool invulnerableON;
extern bool GeneralAlarm;
extern float scenarioTime;

namespace mc2::statelog {

namespace {

FILE* logFile()
{
	static FILE* file = [] {
		const std::string path(mc2::gate::str<"MC2_STATE_LOG">());
		return path.empty() ? nullptr : fopen(path.c_str(), "w");
	}();
	return file;
}

long tickNow()
{
	return std::lround(scenarioTime / mc2::sim::kTickSeconds);
}

// One line: when, what, then its fields. Numbers are written so that two
// different ones never look the same.
class Line
{
public:
	Line(std::string_view point, std::string_view what)
	{
		mc2::fmt::format_to(text, "{} {} {}", point, tickNow(), what);
	}
	~Line() { fprintf(logFile(), "%s\n", text.c_str()); }
	Line(const Line&) = delete;
	Line& operator=(const Line&) = delete;

	template <class T>
	Line& operator()(std::string_view name, T value)
	{
		if constexpr (std::floating_point<T>)
			mc2::fmt::format_to(text, " {}={:.17g}", name, static_cast<double>(value));
		else
			mc2::fmt::format_to(text, " {}={}", name, static_cast<long long>(value));
		return *this;
	}
	Line& operator()(std::string_view name, const glm::vec3& at)
	{
		const std::string base(name);
		return (*this)(base + ".x", at.x)(base + ".y", at.y)(base + ".z", at.z);
	}
	Line& words(std::string_view name, std::string_view value)
	{
		mc2::fmt::format_to(text, " {}={}", name, value.empty() ? "-" : value);
		return *this;
	}
	// a list, as name=a,b,c: the first `count` of what `next` gives
	template <class Next>
	Line& list(std::string_view name, long count, Next next)
	{
		std::string all;
		for (long i = 0; i < count; ++i)
			all += (i ? "," : "") + std::to_string(next(i));
		return words(name, all);
	}

private:
	std::string text;
};

// An object's flags but for the mark of what is under the cursor, and `apart`.
uint32_t ownFlags(uint32_t flags, uint32_t apart = 0)
{
	return flags & ~(static_cast<uint32_t>(OBJECT_FLAG_TARGETED) | apart);
}

// `chance`: where the tick left the random numbers. Once two runs have drawn
// different ones (smoke and explosions draw too, and a save has none of those),
// what is up to chance goes its own way.
void missionState(std::string_view point, int chance)
{
	Line line(point, "mission");
	line("scenarioTime", scenarioTime)("actualTime", mission->actualTime)
		("runningTime", mission->runningTime)("heldTime", mission->heldTime)
		("timeLimit", mission->m_timeLimit)("active", mission->isActive())
		("terminationResult", Mission::terminationResult)
		("terminationCounterStarted", Mission::terminationCounterStarted)
		("generalAlarm", GeneralAlarm)("nextWatchID", ObjectManager->nextWatchID)
		("chance", chance)("treeBlocks", mission->gameSystem.maxTreeLOSCellBlock)("extractDistance", mission->gameSystem.maxExtractUnitDistance);

	const LogisticsData* campaign = LogisticsData::instance;
	Line script(point, "script");
	script("neverEndingStory", neverEndingStory)("invulnerable", invulnerableON)
		("salvageCraft", campaign->salvageCraftOverride)("repairTruck", campaign->repairTruckOverride)
		("artilleryPiece", campaign->artilleryPieceOverride)("deployer", campaign->deployerOverride);

	const mc2::rules::GameRules& rules = mc2::rules::current();
	Line published(point, "rules");
	published("resourcePoints", LogisticsData::instance->getResourcePoints())
		("ai", rules.ai)("heat", rules.heat)("salvage", rules.salvage)("weaponSupply", rules.weaponSupply)
		("calledShots", rules.calledShots)("combatMovement", rules.combatMovement)
		("damageScale", rules.damageScale)("ammoExplosions", rules.ammoExplosions)
		("pilotSkillWeight", rules.pilotSkillWeight);

	if (Mover::triggerAreaMgr)
		for (const mc2::save::ScriptState::Trigger& area : Mover::triggerAreaMgr->areas())
			Line(point, mc2::fmt::format("trigger.{}", area.area))("type", area.type)("param", area.param)("hit", area.hit);

	Line timers(point, "timers");
	for (long i = 0; timerManager && timerManager->getTimer(i); ++i)
		if (!timerManager->getTimer(i)->isExpired())
			timers(mc2::fmt::format("t{}", i), timerManager->getTimer(i)->getCurrentTime());

	Line values(point, "missionValues");
	for (long i = 0; i < MAX_GLOBAL_MISSION_VALUES; ++i)
		if (globalMissionValues[i] != 0.0f)
			values(mc2::fmt::format("v{}", i), globalMissionValues[i]);
}

void objectiveState(std::string_view point)
{
	for (long team = 0; team < Team::numTeams; ++team)
	{
		if (!MPlayer && Team::teams[team] != Team::home)
			continue;		// single player reads no other team's, and saves none
		long number = 0;
		CObjectives& all = Team::teams[team]->objectives;
		for (CObjectives::EIterator it = all.Begin(); !it.IsDone(); it++, ++number)
			Line(point, mc2::fmt::format("objective.{}.{}", team, number))
				("status", (*it)->RecordedStatus())("unreported", (*it)->HasUnreportedChange())("active", (*it)->IsActive())
				("hidden", (*it)->IsHiddenTrigger())("activated", (*it)->ActivationTime())
				("points", (*it)->ResourcePoints())("priority", (*it)->Priority());
	}
}

void pilotState(std::string_view point, std::string_view name, MechWarrior* pilot)
{
	auto data = std::make_unique<MechWarriorData>();
	pilot->copyToData(*data);
	const MechWarriorData& d = *data;
	Line line(point, name);
	line("wounds", d.wounds)("health", d.health)("status", d.status)("vehicle", d.vehicleWID)
		("courage", d.courage)("kills", d.numKilled)("oldPilot", d.oldPilot)
		("brainUpdate", d.brainUpdate)("combatUpdate", d.combatUpdate)("movementUpdate", d.movementUpdate)
		("weaponsStatus", d.weaponsStatusResult)("brainState", d.brainState)("willHelp", d.willHelp)
		("timeOfLastOrders", d.timeOfLastOrders)("attackRadius", d.attackRadius)
		("attackers", d.numAttackers)("alarmPriority", d.alarmPriority)
		("goalPlan", d.useGoalPlan)("goalAction", d.mainGoalAction)("goalObject", d.mainGoalObjectWID)
		("goal", d.mainGoalLocation)("orderState", d.orderState)
		("curOrder", d.curTacOrder.code)("curOrderTarget", d.curTacOrder.targetWID)
		("lastOrder", d.lastTacOrder.code)("ordersQueued", d.numTacOrdersQueued)
		("queueRuns", d.tacOrderQueueExecuting)("queueLoops", d.tacOrderQueueLooping)
		("coreScan", d.coreScanTargetWID)("coreAttack", d.coreAttackTargetWID)("coreMove", d.coreMoveTargetWID)
		("lastTarget", d.lastTargetWID)("lastTargetTime", d.lastTargetTime)("keepMoving", d.keepMoving)
		("attack.type", d.attackOrders.type)("attack.target", d.attackOrders.targetWID)
		("attack.pursue", d.attackOrders.pursue)("attack.tactic", d.attackOrders.tactic)
		("situation.mode", d.situationOrders.mode)("situation.openFire", d.situationOrders.openFire)
		("situation.fireRange", d.situationOrders.fireRange)("situation.fireOdds", d.situationOrders.fireOdds)
		("move.goalType", d.moveOrders.goalType)("move.goalObject", d.moveOrders.goalObjectWID)
		("move.goal", d.moveOrders.goalLocation)("move.nextUpdate", d.moveOrders.nextUpdate)
		("move.state", d.moveOrders.moveState)("move.stateGoal", d.moveOrders.moveStateGoal)
		("move.speedType", d.moveOrders.speedType)("move.speed", d.moveOrders.speedVelocity)
		("move.wayPts", d.moveOrders.numWayPts)("move.wayPt", d.moveOrders.curWayPt)
		("move.wayDir", d.moveOrders.curWayDir)("move.pathType", d.moveOrders.pathType)
		("move.globalSteps", d.moveOrders.numGlobalSteps)("move.globalStep", d.moveOrders.curGlobalStep)
		("move.path0", d.moveOrders.path[0].numSteps)("move.step0", d.moveOrders.path[0].curStep)
		("move.path1", d.moveOrders.path[1].numSteps)("move.step1", d.moveOrders.path[1].curStep)
		("move.lastStep", d.moveOrders.timeOfLastStep)("move.yieldTime", d.moveOrders.yieldTime)
		("move.yieldState", d.moveOrders.yieldState)("move.wait", d.moveOrders.waitForPointTime)
		("move.run", d.moveOrders.run)("pathRequested", pilot->getMovePathRequest() != nullptr)
		("priorities", d.targetPriorityList.size)
		.list("alarms", NUM_PILOT_ALARMS, [&d](long i) { return static_cast<int>(d.alarm[i].numTriggers); })
		.list("skills", NUM_SKILLS, [&d](long i) { return static_cast<int>(d.skills[i]); })
		.list("memory", NUM_MEMORY_CELLS, [&d](long i) { return d.memory[i].integer; });
}

void moverState(std::string_view point, long index, Mover* mover)
{
	auto data = std::make_unique<MoverData>();
	mover->Mover::CopyTo(data.get());
	const MoverData& d = *data;
	const std::string name = mc2::fmt::format("mover.{}", index);
	{
		Line line(point, name);
		line("partId", d.partId)("pos", d.position)("rot", d.rotation)("vel", d.velocity)("status", d.status)
			("flags", ownFlags(d.flags))("team", d.teamId)("commander", d.commanderId)("group", d.groupId)
			("awake", mover->getAwake())("cv", d.curCV)("tonnage", d.tonnage)("threat", d.threatRating)
			("moveLevel", d.moveLevel)("moveType", d.moveType)("attackRange", d.attackRange)
			("suppression", d.suppressionFire)("damageTally", d.damageRateTally)("damageCheck", d.damageRateCheckTime)
			("pilotCheckModifier", d.pilotCheckModifier)("failedCheck", d.failedPilotingCheck)
			("engineBlowTime", d.engineBlowTime)("maxSpeed", d.maxMoveSpeed)("minRange", d.minRange)
			("maxRange", d.maxRange)("optimalRange", d.optimalRange)("weapons", d.numFunctionalWeapons)
			("effectiveness", d.weaponEffectiveness)("challenger", d.challengerWID)("gesture", d.lastGesture)
			("exploding", d.exploding)("withdrawing", d.withdrawing)("timeLeft", d.timeLeft)
			("yieldTimeLeft", d.yieldTimeLeft)("lastValid", d.lastValidPosition)("pivot", d.pivotDirection)
			("hustle", d.lastHustleTime)("marked", d.markDistanceMoved)("refitBuddy", d.refitBuddyWID)
			("recoverBuddy", d.recoverBuddyWID)("crashAvoidSelf", d.crashAvoidSelf)
			("crashAvoidPath", d.crashAvoidPath)("crashBlockSelf", d.crashBlockSelf)
			("crashBlockPath", d.crashBlockPath)("crashYield", d.crashYieldTime)
			("pathLocks", d.pathLocks)("pathLockLength", d.pathLockLength)("moveCenter", d.moveCenter)
			("moveRadius", d.moveRadius)("sinceMoving", d.timeSinceMoving)("sinceFired", d.timeSinceFiredLast)
			("onGui", d.isOnGui)("conStat", d.conStat)
			.list("armor", d.numArmorLocations, [&d](long i) { return d.armor[i].curArmor; })
			.list("structure", d.numBodyLocations, [&d](long i) { return d.body[i].curInternalStructure; });
		const long items = static_cast<long>(d.numOther) + d.numWeapons + d.numAmmos;
		line.list("health", items, [&d](long i) { return static_cast<int>(d.inventory[i].health) * (d.inventory[i].disabled ? -1 : 1); })
			.list("amount", items, [&d](long i) { return static_cast<int>(d.inventory[i].amount); })
			.list("ready", items, [&d](long i) { return d.inventory[i].readyTime; });
	}
	if (mover->getObjectClass() == BATTLEMECH)
	{
		auto mech = std::make_unique<MechData>();
		static_cast<BattleMech*>(mover)->CopyTo(mech.get());
		Line(point, name + ".mech")("torso", mech->torsoRotation)("leftArm", mech->leftArmRotation)
			("rightArm", mech->rightArmRotation)("fallen", mech->fallen)("inJump", mech->inJump)
			("lastJump", mech->lastJumpTime)("legStatus", mech->legStatus)("torsoStatus", mech->torsoStatus)
			("sensorOK", mech->sensorOK)("pivotRate", mech->pivotTurnRate)
			("alphaHeat", static_cast<BattleMech*>(mover)->alphaHeat.heatMilli)
			.list("mountsUsed", std::ssize(mech->apData.nodeUsed), [&mech](long i) { return mech->apData.nodeUsed[i]; });
	}
	if (SensorSystem* sensor = mover->getSensorSystem())
		Line(point, name + ".sensor")("range", sensor->range)("broken", sensor->broken)
			("on", sensor->notShutdown)("los", sensor->hasLOSCapability)
			("contacts", sensor->numContacts)
			("team", sensor->master ? sensor->master->teamId : -1)("place", sensor->masterIndex >= 0);
	if (ContactInfoPtr contact = mover->getContactInfo())
		Line(point, name + ".seen").list("status", MAX_TEAMS, [contact](long i) { return static_cast<int>(contact->contactStatus[i]); });
	if (mover->getPilot())
		pilotState(point, name + ".pilot", mover->getPilot());
}

// (by handle: a load puts the buildings in another order in their list)
void buildingState(std::string_view point)
{
	Line(point, "controls")("turrets", ObjectManager->numTurretControls)("gates", ObjectManager->numGateControls)
		("power", ObjectManager->numPowerGenerators)("special", ObjectManager->numSpecialBuildings);
	for (long i = 0; i < ObjectManager->getNumBuildings(); ++i)
		if (Building* building = ObjectManager->getBuilding(i))
			Line(point, mc2::fmt::format("building.{}", building->getHandle()))("damage", building->getDamage())("status", building->getStatus())
				("flags", ownFlags(building->flags))("team", building->getTeamId())("captureTime", building->captureTime)
				("parent", building->parent)("near", building->moverInProximity)("nearTimer", building->proximityTimer)
				("sensorTeam", building->sensorSystem && building->sensorSystem->master ? building->sensorSystem->master->teamId : -1)
				("sensorBroken", building->sensorSystem && building->sensorSystem->broken);
	for (long i = 0; i < ObjectManager->getNumTurrets(); ++i)
		if (Turret* turret = ObjectManager->getTurret(i))
			Line(point, mc2::fmt::format("turret.{}", turret->getHandle()))("damage", turret->getDamage())("status", turret->getStatus())
				("flags", ownFlags(turret->flags, OBJECT_FLAG_FACING_TARGET))("facing", turret->getFlag(OBJECT_FLAG_FACING_TARGET))
				("team", turret->getTeamId())("rot", turret->turretRotation)
				("target", turret->targetWID)("idleWait", turret->idleWait)("node", turret->currentWeaponNode)
				("parent", turret->parent)
				.list("ready", MAX_TURRET_WEAPONS, [turret](long w) { return turret->readyTime[w]; });
	for (long i = 0; i < ObjectManager->getNumGates(); ++i)
		if (Gate* gate = ObjectManager->getGate(i))
		{
			Line line(point, mc2::fmt::format("gate.{}", gate->getHandle()));
			line("damage", gate->getDamage())("team", gate->getTeamId())("opened", gate->opened)
				("opening", gate->opening)("closed", gate->closed)("closing", gate->closing)
				("reason", gate->reasonToOpen)("lockedOpen", gate->lockedOpen)("lockedClose", gate->lockedClose)
				("parent", gate->parent)
				.list("areaOpen", gate->numSubAreas0, [gate](long a) {
					const long area = gate->subAreas0[a];
					return (area >= 0 && area < GlobalMoveMap[0]->numAreas) ? static_cast<int>(GlobalMoveMap[0]->areas[area].open) : -1;
				});
		}
}

} // namespace

void write(std::string_view point)
{
	if (!logFile() || !mission || !ObjectManager)
		return;
	const bool reseed = mc2::gate::get<"MC2_STATE_LOG_RESEED">();
	missionState(point, reseed ? gos_rand() : -1);
	objectiveState(point);
	for (const auto& script : ABLi_describeState())
		Line(point, script);
	for (long i = 0; i < ObjectManager->getNumMovers(); ++i)
		if (Mover* mover = ObjectManager->getMover(i))
			moverState(point, i, mover);
	buildingState(point);
	for (long i = 0; i < Team::numTeams; ++i)
		if (TeamSensorSystem* sensors = SensorManager ? SensorManager->getTeamSensor(i) : nullptr)
			Line(point, mc2::fmt::format("teamSensors.{}", i))("contacts", sensors->numContacts)
				("enemies", sensors->numEnemyContacts)("sensors", sensors->numSensors);
	fflush(logFile());
	// what follows starts from the tick's own seed, whatever ran before
	if (reseed)
		gos_srand(static_cast<unsigned int>(tickNow()) + 1u);
}

} // namespace mc2::statelog
