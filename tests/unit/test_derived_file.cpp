// tests/unit/test_derived_file.cpp: a shape's .ase or the .tgl made from it,
// across mod layers (mclib/derived_file.h), and where the .tgl is saved.

#include "doctest.h"

#include "derived_file.h"
#include "mod_scratch.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using mod_scratch::runHasMods;
using mod_scratch::Scratch;
using mod_scratch::useMod;

namespace
{

const fs::path kBase = "derivtest";
const fs::path kLow = fs::path("mods") / "derivlow" / kBase;
const fs::path kOther = fs::path("mods") / "derivother" / kBase;
const fs::path kTop = fs::path("mods") / "derivtop" / kBase;

const std::vector<std::string> kMods = { "derivtop", "derivlow", "derivother" };

void touch(const fs::path& path, int hoursOld)
{
	mod_scratch::write(path, "x", hoursOld);
}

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

} // namespace

TEST_SUITE("DerivedFile")
{

TEST_CASE("in one folder the newer file is used")
{
	if (runHasMods())
		return;
	const Scratch scratch(kBase, kMods);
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
	if (runHasMods())
		return;
	const Scratch scratch(kBase, kMods);
	touch(kBase / "source.tgl", 1);
	touch(kLow / "source.ase", 9);      // a mod's old source over a newer stock binary
	touch(kBase / "binary.ase", 1);
	touch(kLow / "binary.tgl", 9);      // a mod's old binary over a newer stock source
	touch(kLow / "both.ase", 1);
	touch(kTop / "both.tgl", 9);        // the same between two mods
	touch(kLow / "edited.ase", 1);
	touch(kLow / "edited.tgl", 2);      // within the mod, by time
	useMod("derivtop", "derivlow");
	CHECK(needsMaking("source"));
	CHECK_FALSE(needsMaking("binary"));
	CHECK_FALSE(needsMaking("both"));
	CHECK(needsMaking("edited"));
}

TEST_CASE("a binary saved from a dependency's source stays with that dependency")
{
	if (runHasMods())
		return;
	const Scratch scratch(kBase, kMods);
	touch(kBase / "tank.tgl", 1);
	touch(kLow / "tank.ase", 8);
	touch(kOther / "tank.ase", 9);
	useMod("derivtop", "derivlow");
	CHECK(load("tank"));
	CHECK(fs::exists(kLow / "tank.tgl"));
	CHECK_FALSE(fs::exists(kTop / "tank.tgl"));
	CHECK_FALSE(load("tank"));          // warm

	// another dependency under the same mod: its own source, not the last one's
	useMod("derivtop", "derivother");
	CHECK(load("tank"));
	CHECK(fs::exists(kOther / "tank.tgl"));
	CHECK_FALSE(load("tank"));

	// and back, and the source edited
	useMod("derivtop", "derivlow");
	CHECK_FALSE(load("tank"));
	fs::last_write_time(kLow / "tank.ase", fs::file_time_type::clock::now() + std::chrono::hours(1));
	CHECK(needsMaking("tank"));
}

TEST_CASE("a binary saved from the game's own source goes to the game folder")
{
	if (runHasMods())
		return;
	const Scratch scratch(kBase, kMods);
	touch(kBase / "hut.ase", 1);
	CHECK(gos_CachePathBeside("derivtest/hut.tgl", "derivtest/hut.ase") == "derivtest/hut.tgl");
	useMod("derivtop", "derivlow");
	CHECK(gos_CachePathBeside("derivtest/hut.tgl", "derivtest/hut.ase") == "derivtest/hut.tgl");
}

} // TEST_SUITE("DerivedFile")
