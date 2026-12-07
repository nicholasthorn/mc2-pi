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
	if (!world.maps.empty())
		c.map = world.maps[rng.pick(world.maps.size())];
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
			c.blurb += world.garrisonCommander.empty()
				? " The local garrison is still holding nearby: link up and it will fight beside you."
				: " " + world.garrisonCommander + " is still holding nearby with the local garrison: link up and they will fight beside you.";
		}
		if ((kind == 2 || kind == 3) && !world.civilians.empty()) {
			const size_t count = 2 + others.pick(3);
			for (size_t i = 0; i < count; i++)
				c.civilians.push_back(world.civilians[others.pick(world.civilians.size())]);
			c.civilianLeader = world.civilianLeader;
			c.blurb += " Civilian vehicles are caught in the area.";
		}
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
	if (!world.maps.empty())
		c.map = world.maps[rng.pick(world.maps.size())];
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

// A pilot with the three cells the stock missions give dredattack01, which the
// brains used here (all from the same guard brain) read the same way.
static std::string warriorBlock(const std::string& id, const std::string& profile, const std::string& brain)
{
	return "[Warrior" + id + "]\nst Profile = " + quoted(profile) + "\nst Brain = " + quoted(brain)
		+ "\nl NumCells = 3\nl NumStaticVars = 0\n\n"
		"[Warrior" + id + "Cell0]\nl Cell = 2\nl MemType = 1\nf Value = 150.000000\n\n"
		"[Warrior" + id + "Cell1]\nl Cell = 9\nl MemType = 0\nf Value = 0.000000\n\n"
		"[Warrior" + id + "Cell2]\nl Cell = 28\nl MemType = 0\nf Value = 0.000000\n\n";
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
		// only answers fire
		out += warriorBlock(id, contract.pilotProfile, "merc_enemy");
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
		bystander(i, others[static_cast<size_t>(i)], start->npcX + off[0], start->npcY + off[1],
			armed ? "merc_garrison" : "dredattack01", armed ? kGarrisonColour : kCivilianColour);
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

	std::string objectiveText = objective->text;
	setValue(objectiveText, "st", "Title", quoted(contract.title));
	setValue(objectiveText, "b", "TitleUseResourceString", "FALSE");
	setValue(objectiveText, "st", "Description", quoted(contract.title));
	setValue(objectiveText, "b", "DescriptionUseResourceString", "FALSE");
	setValue(objectiveText, "ul", "ResourcePoints", std::to_string(contract.pay));
	// the only objective, so primary and open from the start, whatever the source's was
	setValue(objectiveText, "ul", "Priority", "1");
	setValue(objectiveText, "b", "PreviousPrimaryObjectiveMustBeComplete", "FALSE");
	setValue(objectiveText, "b", "AllPreviousPrimaryObjectivesMustBeComplete", "FALSE");
	setValue(objectiveText, "b", "HiddenTrigger", "FALSE");
	setValue(objectiveText, "b", "ActivateOnFlag", "FALSE");
	setValue(objectiveText, "b", "ResetStatusOnFlag", "FALSE");
	setValue(objectiveText, "b", "DisplayMarker", "TRUE");
	setValue(objectiveText, "f", "MarkerX", formatFloat(num, sizeof(num), spotX));
	setValue(objectiveText, "f", "MarkerY", formatFloat(num, sizeof(num), spotY));
	setValue(objectiveText, "ul", "NumConditions", "1");
	setValue(objectiveText, "ul", "NumActions", "0");
	setValue(objectiveText, "ul", "NumFailureConditions", "0");
	setValue(objectiveText, "ul", "NumFailureActions", "0");

	// Objectives after the first are places the lance can walk to. The garrison
	// waits for the first of them (its brain, merc_garrison, watches objective
	// 1): left to itself it attacks at once and is gone before the player
	// arrives. The rest are hidden: someone there speaks when the lance comes by.
	struct Reach {
		std::string title;			// "" for a hidden one
		std::string description;
		std::string message;
		float x;
		float y;
		float radius;
		long reward;
	};
	std::vector<Reach> reaches;
	if (numOther > 0 && !contract.garrison.empty()) {
		const bool named = !contract.garrisonCommander.empty();
		reaches.push_back({"Link up with " + (named ? contract.garrisonCommander : std::string("the garrison")),
			"Reach the garrison and it will join your attack.",
			(named ? contract.garrisonCommander : std::string("Garrison"))
				+ ": Good to see friendly armour. We are with you: lead on.",
			start->npcX, start->npcY, MERC_LINKUP_RADIUS, contract.pay / 10});
	} else if (numOther > 0 && !contract.civilianLeader.empty()) {
		reaches.push_back({"", "", contract.civilianLeader
				+ ": Keep the shooting away from my people and we will stay out of your way.",
			start->npcX, start->npcY, MERC_TALK_RADIUS, 0});
	}
	for (const MercCrowd& crowd : contract.crowds) {
		if (!crowd.units.empty() && !crowd.voice.name.empty())
			reaches.push_back({"", "", crowd.voice.name + ": " + crowd.voice.line, crowd.x, crowd.y, MERC_TALK_RADIUS, 0});
	}

	out += "[Team0Objectives]\nul NumObjectives = " + std::to_string(1 + reaches.size()) + "\n\n";
	out += "[Team0Objective0]\n" + objectiveText + "\n";
	out += "[Team0Objective0Condition0]\nul ConditionSpecies = 0\nst ConditionSpeciesString = \"DestroyAllEnemyUnits\"\n\n";
	for (size_t i = 0; i < reaches.size(); i++) {
		const Reach& r = reaches[i];
		const bool hidden = r.title.empty();
		const std::string name = "Team0Objective" + std::to_string(i + 1);
		const std::string x = formatFloat(num, sizeof(num), r.x);
		const std::string y = formatFloat(num, sizeof(num), r.y);
		out += "[" + name + "]\nst Title = " + quoted(hidden ? r.message : r.title) + "\nb TitleUseResourceString = FALSE"
			"\nst Description = " + quoted(r.description) + "\nb DescriptionUseResourceString = FALSE"
			"\nul Priority = 2\nul ResourcePoints = " + std::to_string(r.reward)
			+ "\nb PreviousPrimaryObjectiveMustBeComplete = FALSE\nb AllPreviousPrimaryObjectivesMustBeComplete = FALSE"
			"\nb DisplayMarker = " + (hidden ? "FALSE" : "TRUE") + "\nf MarkerX = " + x + "\nf MarkerY = " + y
			+ "\nb HiddenTrigger = " + (hidden ? "TRUE" : "FALSE") + "\nb ActivateOnFlag = FALSE\nst ActivateFlagID = \"0\""
			"\nb ResetStatusOnFlag = FALSE\nst ResetStatusFlagID = \"\""
			"\nul NumConditions = 1\nul NumActions = 1\nul NumFailureConditions = 0\nul NumFailureActions = 0"
			"\nst ObjectiveModel = \"\"\nl ModelType = 0\nl BaseColor = -1\nl HighlightColor = -1\nl HighlightColor2 = -1"
			"\nul ModelID Version = 2\nl ModelID = -1\nf ModelScale = 1.000000\n\n";
		out += "[" + name + "Condition0]\nul ConditionSpecies = 18\nst ConditionSpeciesString = \"MoveAnyUnitToArea\""
			"\nf TargetCenterX = " + x + "\nf TargetCenterY = " + y
			+ "\nf TargetRadius = " + formatFloat(num, sizeof(num), r.radius) + "\n\n";
		out += "[" + name + "Action0]\nul ActionSpecies = 2\nst ActionSpeciesString = \"DisplayTextMessage\""
			"\nst Message = " + quoted(r.message) + "\n\n";
	}
	for (int team = 1; team < 8; team++)
		out += "[Team" + std::to_string(team) + "Objectives]\nul NumObjectives = 0\n\n";

	out += "[Script]\nst ScenarioScript = \"mc2_gencon\"\n\nFITend \n";
	return out;
}
