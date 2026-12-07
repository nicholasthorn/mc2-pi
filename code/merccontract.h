#ifndef MERCCONTRACT_H
#define MERCCONTRACT_H

#include <cstdint>
#include <string>
#include <vector>

// The rules of the mercenary mode (planning/future-features/OPEN-WORLD.md):
// worlds, licences, contract rolls, and turning a stock mission into a contract.
// No GL, SDL or game dependency, so it can be unit tested; code/mercmode.cpp
// connects it to the game.

struct MercUnit {
	long objectNumber = 0;
	std::string csvFile;
	bool vehicle = false;			// written "v123:Vedette": a vehicle's control data and profile
};

// A local with something to say when the lance comes by: "Name|line" in the campaign file.
struct MercVoice {
	std::string name;
	std::string line;
};

// One of a crowd, and what it is doing (a warrior script): parked unless told otherwise.
struct MercCivilian {
	MercUnit unit;
	std::string brain = "dredattack01";
};

// Civilians going about their day at one of a map's quiet spots, away from the job.
struct MercCrowd {
	float x = 0.0f;
	float y = 0.0f;
	std::vector<MercCivilian> units;
	MercVoice voice;					// said once, when the lance comes within MERC_TALK_RADIUS
};

struct MercWorld {
	std::string name;
	std::string faction;
	std::string description;
	std::string championName;
	std::string shopFile;			// purchase file offered here, without path or extension
	std::string operationFile;		// star map view of this world
	std::vector<std::string> maps;	// stock missions whose terrain contracts use
	std::vector<std::string> nightMaps;	// those of them lit as night: offered less often
	std::vector<MercUnit> enemies;
	std::vector<MercUnit> champions;
	std::vector<MercUnit> garrison;		// the client's own troops, on some jobs
	std::vector<MercUnit> civilians;	// unarmed traffic caught in the area, on some jobs
	std::string garrisonCommander;		// who speaks for the garrison
	std::string civilianLeader;			// and for the civilians caught near the fight
	std::vector<MercVoice> locals;		// the people met around the map
	long requiredLicences = 0;		// licences held before you can jump here
	long jumpCost = 0;
	long tier = 1;					// sets contract size and pay
};

struct MercState {
	long world = 0;
	long licences = 0;				// champions beaten, each opens the next world
	uint32_t seed = 1;
	long contractsDone = 0;			// changes what the board offers

	// the rival's memory of you
	long rivalRank = 0;				// rises after every fight, whoever wins
	long rivalWins = 0;				// fights the rival won
	long rivalLosses = 0;			// fights you won: MERC_RIVAL_FIGHTS_TO_END ends it
	long rivalNextFight = 2;		// on the board once contractsDone reaches this
	long rivalLastWorld = -1;		// where you last fought, -1 before the first fight
	bool rivalWonLast = false;
};

// The rival of a campaign: the same person for the whole game, with one ride per rank.
struct MercRival {
	std::string name;
	std::string unit;
	std::vector<MercUnit> mechs;
};

// What a contract asks for. Every kind but the assault needs something from the
// map survey, so mercSettleJob turns it back into an assault where that is missing.
enum MercJob {
	MERC_JOB_ASSAULT,		// destroy the enemy lance where it stands
	MERC_JOB_BOUNTY,		// kill its leader: the escorts are a bonus
	MERC_JOB_DEFEND,		// the lance marches on the garrison: lost if the garrison is
	MERC_JOB_SWEEP,			// visit the nav points: the lance comes for you once you start
	MERC_JOB_DEMOLITION,	// destroy a building the lance guards: the lance is a bonus
	MERC_JOB_COUNT
};
const char* mercJobName(MercJob job);

// A building worth a demolition job (mercstarts.txt, "x,y,row,col,team,name").
struct MercTarget {
	float x = 0.0f;
	float y = 0.0f;
	long row = 0;
	long col = 0;
	long team = -1;
	std::string name;
};
bool mercParseTarget(const std::string& text, MercTarget& target);

