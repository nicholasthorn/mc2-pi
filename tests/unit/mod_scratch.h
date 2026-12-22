// tests/unit/mod_scratch.h: scratch files and mods for tests of what the mod
// layers give (gos_mods.h). Made in the working directory, removed however the
// test ends.

#ifndef MOD_SCRATCH_H
#define MOD_SCRATCH_H

#include "doctest.h"

#include "gos_mods.h"
#include "Gates/gate.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mod_scratch
{

// The run's own mods would be read instead of the test's: skip it.
inline bool runHasMods()
{
	return mc2::gate::isSet<"MC2_ACTIVE_MOD">() || mc2::gate::isSet<"MC2_MOD_DEPS">();
}

// a file with that text, written that many hours ago
inline void write(const std::filesystem::path& path, std::string_view text = "x", int hoursOld = 0)
{
	namespace fs = std::filesystem;
	fs::create_directories(path.parent_path());
	std::ofstream(path, std::ios::binary) << text;	// as given: Windows would make \r\n of each \n
	if (hoursOld != 0)
		fs::last_write_time(path, fs::file_time_type::clock::now() - std::chrono::hours(hoursOld));
}

// make id the active mod, over one dependency if given
inline void useMod(std::string id, const std::string& dependency = std::string())
{
	write(std::filesystem::path("mods") / id / "mod.json",
	      "{\"id\": \"" + id + "\", \"dependencies\": [" + (dependency.empty() ? dependency : "\"" + dependency + "\"") + "]}");
	char prog[] = "mc2", flag[] = "-mod";
	char* argv[] = { prog, flag, id.data() };
	REQUIRE(gos_ModsInit(3, argv));
}

// the game without mods
inline void useNoMod()
{
	char prog[] = "mc2";
	char* argv[] = { prog };
	gos_ModsInit(1, argv);
}

// removes a folder of the game folder and these mods, and leaves no mod active
class Scratch
{
public:
	Scratch(std::filesystem::path folder, std::vector<std::string> mods) : folder_(std::move(folder)), mods_(std::move(mods)) {}
	~Scratch()
	{
		namespace fs = std::filesystem;
		useNoMod();
		std::error_code ec;
		fs::remove_all(folder_, ec);
		for (const std::string& mod : mods_)
			fs::remove_all(fs::path("mods") / mod, ec);
		fs::remove("mods", ec);     // only when empty
	}
	Scratch(const Scratch&) = delete;
	Scratch& operator=(const Scratch&) = delete;

private:
	std::filesystem::path folder_;
	std::vector<std::string> mods_;
};

} // namespace mod_scratch

#endif
