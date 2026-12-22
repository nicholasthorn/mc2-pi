// tests/unit/test_logistics_files.cpp: which files the mech bay buys from, and
// in what order (code/logistics_files.h). Players in a network game must agree
// on them, so the order is pinned.

#include "doctest.h"

#include "csvfile.h"
#include "logistics_files.h"
#include "mod_scratch.h"
#include "paths.h"

#include <cstring>
#include <string>
#include <vector>

using mod_scratch::Scratch;
using mod_scratch::write;
using Names = std::vector<std::string>;

namespace
{

const std::string kFolder = "logisticsfiles/";

// a header, then name, group and kind in the columns the game reads
const char* const kInventory =
	"Name,Group,x,Kind,FitID\r\n"
	"Bushwacker,1,x,MECH,10\r\n"
	"Harasser,2,x,VEHICLE,11\r\n"
	"ATLAS,1,x,mech,12\r\n"
	"Wall,3,x,BUILDING,13\r\n"
	"Bushwacker,1,x,MECH,14\r\n";

} // namespace

TEST_SUITE("LogisticsFiles")
{

TEST_CASE("a pilot list's names: in order, to its first empty line")
{
	const Scratch scratch(kFolder, {});
	write(kFolder + "pilots.csv", "Worm\r\nhitman\r\nWorm\r\n\r\nafter\r\n");
	CHECK(mc2::pilotNames(kFolder + "pilots.csv") == Names{ "Worm", "hitman", "Worm" });
	write(kFolder + "noend.csv", "Worm\nhitman");
	CHECK(mc2::pilotNames(kFolder + "noend.csv") == Names{ "Worm", "hitman" });
	write(kFolder + "empty.csv", "");
	CHECK(mc2::pilotNames(kFolder + "empty.csv").empty());
	CHECK(mc2::pilotNames(kFolder + "missing.csv").empty());
}

TEST_CASE("an inventory's mech sheets: mechs only, lower case")
{
	const Scratch scratch(kFolder, {});
	write(kFolder + "buildings.csv", kInventory);
	CSVFile inventory;
	REQUIRE(inventory.open((kFolder + "buildings.csv").c_str()) == NO_ERR);
	const std::string objects = objectPath;
	CHECK(mc2::mechSheetPath(inventory, 1).empty());	// the headings: rows count from the first line
	CHECK(mc2::mechSheetPath(inventory, 2) == objects + "bushwacker.csv");
	CHECK(mc2::mechSheetPath(inventory, 3).empty());
	CHECK(mc2::mechSheetPath(inventory, 4) == objects + "atlas.csv");
	CHECK(mc2::mechSheetPath(inventory, 99).empty());
	inventory.close();
}

TEST_CASE("the whole list keeps the order the lobby's hash has always used")
{
	const Scratch scratch(kFolder, {});
	const std::string parts = kFolder + "compbas.csv", pilots = kFolder + "pilots.csv", inventory = kFolder + "buildings.csv";
	write(pilots, "Worm\r\nhitman\r\n");
	write(inventory, kInventory);
	const std::string objects = objectPath, warriors = warriorPath;
	CHECK(mc2::logisticsFiles(parts, pilots, inventory) ==
	      Names{ parts, pilots, warriors + "Worm.fit", warriors + "hitman.fit", inventory,
	             objects + "bushwacker.csv", objects + "atlas.csv", objects + "bushwacker.csv" });
	// without the lists, still the three: a missing file is a difference too
	CHECK(mc2::logisticsFiles("a.csv", "b.csv", "c.csv") == Names{ "a.csv", "b.csv", "c.csv" });
}

} // TEST_SUITE("LogisticsFiles")