// A quiet spot of a map where civilians can be (mercstarts.txt, "x,y").
struct MercSpot {
	float x = 0.0f;
	float y = 0.0f;
};
bool mercParseSpot(const std::string& text, MercSpot& spot);

const long MERC_RIVAL_FIGHTS_TO_END = 3;
// jobs and jumps before the rival comes back
const long MERC_RIVAL_COOLDOWN = 3;

struct MercContract {
	std::string fileName;			// merc_c<slot>_<map>: see mercContractMap
	std::string map;
	std::string title;
	std::string blurb;
	std::string pilotProfile;
	std::vector<MercUnit> lance;
	// Bystanders, on the player's side but not under orders (as the stock
	// missions field allies and ambulances: team 0, commander 2). They need a
	// place to stand from the start pair, so a contract without one has none.
	std::vector<MercUnit> garrison;
	std::vector<MercUnit> civilians;
	std::string garrisonCommander;
	std::string civilianLeader;
	// From mercRollCrowds once the start pair is known: mercRollContract leaves it empty.
	std::vector<MercCrowd> crowds;
	long pay = 0;
	long dropWeight = 0;
	long resourcePoints = 0;
	bool champion = false;
	bool rival = false;
	// What is asked. mercRollContract sets the kind it would like and the
	// weather; mercSettleJob fills in the rest, or falls back to an assault.
	MercJob job = MERC_JOB_ASSAULT;
	bool rain = false;
	std::string mark;					// bounty: who the lance's leader is
	MercTarget target;					// demolition
	std::vector<MercSpot> waypoints;	// sweep
};

// parses "48:Raven,v123:Vedette" (v: a vehicle); entries without a number are dropped
std::vector<MercUnit> mercParseUnits(const std::string& text);
std::vector<std::string> mercParseList(const std::string& text);

bool mercCanJump(const MercState& state, const std::vector<MercWorld>& worlds, long world);
// beating the champion of a world opens the next: a repeat fight opens nothing
bool mercChampionAvailable(const MercState& state, const MercWorld& world);
void mercChampionBeaten(MercState& state, const MercWorld& world);

// the same state and slot always give the same contract, so a save holds only the state
MercContract mercRollContract(const MercState& state, const MercWorld& world, long slot);

bool mercRivalDue(const MercState& state, const MercRival& rival);
const char* mercRivalRankName(long rank);
// the rival's fight on the current world: the taunt remembers the last one
MercContract mercRollRivalContract(const MercState& state, const std::vector<MercWorld>& worlds,
	const MercRival& rival, long slot);
void mercRivalBeaten(MercState& state);		// you won the fight
void mercRivalWon(MercState& state);		// the rival won it
// one line for the board about where things stand with the rival, "" before the first fight
std::string mercRivalNews(const MercState& state, const MercRival& rival);

bool mercIsContractName(const std::string& name);
// the stock mission whose terrain a contract uses, "" if name is not a contract
std::string mercContractMap(const std::string& name);

// the cost of a mech that came home with this fraction of its armour gone
long mercRepairBill(float damageFraction, long tons);

// the guild's stake for a company with no mechs: enough to buy one
const long MERC_GROUNDED_STAKE = 100000;
// C-Bills once the repairs are paid: never debt, and never stuck with no way to fight
long mercCBillsAfterJob(long cBills, long repairs, bool hasMechs);

// Cell grids hold 1 for true, row by row. The cells a walk from the start can get to, on
// passable cells, and the true cell nearest to (row, col); false if there is none.
std::vector<uint8_t> mercReachableCells(const std::vector<uint8_t>& passable, long width, long height,
	long startRow, long startCol);
bool mercNearestCell(const std::vector<uint8_t>& cells, long width, long height, long row, long col,
	long& outRow, long& outCol);

