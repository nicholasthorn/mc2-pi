// tests/unit/test_mods_active.cpp: gos_mods.h on mod folders that are there. The
// rules alone are in test_mod_layers.cpp.

#include "gos_mods.h"
#include "mod_scratch.h"

#include <string>
#include <vector>

TEST_SUITE("ModsActive")
{

TEST_CASE("a game's layers, whichever game runs, for the picker's campaign list")
{
	if (mod_scratch::runHasMods())
		return;
	const mod_scratch::Scratch scratch("mlscratch", { "mltest", "mlcore" });
	std::filesystem::create_directories("mods/mlcore");
	// mlgone is not there: it is left out
	mod_scratch::write("mods/mltest/mod.json", "{\"id\": \"mltest\", \"dependencies\": [\"mlgone\", \"mlcore\"]}");

	char prog[] = "mc2";
	char* noMods[] = { prog };
	REQUIRE(gos_ModsInit(1, noMods));
	CHECK(gos_ModLayersOf("mltest") == std::vector<std::string>{ "mltest", "mlcore" });
	CHECK(gos_ModLayersOf("mlcore") == std::vector<std::string>{ "mlcore" });
	CHECK(gos_ModLayersOf("").empty());
	CHECK(gos_ModLayersOf("../x").empty());
	CHECK(std::string(gos_ActiveModId()).empty());	// asking changes nothing
}

} // TEST_SUITE("ModsActive")
