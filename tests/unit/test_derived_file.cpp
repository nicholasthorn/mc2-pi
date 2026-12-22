// tests/unit/test_derived_file.cpp: a shape's .ase or the .tgl made from it,
// across mod layers (mclib/derived_file.h), and where the .tgl is saved.

#include "doctest.h"

#include "derived_file.h"
#include "gos_mods.h"
#include "Gates/gate.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace
{

const fs::path kBase = "derivtest";
const fs::path kLow = fs::path("mods") / "derivlow" / kBase;
const fs::path kOther = fs::path("mods") / "derivother" / kBase;
const fs::path kTop = fs::path("mods") / "derivtop" / kBase;

// a file written that many hours ago
void touch(const fs::path& path, int hoursOld)
{
	fs::create_directories(path.parent_path());
	std::ofstream(path) << "x";
	fs::last_write_time(path, fs::file_time_type::clock::now() - std::chrono::hours(hoursOld));
}

void useMod(const char* dependency)
{
	fs::create_directories("mods/derivtop");
	std::ofstream("mods/derivtop/mod.json") << "{\"id\": \"derivtop\", \"dependencies\": [\"" << dependency << "\"]}";
	char prog[] = "mc2", flag[] = "-mod", id[] = "derivtop";
	char* argv[] = { prog, flag, id };
	REQUIRE(gos_ModsInit(3, argv));
}

// scratch files, removed however the test ends, and no mod left active
struct Scratch
{
	~Scratch()
	{
		char prog[] = "mc2";
		char* argv[] = { prog };
		gos_ModsInit(1, argv);
		std::error_code ec;
		fs::remove_all(kBase, ec);
		for (const fs::path& mod : { kLow, kOther, kTop })
			fs::remove_all(mod.parent_path(), ec);
		fs::remove("mods", ec);     // only when empty
	}
};

bool needsMaking(const std::string& name)
{
	return derivedNeedsMaking("derivtest/" + name + ".ase", "derivtest/" + name + ".tgl");
}

// as the shape loader does: make the .tgl when it needs making, and save it
bool load(const std::string& name)
{
	if (!needsMaking(name))
		return false;
	touch(gos_CachePathBeside("derivtest/" + name + ".tgl", "derivtest/" + name + ".ase"), 0);
	return true;
}

bool ownMods()
{
	return mc2::gate::isSet<"MC2_ACTIVE_MOD">() || mc2::gate::isSet<"MC2_MOD_DEPS">();
}

} // namespace

TEST_SUITE("DerivedFile")
{

TEST_CASE("in one folder the newer file is used")
{
	if (ownMods())
		return;     // the run's own mods would be read instead
	Scratch scratch;
	touch(kBase / "edited.ase", 1);
	touch(kBase / "edited.tgl", 2);
	touch(kBase / "made.ase", 2);
	touch(kBase / "made.tgl", 1);
	touch(kBase / "source.ase", 1);
	touch(kBase / "binary.tgl", 1);
	CHECK(needsMaking("edited"));
	CHECK_FALSE(needsMaking("made"));
	CHECK(needsMaking("source"));
	CHECK_FALSE(needsMaking("binary"));
	CHECK_FALSE(needsMaking("missing"));
}

TEST_CASE("the higher layer's file is used, whichever is newer")
{
	if (ownMods())
		return;
	Scratch scratch;
	touch(kBase / "source.tgl", 1);
	touch(kLow / "source.ase", 9);      // a mod's old source over a newer stock binary
	touch(kBase / "binary.ase", 1);
	touch(kLow / "binary.tgl", 9);      // a mod's old binary over a newer stock source
	touch(kLow / "both.ase", 1);
	touch(kTop / "both.tgl", 9);        // the same between two mods
	touch(kLow / "edited.ase", 1);
	touch(kLow / "edited.tgl", 2);      // within the mod, by time
	useMod("derivlow");
	CHECK(needsMaking("source"));
	CHECK_FALSE(needsMaking("binary"));
	CHECK_FALSE(needsMaking("both"));
	CHECK(needsMaking("edited"));
}

TEST_CASE("a binary saved from a dependency's source stays with that dependency")
{
	if (ownMods())
		return;
	Scratch scratch;
	touch(kBase / "tank.tgl", 1);
	touch(kLow / "tank.ase", 8);
	touch(kOther / "tank.ase", 9);
	useMod("derivlow");
	CHECK(load("tank"));
	CHECK(fs::exists(kLow / "tank.tgl"));
	CHECK_FALSE(fs::exists(kTop / "tank.tgl"));
	CHECK_FALSE(load("tank"));          // warm

	// another dependency under the same mod: its own source, not the last one's
	useMod("derivother");
	CHECK(load("tank"));
	CHECK(fs::exists(kOther / "tank.tgl"));
	CHECK_FALSE(load("tank"));

	// and back, and the source edited
	useMod("derivlow");
	CHECK_FALSE(load("tank"));
	fs::last_write_time(kLow / "tank.ase", fs::file_time_type::clock::now() + std::chrono::hours(1));
	CHECK(needsMaking("tank"));
}

TEST_CASE("a binary saved from the game's own source goes to the game folder")
{
	if (ownMods())
		return;
	Scratch scratch;
	touch(kBase / "hut.ase", 1);
	CHECK(gos_CachePathBeside("derivtest/hut.tgl", "derivtest/hut.ase") == "derivtest/hut.tgl");
	useMod("derivlow");
	CHECK(gos_CachePathBeside("derivtest/hut.tgl", "derivtest/hut.ase") == "derivtest/hut.tgl");
}

} // TEST_SUITE("DerivedFile")