// Where a contract starts the two sides, so the same map plays differently
// from job to job. The pairs come from the map survey (scripts/map_poi.py,
// merc/data/campaign/mercstarts.txt): clear ground, a walk apart.
struct MercStart {
	float playerX = 0.0f;
	float playerY = 0.0f;
	float enemyX = 0.0f;
	float enemyY = 0.0f;
	bool hasNpc = false;			// room near the enemy for a garrison or civilians
	float npcX = 0.0f;
	float npcY = 0.0f;
};

// parses "playerX,playerY,enemyX,enemyY" and optionally ",npcX,npcY"; false
// unless it is exactly four or six numbers
bool mercParseStart(const std::string& text, MercStart& start);
// which of a map's `count` pairs this contract uses: the same for the same
// state and slot, -1 when there are none
long mercPickStart(const MercState& state, long slot, long count);

// "Name|line"; false unless both parts are there
bool mercParseVoice(const std::string& text, MercVoice& voice);

// a night map is kept one time in this many (mercRollContract)
const long MERC_NIGHT_ONE_IN = 4;
// how close a unit comes to the drop zone to end a finished job
const float MERC_DUSTOFF_RADIUS = 400.0f;
// how close the lance comes before a local speaks, or the garrison joins it
const float MERC_TALK_RADIUS = 300.0f;
const float MERC_LINKUP_RADIUS = 400.0f;
// A crowd keeps out of the fight. The enemy's brain (merc_enemy, written by
// merc/make_content.py) goes for armed units within 750; both groups stand up
// to 128 from their point and a civilian drives up to 200 from where it stands.
// The engine does not target the unarmed, so this is for stray fire and traffic.
const float MERC_CROWD_FROM_ENEMY = 1250.0f;
// And it is clear of the player's start and the bystanders' point: each group
// stands up to 192 from its point, a civilian drives 200 more, and a local
// must not speak (MERC_TALK_RADIUS) before the lance has moved.
const float MERC_CROWD_CLEARANCE = 700.0f;

// The civilians of an ordinary job: one to three of the map's spots, one to
// three vehicles at each, each doing something of its own, and one local per
// spot with a line for the lance. The same for the same state and slot. Spots
// near the enemy, on the player's start or on the bystanders' place are left
// empty, and a licence or rival fight has no crowds.
std::vector<MercCrowd> mercRollCrowds(const MercState& state, const MercWorld& world,
	const MercContract& contract, long slot, const MercStart& start, const std::vector<MercSpot>& spots);

// A job is not worth walking this little, and the building of a demolition
// job stands between these distances from the lance that guards it.
const float MERC_WAYPOINT_FROM_START = 900.0f;
const float MERC_TARGET_NEAR = 250.0f;
const float MERC_TARGET_FAR = 1200.0f;
// how long the raiders of a defence wait before they march (so the lance can
// get to the garrison), and how long those of a sweep wait if nobody finds them
const float MERC_RAID_DELAY = 80.0f;
const float MERC_SWEEP_DELAY = 300.0f;

// Makes the rolled job playable on the ground the contract got: `start` is its
// start pair (nullptr without one), `spots` and `targets` the map's quiet spots
// and buildings. Sets the title, the briefing and what the job needs (the
// garrison of a defence, the nav points of a sweep, the building of a
// demolition, the name on a bounty). A job the ground cannot hold becomes an
// assault, as rolled. The same for the same state and slot.
void mercSettleJob(MercContract& contract, const MercState& state, const MercWorld& world, long slot,
	const MercStart* start, const std::vector<MercSpot>& spots, const std::vector<MercTarget>& targets);

// The text of a mission file for the contract: the terrain settings and player
// units of the stock mission, with its enemies, objectives and script replaced.
// With a start pair the player's units, the camera and the enemies go where it
// says. Without one the player starts where the mission did and the enemies at
// the spot farthest from there that the mission used. Either way Mission::init
// moves any enemy the player could not walk to. Returns "" if the source has
// no player units, enemies or objective to work from.
std::string mercBuildContractFit(const std::string& sourceFit, const MercContract& contract,
	const MercStart* start = nullptr);

#endif
