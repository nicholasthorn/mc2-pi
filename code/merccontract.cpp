#include "merccontract.h"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

const char* const kContractPrefix = "merc_c";

// xorshift over a hash of the inputs: rolls must not depend on the platform's rand()
struct Rng {
	uint32_t s;
	Rng(uint32_t seed, uint32_t a, uint32_t b)
		: s((seed ^ (a * 2654435761u) ^ (b * 40503u)) | 1u)
	{
		for (int i = 0; i < 4; i++)
			next();
	}
	uint32_t next()
	{
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	size_t pick(size_t count) { return count ? next() % count : 0; }
};

std::string trim(const std::string& text)
{
	const size_t first = text.find_first_not_of(" \t\r\n");
	if (first == std::string::npos)
		return "";
	return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

struct Block {
	std::string name;
	std::string text;		// everything after the [name] line
};

std::vector<Block> splitBlocks(const std::string& fit)
{
	std::vector<Block> blocks;
	size_t pos = 0;
	while (pos < fit.size()) {
		size_t end = fit.find('\n', pos);
		if (end == std::string::npos)
			end = fit.size();
		const std::string line = fit.substr(pos, end - pos);
		const size_t close = line.find(']');
		if (!line.empty() && line[0] == '[' && close != std::string::npos) {
			Block b;
			b.name = line.substr(1, close - 1);
			blocks.push_back(b);
		} else if (!blocks.empty() && line.rfind("FITend", 0) != 0) {
			blocks.back().text += line;
			blocks.back().text += '\n';
		}
		pos = end + 1;
	}
	return blocks;
}

const Block* findBlock(const std::vector<Block>& blocks, const std::string& name)
{
	for (const Block& b : blocks)
		if (b.name == name)
			return &b;
	return nullptr;
}

// "<type> <key> = <value>": the value of key, "" if absent
std::string valueOf(const std::string& text, const std::string& key)
{
	size_t pos = 0;
	while (pos < text.size()) {
		size_t end = text.find('\n', pos);
		if (end == std::string::npos)
			end = text.size();
		const std::string line = text.substr(pos, end - pos);
		const size_t eq = line.find('=');
		if (eq != std::string::npos) {
			const std::string left = trim(line.substr(0, eq));
			const size_t space = left.rfind(' ');
			if (space != std::string::npos && left.substr(space + 1) == key)
				return trim(line.substr(eq + 1));
		}
		pos = end + 1;
	}
	return "";
}

// replaces the value of key, keeping its type; a key not there is added, as `type key`
void setValue(std::string& text, const char* type, const std::string& key, const std::string& value)
{
	size_t pos = 0;
	while (pos < text.size()) {
		size_t end = text.find('\n', pos);
		if (end == std::string::npos)
			end = text.size();
		const std::string line = text.substr(pos, end - pos);
		const size_t eq = line.find('=');
		if (eq != std::string::npos) {
			const std::string left = trim(line.substr(0, eq));
			const size_t space = left.rfind(' ');
			if (space != std::string::npos && left.substr(space + 1) == key) {
				text.replace(pos, end - pos, left + " = " + value);
				return;
			}
		}
		pos = end + 1;
	}
	text += std::string(type) + " " + key + " = " + value + "\n";
}

std::string quoted(const std::string& text)
{
	std::string out = text;
	std::replace(out.begin(), out.end(), '"', '\'');
	return "\"" + out + "\"";
}

float numberOf(const std::string& text, const std::string& key)
{
	return static_cast<float>(std::atof(valueOf(text, key).c_str()));
}

bool startsWithNumberedBlock(const std::string& name, const char* prefix, const char* suffix)
{
	const size_t len = std::strlen(prefix);
	if (name.compare(0, len, prefix) != 0)
		return false;
	size_t i = len;
	while (i < name.size() && name[i] >= '0' && name[i] <= '9')
		i++;
	return i > len && name.compare(i, std::string::npos, suffix) == 0;
}

bool isUnitBlock(const std::string& name)
{
	return startsWithNumberedBlock(name, "Part", "") || startsWithNumberedBlock(name, "Warrior", "")
		|| (name.rfind("Warrior", 0) == 0 && name.find("Cell") != std::string::npos);
}

bool isReplacedBlock(const std::string& name)
{
	if (isUnitBlock(name) || name == "Warriors" || name == "Parts" || name == "Script")
		return true;
	if (name.rfind("Commander", 0) == 0 && name.find("Group:") != std::string::npos)
		return true;
	// every team's objectives: the enemy keeps none of the old mission's
	return name.rfind("Team", 0) == 0 && name.find("Objective") != std::string::npos;
}

std::string matesLine(long first, long count)
{
	std::string out;
	for (long i = 0; i < 12; i++) {
		out += std::to_string(i < count ? first + i : 0);
		out += ',';
	}
	return out;
}

char* formatFloat(char* buffer, size_t size, float value)
{
	std::snprintf(buffer, size, "%.6f", static_cast<double>(value));
	return buffer;
}

} // namespace

std::vector<std::string> mercParseList(const std::string& text)
{
	std::vector<std::string> out;
	size_t pos = 0;
	while (pos <= text.size()) {
		size_t end = text.find(',', pos);
		if (end == std::string::npos)
			end = text.size();
		const std::string item = trim(text.substr(pos, end - pos));
		if (!item.empty())
			out.push_back(item);
		pos = end + 1;
	}
	return out;
}

std::vector<MercUnit> mercParseUnits(const std::string& text)
{
	std::vector<MercUnit> out;
	for (const std::string& item : mercParseList(text)) {
		const size_t colon = item.find(':');
		if (colon == std::string::npos || colon == 0 || colon + 1 == item.size())
			continue;
		MercUnit unit;
		unit.vehicle = item[0] == 'v';
		unit.objectNumber = std::atol(item.c_str() + (unit.vehicle ? 1 : 0));
		unit.csvFile = trim(item.substr(colon + 1));
		if (unit.objectNumber > 0)
			out.push_back(unit);
	}
	return out;
}

bool mercCanJump(const MercState& state, const std::vector<MercWorld>& worlds, long world)
{
	if (world < 0 || world >= static_cast<long>(worlds.size()) || world == state.world)
		return false;
	return state.licences >= worlds[static_cast<size_t>(world)].requiredLicences;
}

bool mercChampionAvailable(const MercState& state, const MercWorld& world)
{
	return !world.champions.empty() && state.licences < world.tier;
}

void mercChampionBeaten(MercState& state, const MercWorld& world)
{
	if (mercChampionAvailable(state, world))
		state.licences = world.tier;
}

// the sentences a briefing has about who else is on the map
static const char* const kCiviliansText = " Civilian vehicles are caught in the area.";
static std::string garrisonText(const MercContract& c)
{
	return c.garrisonCommander.empty()
		? " The local garrison is still holding nearby: link up and it will fight beside you."
		: " " + c.garrisonCommander + " is still holding nearby with the local garrison: link up and they will fight beside you.";
}

// the stream a contract's job comes from: mercRollContract and mercSettleJob each take their own
static Rng jobRng(const MercState& state, long slot, uint32_t salt = 0)
{
	return Rng(state.seed ^ 0x51ed270bu ^ salt,
		static_cast<uint32_t>(state.contractsDone) * 7u + static_cast<uint32_t>(state.world) * 131u,
		static_cast<uint32_t>(slot));
}

const char* mercJobName(MercJob job)
{
	static const char* const kNames[] = {"assault", "bounty", "defend", "sweep", "demolition"};
	return job >= 0 && job < MERC_JOB_COUNT ? kNames[job] : "";
}

// The map of a contract. A night map is hard to read, so it is kept one time
// in four and a day map of the world is taken otherwise: from a stream of its
// own, so the rest of the contract rolls as it did.
static std::string pickMap(const MercWorld& world, Rng& rng, const MercState& state, long slot)
{
	if (world.maps.empty())
		return "";
	const std::string& map = world.maps[rng.pick(world.maps.size())];
	const auto isNight = [&](const std::string& name) {
		return std::find(world.nightMaps.begin(), world.nightMaps.end(), name) != world.nightMaps.end();
	};
	if (!isNight(map))
		return map;
	std::vector<std::string> day;
	for (const std::string& name : world.maps)
		if (!isNight(name))
			day.push_back(name);
	Rng night(state.seed ^ 0x6d2b79f5u,
		static_cast<uint32_t>(state.contractsDone) * 7u + static_cast<uint32_t>(state.world) * 131u,
		static_cast<uint32_t>(slot));
	if (day.empty() || night.pick(MERC_NIGHT_ONE_IN) == 0)
		return map;
	return day[night.pick(day.size())];
}

MercContract mercRollContract(const MercState& state, const MercWorld& world, long slot)
{
	static const char* const kJobs[] = {
		"Clear the raiders",
		"Break the blockade",
		"Hunt the deserters",
		"Secure the supply line",
		"Drive off the pirates",
		"Answer the distress call",
	};
	static const char* const kOpeners[] = {
		"A local garrison will not ask where you came from, only whether the job gets done.",
		"Nobody else would take this one. The money is good because the odds are not.",
		"Word in the bar is that a lance has been bleeding the settlements dry.",
		"The client wants this quiet and quick, and will pay on proof.",
	};

	Rng rng(state.seed, static_cast<uint32_t>(state.contractsDone) * 7u + static_cast<uint32_t>(state.world) * 131u,
		static_cast<uint32_t>(slot));

	MercContract c;
	c.champion = slot == 2 && mercChampionAvailable(state, world);
	c.map = pickMap(world, rng, state, slot);
	c.fileName = std::string(kContractPrefix) + std::to_string(slot) + "_" + c.map;

	const long tier = std::max(1L, world.tier);
	c.dropWeight = 150 + 50 * tier;
	c.resourcePoints = 12000 + 4000 * tier;

	if (c.champion) {
		c.title = "Licence fight: " + world.championName;
		c.blurb = world.championName + " holds the mercenary licence on " + world.name
			+ ". Beat this lance and the guild will open the next jump to you.";
		c.pilotProfile = "PMWVeteran";
		c.lance = world.champions;
		c.pay = 90000 * tier;
		c.dropWeight += 50;
	} else {
		c.title = kJobs[rng.pick(sizeof(kJobs) / sizeof(kJobs[0]))];
		c.blurb = std::string(kOpeners[rng.pick(sizeof(kOpeners) / sizeof(kOpeners[0]))])
			+ " Client: " + world.faction + ". Destroy the enemy lance on " + world.name + ".";
		c.pilotProfile = "PMWGreen";
		const size_t size = static_cast<size_t>(1 + tier) + rng.pick(2);
		for (size_t i = 0; i < size && !world.enemies.empty(); i++)
			c.lance.push_back(world.enemies[rng.pick(world.enemies.size())]);
		c.pay = (30000 + static_cast<long>(rng.pick(11)) * 2000) * tier;

		// who else is there: its own stream, so the fight above rolls as it always did
		Rng others(state.seed ^ 0x9e3779b9u,
			static_cast<uint32_t>(state.contractsDone) * 7u + static_cast<uint32_t>(state.world) * 131u,
			static_cast<uint32_t>(slot));
		const size_t kind = others.pick(4);		// nobody, a garrison, civilians, both
		if ((kind == 1 || kind == 3) && !world.garrison.empty()) {
			const size_t count = 1 + others.pick(2) + (tier > 2 ? 1 : 0);
			for (size_t i = 0; i < count; i++)
				c.garrison.push_back(world.garrison[others.pick(world.garrison.size())]);
			c.garrisonCommander = world.garrisonCommander;
			c.blurb += garrisonText(c);
		}
		if ((kind == 2 || kind == 3) && !world.civilians.empty()) {
			const size_t count = 2 + others.pick(3);
			for (size_t i = 0; i < count; i++)
				c.civilians.push_back(world.civilians[others.pick(world.civilians.size())]);
			c.civilianLeader = world.civilianLeader;
			c.blurb += kCiviliansText;
		}

		// what is asked and the weather: again a stream of their own
		Rng jobs = jobRng(state, slot);
		// an assault is still the commonest job
		static const MercJob kKinds[] = {MERC_JOB_ASSAULT, MERC_JOB_ASSAULT, MERC_JOB_BOUNTY, MERC_JOB_BOUNTY,
			MERC_JOB_DEFEND, MERC_JOB_DEFEND, MERC_JOB_SWEEP, MERC_JOB_SWEEP, MERC_JOB_DEMOLITION, MERC_JOB_DEMOLITION};
		c.job = kKinds[jobs.pick(sizeof(kKinds) / sizeof(kKinds[0]))];
		c.rain = jobs.pick(5) == 0;
	}
	return c;
}

bool mercRivalDue(const MercState& state, const MercRival& rival)
{
	return !rival.name.empty() && !rival.mechs.empty() && state.rivalLosses < MERC_RIVAL_FIGHTS_TO_END
		&& state.contractsDone >= state.rivalNextFight;
}

const char* mercRivalRankName(long rank)
{
	static const char* const kRanks[] = {"Upstart", "Hunter", "Veteran", "Legend"};
	const long last = static_cast<long>(sizeof(kRanks) / sizeof(kRanks[0])) - 1;
	return kRanks[std::max(0L, std::min(rank, last))];
}

MercContract mercRollRivalContract(const MercState& state, const std::vector<MercWorld>& worlds,
	const MercRival& rival, long slot)
{
	static const char* const kProfiles[] = {"PMWRegular", "PMWVeteran", "PMWElite"};

	const MercWorld& world = worlds[static_cast<size_t>(state.world)];
	const std::string lastWorld = state.rivalLastWorld >= 0 && state.rivalLastWorld < static_cast<long>(worlds.size())
		? worlds[static_cast<size_t>(state.rivalLastWorld)].name : "";

	Rng rng(state.seed, static_cast<uint32_t>(state.rivalRank) * 977u + static_cast<uint32_t>(state.contractsDone),
		static_cast<uint32_t>(slot) + 17u);

	MercContract c;
	c.rival = true;
	c.map = pickMap(world, rng, state, slot);
	c.fileName = std::string(kContractPrefix) + std::to_string(slot) + "_" + c.map;
	c.title = "Rival: " + rival.name;

	const long rank = std::max(0L, state.rivalRank);
	const long ride = std::min(rank, static_cast<long>(rival.mechs.size()) - 1);
	c.lance.push_back(rival.mechs[static_cast<size_t>(ride)]);
	const long escorts = std::min(1 + rank, 3L);
	for (long i = 0; i < escorts && !world.enemies.empty(); i++)
		c.lance.push_back(world.enemies[rng.pick(world.enemies.size())]);
	c.pilotProfile = kProfiles[std::min(rank, 2L)];

	const long tier = std::max(1L, world.tier);
	const bool lastFight = state.rivalLosses >= MERC_RIVAL_FIGHTS_TO_END - 1;
	c.pay = (40000 + 20000 * std::min(rank, 3L)) * tier * (lastFight ? 2 : 1);
	c.dropWeight = 180 + 50 * tier;
	c.resourcePoints = 14000 + 4000 * tier;

	if (lastWorld.empty()) {
		c.blurb = "\"So you are the new company taking my contracts. Meet me on " + world.name
			+ " and we will see who keeps them.\" " + rival.name + " of " + rival.unit + " has called you out.";
	} else if (state.world != state.rivalLastWorld) {
		c.blurb = "\"Did you think a jump would shake me? I followed you from " + lastWorld + ".\" "
			+ rival.name + " is here, and has not forgotten.";
	} else if (state.rivalWonLast) {
		c.blurb = "\"You ran on " + lastWorld + ". Bring more friends this time.\" " + rival.name
			+ " is telling the whole bar how it went.";
	} else {
		c.blurb = "\"You got lucky on " + lastWorld + ". I walked out of that wreck, and I kept the scars.\" "
			+ rival.name + " is back, in a better mech.";
	}
	if (lastFight)
		c.blurb += " Beat " + rival.name + " once more and this is the last you will hear of " + rival.unit + ".";
	return c;
}

void mercRivalBeaten(MercState& state)
{
	state.rivalLosses++;
	state.rivalRank++;
	state.rivalWonLast = false;
	state.rivalLastWorld = state.world;
	state.rivalNextFight = state.contractsDone + MERC_RIVAL_COOLDOWN;
}

void mercRivalWon(MercState& state)
{
	state.rivalWins++;
	state.rivalRank++;
	state.rivalWonLast = true;
	state.rivalLastWorld = state.world;
	state.rivalNextFight = state.contractsDone + MERC_RIVAL_COOLDOWN;
}

std::string mercRivalNews(const MercState& state, const MercRival& rival)
{
	if (rival.name.empty() || state.rivalLastWorld < 0)
		return "";
	if (state.rivalLosses >= MERC_RIVAL_FIGHTS_TO_END)
		return "Word is that " + rival.name + " has retired, and " + rival.unit + " have gone quiet.";
	return "Rival: " + rival.name + ", " + mercRivalRankName(state.rivalRank) + ". You have won "
		+ std::to_string(state.rivalLosses) + ", lost " + std::to_string(state.rivalWins) + ".";
}

bool mercIsContractName(const std::string& name)
{
	return !mercContractMap(name).empty();
}

std::string mercContractMap(const std::string& name)
{
	const size_t len = std::strlen(kContractPrefix);
	if (name.compare(0, len, kContractPrefix) != 0)
		return "";
	const size_t under = name.find('_', len);
	if (under == std::string::npos)
		return "";
	return name.substr(under + 1);
}

long mercRepairBill(float damageFraction, long tons)
{
	const float damage = std::min(1.0f, std::max(0.0f, damageFraction));
	return static_cast<long>(damage * static_cast<float>(tons) * 200.0f);
}

std::vector<uint8_t> mercReachableCells(const std::vector<uint8_t>& passable, long width, long height,
	long startRow, long startCol)
{
	std::vector<uint8_t> reached(passable.size(), 0);
	const auto at = [width](long row, long col) { return static_cast<size_t>(row * width + col); };
	if (startRow < 0 || startCol < 0 || startRow >= height || startCol >= width || !passable[at(startRow, startCol)])
		return reached;
	std::vector<size_t> open;
	open.push_back(at(startRow, startCol));
	reached[open.back()] = 1;
	while (!open.empty()) {
		const size_t cell = open.back();
		open.pop_back();
		const long row = static_cast<long>(cell) / width, col = static_cast<long>(cell) % width;
		static const long kSteps[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
		for (const long* step : kSteps) {
			const long r = row + step[0], c = col + step[1];
			if (r < 0 || c < 0 || r >= height || c >= width || reached[at(r, c)] || !passable[at(r, c)])
				continue;
			reached[at(r, c)] = 1;
			open.push_back(at(r, c));
		}
	}
	return reached;
}

bool mercNearestCell(const std::vector<uint8_t>& cells, long width, long height, long row, long col,
	long& outRow, long& outCol)
{
	// far enough to cover the whole grid from (row, col), which may be off it
	const long most = std::max(std::labs(row) + height, std::labs(col) + width);
	for (long ring = 0; ring <= most; ring++) {
		for (long r = row - ring; r <= row + ring; r++) {
			for (long c = col - ring; c <= col + ring; c++) {
				const bool edge = r == row - ring || r == row + ring || c == col - ring || c == col + ring;
				if (!edge || r < 0 || c < 0 || r >= height || c >= width || !cells[static_cast<size_t>(r * width + c)])
					continue;
				outRow = r;
				outCol = c;
				return true;
			}
		}
	}
	return false;
}

long mercCBillsAfterJob(long cBills, long repairs, bool hasMechs)
{
	const long left = std::max(0L, cBills - repairs);
	return hasMechs ? left : std::max(left, MERC_GROUNDED_STAKE);
}

// "1, 2.5,-3": how many numbers, -1 if there are more than max or anything
// else is in the text (a trailing comma, a word, a value that is not finite)
static int parseFloats(const std::string& text, float* values, int max)
{
	int count = 0;
	const char* p = text.c_str();
	for (;;) {
		char* end = nullptr;
		const float value = std::strtof(p, &end);
		if (end == p || !std::isfinite(value) || count == max)
			return -1;
		values[count++] = value;
		p = end;
		while (*p == ' ')
			p++;
		if (*p != ',')
			break;
		p++;
	}
	return *p ? -1 : count;
}

bool mercParseStart(const std::string& text, MercStart& start)
{
	float values[6];
	const int count = parseFloats(text, values, 6);
	if (count != 4 && count != 6)
		return false;
	start.playerX = values[0];
	start.playerY = values[1];
	start.enemyX = values[2];
	start.enemyY = values[3];
	start.hasNpc = count == 6;
	start.npcX = start.hasNpc ? values[4] : 0.0f;
	start.npcY = start.hasNpc ? values[5] : 0.0f;
	return true;
}

long mercPickStart(const MercState& state, long slot, long count)
{
	if (count < 1)
		return -1;
	// its own stream: adding start pairs must not change what a contract is
	Rng rng(state.seed ^ 0x5bd1e995u,
		static_cast<uint32_t>(state.contractsDone) * 7u + static_cast<uint32_t>(state.world) * 131u,
		static_cast<uint32_t>(slot));
	return static_cast<long>(rng.pick(static_cast<size_t>(count)));
}

bool mercParseSpot(const std::string& text, MercSpot& spot)
{
	float values[2];
	if (parseFloats(text, values, 2) != 2)
		return false;
	spot.x = values[0];
	spot.y = values[1];
	return true;
}

bool mercParseTarget(const std::string& text, MercTarget& target)
{
	// five numbers, then the name: anything but a comma
	size_t comma = 0;
	for (int i = 0; i < 5; i++) {
		comma = text.find(',', comma);
		if (comma == std::string::npos)
			return false;
		comma++;
	}
	float v[5];
	const std::string name = trim(text.substr(comma));
	if (name.empty() || name.find(',') != std::string::npos || parseFloats(text.substr(0, comma - 1), v, 5) != 5)
		return false;
	target.x = v[0];
	target.y = v[1];
	target.row = static_cast<long>(v[2]);
	target.col = static_cast<long>(v[3]);
	target.team = static_cast<long>(v[4]);
	target.name = name;
	return true;
}

static float distance(float ax, float ay, float bx, float by)
{
	return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

void mercSettleJob(MercContract& c, const MercState& state, const MercWorld& world, long slot,
	const MercStart* start, const std::vector<MercSpot>& spots, const std::vector<MercTarget>& targets)
{
	if (c.champion || c.rival)
		return;

	Rng rng = jobRng(state, slot, 0x2545f491u);
	const long tier = std::max(1L, world.tier);
	std::string title, brief;
	bool garrisonLinksUp = true;

	// every job but the assault is placed by the survey: without a pair the
	// enemies stand where the stock mission had them, and may be moved from there
	MercJob job = start ? c.job : MERC_JOB_ASSAULT;
	if (job == MERC_JOB_DEFEND) {
		if (!start->hasNpc || world.garrison.empty()) {
			job = MERC_JOB_ASSAULT;
		} else {
			// a garrison worth defending, whatever the roll gave
			const size_t wanted = 2 + (tier > 2 ? 1 : 0);
			while (c.garrison.size() < wanted)
				c.garrison.push_back(world.garrison[rng.pick(world.garrison.size())]);
			c.garrisonCommander = world.garrisonCommander;
			const std::string who = c.garrisonCommander.empty() ? std::string("The local garrison") : c.garrisonCommander;
			title = "Hold the line";
			brief = who + " is dug in on " + world.name + " with a raiding lance on the way. Get to the garrison"
				" and destroy the raiders when they come: the job is lost if the garrison is.";
			garrisonLinksUp = false;
		}
	}
	if (job == MERC_JOB_SWEEP) {
		// spots that are a walk from the start, each the nearest to the one before
		std::vector<MercSpot> far;
		for (const MercSpot& spot : spots)
			if (distance(spot.x, spot.y, start->playerX, start->playerY) >= MERC_WAYPOINT_FROM_START)
				far.push_back(spot);
		const size_t wanted = std::min(far.size(), static_cast<size_t>(2 + rng.pick(2)));
		float x = start->playerX, y = start->playerY;
		for (size_t n = 0; n < wanted; n++) {
			size_t best = 0;
			for (size_t i = 1; i < far.size(); i++)
				if (distance(far[i].x, far[i].y, x, y) < distance(far[best].x, far[best].y, x, y))
					best = i;
			c.waypoints.push_back(far[best]);
			x = far[best].x;
			y = far[best].y;
			far.erase(far.begin() + static_cast<long>(best));
		}
		if (c.waypoints.size() < 2) {
			c.waypoints.clear();
			job = MERC_JOB_ASSAULT;
		} else {
			title = "Sweep the area";
			brief = "Raiders have been hitting traffic on " + world.name + " and nobody can say from where."
				" Sweep the nav points and destroy the lance when it shows itself.";
		}
	}
	if (job == MERC_JOB_DEMOLITION) {
		const MercTarget* best = nullptr;
		float bestDistance = 0.0f;
		for (const MercTarget& t : targets) {
			const float d = distance(t.x, t.y, start->enemyX, start->enemyY);
			// near the lance that guards it, and not where the player starts
			if (d < MERC_TARGET_NEAR || d > MERC_TARGET_FAR
				|| distance(t.x, t.y, start->playerX, start->playerY) < MERC_TARGET_FAR)
				continue;
			if (!best || d < bestDistance) {
				best = &t;
				bestDistance = d;
			}
		}
		if (!best) {
			job = MERC_JOB_ASSAULT;
		} else {
			c.target = *best;
			title = "Destroy the " + c.target.name;
			brief = "The raiders on " + world.name + " are working out of the " + c.target.name
				+ " they hold. Destroy it. The lance guarding it is worth a bonus, nothing more.";
		}
	}
	if (job == MERC_JOB_BOUNTY) {
		static const char* const kMarks[] = {"Red Anneke", "Colonel Voss", "the Widowmaker", "Jarl Okonkwo",
			"Mad Tamsin", "Captain Brakk", "the Surgeon", "Old Ironside"};
		c.mark = kMarks[rng.pick(sizeof(kMarks) / sizeof(kMarks[0]))];
		title = "Bounty: " + c.mark;
		brief = "The guild has posted a bounty on " + c.mark + ", last seen leading a lance on " + world.name
			+ ". Kill the leader. The escorts are worth a bonus, nothing more.";
	}

	c.job = job;
	if (job != MERC_JOB_ASSAULT) {
		c.title = title;
		c.blurb = brief + " Client: " + world.faction + ".";
		if (!c.garrison.empty() && garrisonLinksUp)
			c.blurb += garrisonText(c);
		if (!c.civilians.empty())
			c.blurb += kCiviliansText;
	}
	if (c.rain)
		c.blurb += " Forecast: heavy rain.";
}

bool mercParseVoice(const std::string& text, MercVoice& voice)
{
	const size_t bar = text.find('|');
	if (bar == std::string::npos)
		return false;
	voice.name = trim(text.substr(0, bar));
	voice.line = trim(text.substr(bar + 1));
	return !voice.name.empty() && !voice.line.empty();
}

std::vector<MercCrowd> mercRollCrowds(const MercState& state, const MercWorld& world,
	const MercContract& contract, long slot, const MercStart& start, const std::vector<MercSpot>& spots)
{
	std::vector<MercCrowd> out;
	if (contract.champion || contract.rival || world.civilians.empty())
		return out;

	const auto apart = [](const MercSpot& s, float x, float y, float gap) {
		return (s.x - x) * (s.x - x) + (s.y - y) * (s.y - y) >= gap * gap;
	};
	std::vector<MercSpot> open;
	for (const MercSpot& s : spots) {
		if (apart(s, start.enemyX, start.enemyY, MERC_CROWD_FROM_ENEMY)
			&& apart(s, start.playerX, start.playerY, MERC_CROWD_CLEARANCE)
			&& (!start.hasNpc || apart(s, start.npcX, start.npcY, MERC_CROWD_CLEARANCE)))
			open.push_back(s);
	}

	// its own stream again: the fight and the bystanders roll as they did
	Rng rng(state.seed ^ 0x7f4a7c15u,
		static_cast<uint32_t>(state.contractsDone) * 7u + static_cast<uint32_t>(state.world) * 131u,
		static_cast<uint32_t>(slot));
	static const char* const kDoing[] = {"dredattack01", "merc_civ_rounds", "merc_civ_shuttle"};
	std::vector<MercVoice> voices = world.locals;
	const size_t places = 1 + rng.pick(3);
	for (size_t i = 0; i < places && !open.empty(); i++) {
		const size_t at = rng.pick(open.size());
		MercCrowd crowd;
		crowd.x = open[at].x;
		crowd.y = open[at].y;
		open.erase(open.begin() + static_cast<std::ptrdiff_t>(at));
		const size_t count = 1 + rng.pick(3);
		for (size_t k = 0; k < count; k++) {
			MercCivilian civilian;
			civilian.unit = world.civilians[rng.pick(world.civilians.size())];
			civilian.brain = kDoing[rng.pick(sizeof(kDoing) / sizeof(kDoing[0]))];
			crowd.units.push_back(civilian);
		}
		if (!voices.empty()) {
			// nobody says their piece twice on one job
			const size_t who = rng.pick(voices.size());
			crowd.voice = voices[who];
			voices.erase(voices.begin() + static_cast<std::ptrdiff_t>(who));
		}
		out.push_back(crowd);
	}
	return out;
}

// A number a contract hands to a brain: the brain reads it with getRealMemory.
struct BrainCell {
	long cell;
	float value;
};
// the cells merc_raider reads (merc/make_content.py writes the brain)
const long kRaidTargetX = 30;
const long kRaidTargetY = 31;
const long kRaidDelay = 32;			// seconds before it marches, whatever else happens
const long kRaidFirstGoal = 33;		// it marches when any objective from this one...
const long kRaidLastGoal = 34;		// ...to this one is done: -1 for none

// A pilot with the three cells the stock missions give dredattack01, which the
// brains used here (all from the same guard brain) read the same way. The
// engine stops reading a pilot's cells at the first integer one written as the
// stock missions write it ("f Value"), so the contract's own come before those.
static std::string warriorBlock(const std::string& id, const std::string& profile, const std::string& brain,
	const std::vector<BrainCell>& cells = std::vector<BrainCell>())
{
	char num[32];
	std::string out = "[Warrior" + id + "]\nst Profile = " + quoted(profile) + "\nst Brain = " + quoted(brain)
		+ "\nl NumCells = " + std::to_string(3 + cells.size()) + "\nl NumStaticVars = 0\n\n"
		"[Warrior" + id + "Cell0]\nl Cell = 2\nl MemType = 1\nf Value = 150.000000\n\n";
	size_t n = 1;
	for (const BrainCell& c : cells)
		out += "[Warrior" + id + "Cell" + std::to_string(n++) + "]\nl Cell = " + std::to_string(c.cell)
			+ "\nl MemType = 1\nf Value = " + formatFloat(num, sizeof(num), c.value) + "\n\n";
	out += "[Warrior" + id + "Cell" + std::to_string(n) + "]\nl Cell = 9\nl MemType = 0\nf Value = 0.000000\n\n"
		"[Warrior" + id + "Cell" + std::to_string(n + 1) + "]\nl Cell = 28\nl MemType = 0\nf Value = 0.000000\n\n";
	return out;
}

std::string mercBuildContractFit(const std::string& sourceFit, const MercContract& contract,
	const MercStart* start)
{
	std::string source = sourceFit;
	source.erase(std::remove(source.begin(), source.end(), '\r'), source.end());

	const std::vector<Block> blocks = splitBlocks(source);
	if (contract.lance.empty())
		return "";

	// the player's units, and where the mission started its enemies
	std::vector<const Block*> playerParts;
	std::vector<const Block*> playerWarriors;
	float px = 0.0f, py = 0.0f;
	for (const Block& b : blocks) {
		if (!startsWithNumberedBlock(b.name, "Part", "") || valueOf(b.text, "PlayerPart") != "TRUE")
			continue;
		playerParts.push_back(&b);
		playerWarriors.push_back(findBlock(blocks, "Warrior" + b.name.substr(4)));
		px += numberOf(b.text, "PositionX");
		py += numberOf(b.text, "PositionY");
	}
	if (playerParts.empty())
		return "";
	px /= static_cast<float>(playerParts.size());
	py /= static_cast<float>(playerParts.size());

	bool haveSpot = false;
	float spotX = 0.0f, spotY = 0.0f, best = -1.0f;
	for (const Block& b : blocks) {
		if (!startsWithNumberedBlock(b.name, "Part", "") || valueOf(b.text, "PlayerPart") == "TRUE")
			continue;
		const float x = numberOf(b.text, "PositionX"), y = numberOf(b.text, "PositionY");
		const float d = (x - px) * (x - px) + (y - py) * (y - py);
		if (d > best) {
			best = d;
			spotX = x;
			spotY = y;
			haveSpot = true;
		}
	}
	if (start) {
		spotX = start->enemyX;
		spotY = start->enemyY;
		haveSpot = true;
	}
	const Block* objective = findBlock(blocks, "Team0Objective0");
	const Block* settings = findBlock(blocks, "MissionSettings");
	if (!haveSpot || !objective || !settings)
		return "";

	std::string out = "FITini \n\n";
	char num[32];

	for (const Block& b : blocks) {
		if (isReplacedBlock(b.name))
			continue;
		std::string text = b.text;
		if (b.name == "MissionSettings") {
			setValue(text, "st", "MissionName", quoted(contract.title));
			setValue(text, "b", "MissionNameUseResourceString", "FALSE");
			setValue(text, "st", "Blurb", quoted(contract.blurb));
			setValue(text, "b", "BlurbUseResourceString", "FALSE");
			setValue(text, "st", "Blurb2", quoted(contract.blurb));
			setValue(text, "b", "Blurb2UseResourceString", "FALSE");
			setValue(text, "f", "DropWeightLimit", formatFloat(num, sizeof(num), static_cast<float>(contract.dropWeight)));
			setValue(text, "l", "ResourcePoints", std::to_string(contract.resourcePoints));
			setValue(text, "l", "AdditionalCBills", "0");
			setValue(text, "f", "TimeLimit", "-1.000000");
		}
		if (contract.rain && b.name == "Weather") {
			// as the stock missions that have rain set it
			setValue(text, "ul", "MaxRainDrops", "500");
			setValue(text, "f", "StartingRainLevel", "3.000000");
			setValue(text, "l", "ChanceOfRain", "100");
			setValue(text, "f", "BaseLighteningChance", "0.040000");
		}
		if (start && b.name == "Cameras") {
			// the view opens on the lance, not on the stock mission's start
			setValue(text, "f", "PositionX", formatFloat(num, sizeof(num), start->playerX));
			setValue(text, "f", "PositionY", formatFloat(num, sizeof(num), start->playerY));
		}
		out += "[" + b.name + "]\n" + text + "\n";
	}

	// bystanders only where the start pair has a place for them
	std::vector<MercUnit> others;
	if (start && start->hasNpc) {
		others = contract.garrison;
		others.insert(others.end(), contract.civilians.begin(), contract.civilians.end());
		if (others.size() > 8)
			others.resize(8);
	}

	const long numPlayer = static_cast<long>(playerParts.size());
	const long numEnemy = static_cast<long>(contract.lance.size());
	const long numOther = static_cast<long>(others.size());
	long numCrowd = 0;
	for (const MercCrowd& crowd : contract.crowds)
		numCrowd += static_cast<long>(crowd.units.size());
	const std::string numUnits = std::to_string(numPlayer + numEnemy + numOther + numCrowd);

	// What is asked. A job the contract has no ground for (mercSettleJob sees to
	// it that there is none) is built as an assault.
	MercJob job = contract.job;
	if (!start || (job == MERC_JOB_BOUNTY && contract.mark.empty())
		|| (job == MERC_JOB_DEFEND && (numOther == 0 || contract.garrison.empty()))
		|| (job == MERC_JOB_SWEEP && contract.waypoints.empty())
		|| (job == MERC_JOB_DEMOLITION && contract.target.name.empty()))
		job = MERC_JOB_ASSAULT;
	// Who waits at the bystanders' point: a garrison to link up with (it fights
	// from the start when the job is to defend it), or the civilians' leader.
	const bool linksUp = numOther > 0 && !contract.garrison.empty() && job != MERC_JOB_DEFEND;
	const bool leaderTalks = numOther > 0 && contract.garrison.empty() && !contract.civilianLeader.empty();
	// the objectives a sweep adds come after that one
	const long firstExtraGoal = 1 + ((linksUp || leaderTalks) ? 1 : 0);

	// Raiders come to the fight: at the garrison after a wait, or at the first
	// nav point once the lance has reached any of them.
	std::vector<BrainCell> raid;
	if (job == MERC_JOB_DEFEND) {
		raid = {{kRaidTargetX, start->npcX}, {kRaidTargetY, start->npcY}, {kRaidDelay, MERC_RAID_DELAY},
			{kRaidFirstGoal, -1.0f}, {kRaidLastGoal, -1.0f}};
	} else if (job == MERC_JOB_SWEEP) {
		raid = {{kRaidTargetX, contract.waypoints[0].x}, {kRaidTargetY, contract.waypoints[0].y},
			{kRaidDelay, MERC_SWEEP_DELAY}, {kRaidFirstGoal, static_cast<float>(firstExtraGoal)},
			{kRaidLastGoal, static_cast<float>(firstExtraGoal + static_cast<long>(contract.waypoints.size()) - 1)}};
	}
	out += "[Warriors]\nul NumWarriors = " + numUnits + "\n\n";
	out += "[Parts]\nul NumParts = " + numUnits + "\n\n";

	for (long i = 0; i < numPlayer; i++) {
		const std::string id = std::to_string(i + 1);
		std::string warrior = playerWarriors[static_cast<size_t>(i)] ? playerWarriors[static_cast<size_t>(i)]->text : "";
		if (warrior.empty())
			warrior = "st Profile = \"pmp_bubba\"\nst Brain = \"PBrain\"\nl NumStaticVars = 0\n";
		setValue(warrior, "l", "NumCells", "0");
		std::string part = playerParts[static_cast<size_t>(i)]->text;
		setValue(part, "ul", "Pilot", id);
		if (start) {
			// three rows of four, 128 apart: the survey keeps this much ground clear
			static const float kColumns[] = {-64.0f, 64.0f, -192.0f, 192.0f};
			static const float kRows[] = {0.0f, 128.0f, -128.0f};
			const size_t n = static_cast<size_t>(i) % 12;
			setValue(part, "f", "PositionX", formatFloat(num, sizeof(num), start->playerX + kColumns[n % 4]));
			setValue(part, "f", "PositionY", formatFloat(num, sizeof(num), start->playerY + kRows[n / 4]));
		}
		out += "[Warrior" + id + "]\n" + warrior + "\n[Part" + id + "]\n" + part + "\n";
	}

	// a tight box around the spot: mission starts are on open ground
	static const float kOffsets[][2] = {{0, 0}, {128, 0}, {0, 128}, {128, 128}, {-128, 0}, {0, -128}, {-128, -128}, {-128, 128}};
	const size_t numOffsets = sizeof(kOffsets) / sizeof(kOffsets[0]);
	for (long i = 0; i < numEnemy; i++) {
		const std::string id = std::to_string(numPlayer + i + 1);
		const MercUnit& unit = contract.lance[static_cast<size_t>(i)];
		const float* off = kOffsets[static_cast<size_t>(i) % numOffsets];
		// merc_enemy goes for any enemy within 150 m (750 units); the stock dredattack01
		// only answers fire. The leader with a price on their head is no recruit.
		out += warriorBlock(id, job == MERC_JOB_BOUNTY && i == 0 ? "PMWVeteran" : contract.pilotProfile,
			raid.empty() ? "merc_enemy" : "merc_raider", raid);
		out += "[Part" + id + "]\nul ObjectNumber = " + std::to_string(unit.objectNumber)
			+ "\nul ControlType = 2\nb PlayerPart = FALSE\nc MyIcon = 0\nc TeamID = 1\nc CommanderID = 1\nul Pilot = " + id;
		out += std::string("\nf PositionX = ") + formatFloat(num, sizeof(num), spotX + off[0]);
		out += std::string("\nf PositionY = ") + formatFloat(num, sizeof(num), spotY + off[1]);
		out += "\nf Rotation = 0.000000\nl Active = 1\nl Exists = 1\nf Damage = 0.000000"
			"\nul BaseColor = -5232600\nul HighlightColor1 = -11646908\nul HighlightColor2 = -11646908"
			"\nul SelfRepairBehavior = 1\nul ControlDataType = 1\nst ObjectProfile = \"PM101100\"\nst CSVFile = "
			+ quoted(unit.csvFile) + "\nul VariantNumber = 0\nul SquadNum = " + std::to_string(i + 1)
			+ "\nul NumAlternatives = 0\nul AlternativeStartIndex = 0"
			"\nl[15] IndicesOfAlternatives = -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,\n\n";
	}

	// On the player's team under their own commander, as the stock missions field
	// allies and ambulances: the enemy shoots at them, the player cannot order them,
	// and the job (destroy every unit not on the player's team) does not count them.
	// The garrison is orange and civilians grey, so the two read apart on the map.
	const auto bystander = [&](long index, const MercUnit& unit, float x, float y,
		const std::string& brain, const char* colour) {
		const std::string id = std::to_string(numPlayer + numEnemy + index + 1);
		out += warriorBlock(id, "PMWGreen", brain);
		out += "[Part" + id + "]\nul ObjectNumber = " + std::to_string(unit.objectNumber)
			+ "\nul ControlType = 2\nb PlayerPart = FALSE\nc MyIcon = 0\nc TeamID = 0\nc CommanderID = 2\nul Pilot = " + id;
		out += std::string("\nf PositionX = ") + formatFloat(num, sizeof(num), x);
		out += std::string("\nf PositionY = ") + formatFloat(num, sizeof(num), y);
		out += std::string("\nf Rotation = 0.000000\nl Active = 1\nl Exists = 1\nf Damage = 0.000000"
			"\nul BaseColor = ") + colour + "\nul HighlightColor1 = -1\nul HighlightColor2 = -1"
			"\nul SelfRepairBehavior = 1\nul ControlDataType = " + (unit.vehicle ? "2" : "1")
			+ "\nst ObjectProfile = " + (unit.vehicle ? "\"pv20500\"" : "\"PM101100\"") + "\nst CSVFile = "
			+ quoted(unit.csvFile) + "\nul VariantNumber = 0\nul SquadNum = " + std::to_string(numEnemy + index + 1)
			+ "\nul NumAlternatives = 0\nul AlternativeStartIndex = 0"
			"\nl[15] IndicesOfAlternatives = -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,\n\n";
	};
	static const char* const kGarrisonColour = "-2790912";
	static const char* const kCivilianColour = "-3618616";
	// groups are read in order until one is missing: the bystanders, then each crowd
	std::string groups;
	long group = 0;
	const auto addGroup = [&](long firstIndex, long size) {
		groups += "[Commander2Group:" + std::to_string(group++) + "]\nl[12] Mates = "
			+ matesLine(numPlayer + numEnemy + firstIndex + 1, size) + "\n\n";
	};
	if (numOther)
		addGroup(0, numOther);
	for (long i = 0; i < numOther; i++) {
		const float* off = kOffsets[static_cast<size_t>(i) % numOffsets];
		// the garrison engages what its side has found; civilians have no weapons to use
		const bool armed = static_cast<size_t>(i) < contract.garrison.size();
		// merc_garrison waits for the link-up; a garrison under attack fights as the enemy does
		bystander(i, others[static_cast<size_t>(i)], start->npcX + off[0], start->npcY + off[1],
			!armed ? "dredattack01" : linksUp ? "merc_garrison" : "merc_enemy",
			armed ? kGarrisonColour : kCivilianColour);
	}
	long next = numOther;
	for (const MercCrowd& crowd : contract.crowds) {
		if (crowd.units.empty())
			continue;
		addGroup(next, static_cast<long>(crowd.units.size()));
		for (size_t i = 0; i < crowd.units.size(); i++) {
			const float* off = kOffsets[i % numOffsets];
			bystander(next++, crowd.units[i].unit, crowd.x + off[0], crowd.y + off[1], crowd.units[i].brain, kCivilianColour);
		}
	}

	out += "[Commander0Group:0]\nl[12] Mates = " + matesLine(1, numPlayer) + "\n\n";
	out += "[Commander1Group:0]\nl[12] Mates = " + matesLine(numPlayer + 1, numEnemy) + "\n\n";
	out += groups;

	// conditions, as the lines after the species of a condition block
	const auto position = [&](float x, float y) {
		std::string text = std::string("f PositionX = ") + formatFloat(num, sizeof(num), x);
		return text + "\nf PositionY = " + formatFloat(num, sizeof(num), y) + "\n";
	};
	struct Condition {
		int species;
		const char* name;
		std::string text;
	};
	const Condition destroyAll = {0, "DestroyAllEnemyUnits", ""};
	// The engine finds the unit by where it starts. "Destroy" also counts a unit
	// on the player's team (as captured), so the loss of a friend is "dead or fled".
	const auto destroyUnit = [&](float x, float y) {
		return Condition{3, "DestroySpecificEnemyUnit", position(x, y) + "ul Commander = 1\n"};
	};
	const auto lostUnit = [&](float x, float y) {
		return Condition{13, "DeadOrFledSpecificEnemyUnit", position(x, y) + "ul Commander = 2\n"};
	};
	const auto reachArea = [&](float x, float y, float radius) {
		std::string text = std::string("f TargetCenterX = ") + formatFloat(num, sizeof(num), x);
		text += std::string("\nf TargetCenterY = ") + formatFloat(num, sizeof(num), y);
		return Condition{18, "MoveAnyUnitToArea", text + "\nf TargetRadius = " + formatFloat(num, sizeof(num), radius) + "\n"};
	};
	const auto conditionBlocks = [](const std::string& objectiveName, const std::vector<Condition>& list, bool failure) {
		const std::string kind = failure ? "FailureCondition" : "Condition";
		std::string text;
		for (size_t i = 0; i < list.size(); i++)
			text += "[" + objectiveName + kind + std::to_string(i) + "]\nul " + kind + "Species = "
				+ std::to_string(list[i].species) + "\nst " + kind + "SpeciesString = " + quoted(list[i].name)
				+ "\n" + list[i].text + "\n";
		return text;
	};

	// The job itself: the first objective, the only one the mission needs.
	std::string jobTitle = contract.title;
	std::vector<Condition> jobConditions = {destroyAll};
	std::vector<Condition> jobFailures;
	float markerX = spotX, markerY = spotY;
	bool marker = true;
	switch (job) {
		case MERC_JOB_BOUNTY:
			// the leader is the first of the lance, on the spot itself
			jobTitle = "Kill " + contract.mark;
			jobConditions = {destroyUnit(spotX, spotY)};
			break;
		case MERC_JOB_DEFEND: {
			// lost when the last of the garrison is: a failure needs every one of its conditions
			jobTitle = "Destroy the raiders before the garrison falls";
			const long numGarrison = std::min(numOther, static_cast<long>(contract.garrison.size()));
			for (long i = 0; i < numGarrison; i++) {
				const float* off = kOffsets[static_cast<size_t>(i) % numOffsets];
				jobFailures.push_back(lostUnit(start->npcX + off[0], start->npcY + off[1]));
			}
			markerX = start->npcX;
			markerY = start->npcY;
			break;
		}
		case MERC_JOB_SWEEP:
			// nobody knows where the raiders are
			jobTitle = "Destroy the raiders";
			marker = false;
			break;
		case MERC_JOB_DEMOLITION: {
			std::string text = position(contract.target.x, contract.target.y);
			text += "ul CellX = " + std::to_string(contract.target.row) + "\nul CellY = " + std::to_string(contract.target.col)
				+ "\nul Commander = " + std::to_string(contract.target.team) + "\n";
			jobConditions = {Condition{4, "DestroySpecificStructure", text}};
			markerX = contract.target.x;
			markerY = contract.target.y;
			break;
		}
		default:
			break;
	}

	std::string objectiveText = objective->text;
	setValue(objectiveText, "st", "Title", quoted(jobTitle));
	setValue(objectiveText, "b", "TitleUseResourceString", "FALSE");
	setValue(objectiveText, "st", "Description", quoted(jobTitle));
	setValue(objectiveText, "b", "DescriptionUseResourceString", "FALSE");
	setValue(objectiveText, "ul", "ResourcePoints", std::to_string(contract.pay));
	// primary and open from the start, whatever the source's was
	setValue(objectiveText, "ul", "Priority", "1");
	setValue(objectiveText, "b", "PreviousPrimaryObjectiveMustBeComplete", "FALSE");
	setValue(objectiveText, "b", "AllPreviousPrimaryObjectivesMustBeComplete", "FALSE");
	setValue(objectiveText, "b", "HiddenTrigger", "FALSE");
	setValue(objectiveText, "b", "ActivateOnFlag", "FALSE");
	setValue(objectiveText, "b", "ResetStatusOnFlag", "FALSE");
	setValue(objectiveText, "b", "DisplayMarker", marker ? "TRUE" : "FALSE");
	setValue(objectiveText, "f", "MarkerX", formatFloat(num, sizeof(num), markerX));
	setValue(objectiveText, "f", "MarkerY", formatFloat(num, sizeof(num), markerY));
	setValue(objectiveText, "ul", "NumConditions", std::to_string(jobConditions.size()));
	setValue(objectiveText, "ul", "NumActions", "0");
	setValue(objectiveText, "ul", "NumFailureConditions", std::to_string(jobFailures.size()));
	setValue(objectiveText, "ul", "NumFailureActions", "0");

	// The objectives after the first. The garrison waits for the first of them
	// (its brain, merc_garrison, watches objective 1): left to itself it attacks
	// at once and is gone before the player arrives. Then what the job adds, and
	// last the hidden ones: someone there speaks when the lance comes by.
	struct Goal {
		std::string title;			// "" for a hidden one
		std::string description;
		std::string message;		// said when it is done, "" for nothing
		float x;
		float y;
		long reward;
		long priority;
		Condition condition;
		bool marker;				// a number (primary) or letter on the map
		bool last;					// open only once every primary objective before it is done
	};
	std::vector<Goal> goals;
	if (linksUp) {
		const bool named = !contract.garrisonCommander.empty();
		goals.push_back({"Link up with " + (named ? contract.garrisonCommander : std::string("the garrison")),
			"Reach the garrison and it will join your attack.",
			(named ? contract.garrisonCommander : std::string("Garrison"))
				+ ": Good to see friendly armour. We are with you: lead on.",
			start->npcX, start->npcY, contract.pay / 10, 2, reachArea(start->npcX, start->npcY, MERC_LINKUP_RADIUS), true, false});
	} else if (leaderTalks) {
		goals.push_back({"", "", contract.civilianLeader
				+ ": Keep the shooting away from my people and we will stay out of your way.",
			start->npcX, start->npcY, 0, 2, reachArea(start->npcX, start->npcY, MERC_TALK_RADIUS), true, false});
	}
	if (job == MERC_JOB_SWEEP) {
		static const char* const kNavNames[] = {"Alpha", "Beta", "Gamma", "Delta"};
		for (size_t i = 0; i < contract.waypoints.size(); i++) {
			const MercSpot& w = contract.waypoints[i];
			const std::string name = std::string("Nav ") + kNavNames[i % (sizeof(kNavNames) / sizeof(kNavNames[0]))];
			goals.push_back({"Sweep " + name, "Bring a unit to " + name + ".", "", w.x, w.y, 0, 1,
				reachArea(w.x, w.y, MERC_TALK_RADIUS), true, false});
		}
	} else if ((job == MERC_JOB_BOUNTY && numEnemy > 1) || job == MERC_JOB_DEMOLITION) {
		// The lance of a bounty stands where the job's own marker is; the
		// defenders of a building stand apart from it, so they get one.
		const bool bounty = job == MERC_JOB_BOUNTY;
		goals.push_back({bounty ? "Bonus: destroy the escorts" : "Bonus: destroy the defenders",
			"Destroy every enemy unit before you leave.", "", spotX, spotY, contract.pay / 4, 2, destroyAll,
			!bounty, false});
	}
	for (const MercCrowd& crowd : contract.crowds) {
		if (!crowd.units.empty() && !crowd.voice.name.empty())
			goals.push_back({"", "", crowd.voice.name + ": " + crowd.voice.line, crowd.x, crowd.y, 0, 2,
				reachArea(crowd.x, crowd.y, MERC_TALK_RADIUS), true, false});
	}
	// Last, the way home, as the stock missions end: the job done, the lance
	// walks back to where it was dropped, with the map its own until then.
	const float homeX = start ? start->playerX : px, homeY = start ? start->playerY : py;
	goals.push_back({"Return to the drop zone", "Bring a unit back to where the lance was dropped.", "",
		homeX, homeY, 0, 1, reachArea(homeX, homeY, MERC_DUSTOFF_RADIUS), true, true});

	out += "[Team0Objectives]\nul NumObjectives = " + std::to_string(1 + goals.size()) + "\n\n";
	out += "[Team0Objective0]\n" + objectiveText + "\n";
	out += conditionBlocks("Team0Objective0", jobConditions, false);
	out += conditionBlocks("Team0Objective0", jobFailures, true);
	for (size_t i = 0; i < goals.size(); i++) {
		const Goal& g = goals[i];
		const bool hidden = g.title.empty();
		const std::string name = "Team0Objective" + std::to_string(i + 1);
		const std::string x = formatFloat(num, sizeof(num), g.x);
		const std::string y = formatFloat(num, sizeof(num), g.y);
		out += "[" + name + "]\nst Title = " + quoted(hidden ? g.message : g.title) + "\nb TitleUseResourceString = FALSE"
			"\nst Description = " + quoted(g.description) + "\nb DescriptionUseResourceString = FALSE"
			"\nul Priority = " + std::to_string(g.priority) + "\nul ResourcePoints = " + std::to_string(g.reward)
			+ "\nb PreviousPrimaryObjectiveMustBeComplete = FALSE\nb AllPreviousPrimaryObjectivesMustBeComplete = "
			+ (g.last ? "TRUE" : "FALSE") + "\nb DisplayMarker = " + (g.marker ? "TRUE" : "FALSE") + "\nf MarkerX = " + x + "\nf MarkerY = " + y
			+ "\nb HiddenTrigger = " + (hidden ? "TRUE" : "FALSE") + "\nb ActivateOnFlag = FALSE\nst ActivateFlagID = \"0\""
			"\nb ResetStatusOnFlag = FALSE\nst ResetStatusFlagID = \"\""
			"\nul NumConditions = 1\nul NumActions = " + (g.message.empty() ? "0" : "1")
			+ "\nul NumFailureConditions = 0\nul NumFailureActions = 0"
			"\nst ObjectiveModel = \"\"\nl ModelType = 0\nl BaseColor = -1\nl HighlightColor = -1\nl HighlightColor2 = -1"
			"\nul ModelID Version = 2\nl ModelID = -1\nf ModelScale = 1.000000\n\n";
		out += conditionBlocks(name, {g.condition}, false);
		if (!g.message.empty())
			out += "[" + name + "Action0]\nul ActionSpecies = 2\nst ActionSpeciesString = \"DisplayTextMessage\""
				"\nst Message = " + quoted(g.message) + "\n\n";
	}
	for (int team = 1; team < 8; team++)
		out += "[Team" + std::to_string(team) + "Objectives]\nul NumObjectives = 0\n\n";

	out += "[Script]\nst ScenarioScript = \"mc2_gencon\"\n\nFITend \n";
	return out;
}
