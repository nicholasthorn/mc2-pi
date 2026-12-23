// mclib/scriptlog.h -- the files a mission script may write (ABL's fileopen).
//
// Scripts come with mods, and fileopen used to take any path: a script could
// make or empty any file the player can. They are logs only now: a plain name,
// in one folder of the player's, each and all of them limited in size and
// number (after the remaster's 69426f9cc, a5cedb0d7).
#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <string_view>

namespace mc2::scriptlog {

inline constexpr std::size_t kMaxBytes = 8 * 1024 * 1024;	// of one file
inline constexpr std::size_t kMaxFiles = 16;			// distinct names in one mission
inline constexpr std::size_t kMaxName = 64;

// The file a script's name stands for, in lower case, so that spellings are
// one file on every disk. Empty when the name is refused: anything but 1 to 64
// letters, digits, '_', '-' and '.', a '.' at the end (Windows drops it), or a
// DOS device.
std::string fileFor(std::string_view name);

// The names one mission's scripts have used.
class Names
{
public:
	// Whether this file may be opened: known already, or room for one more.
	bool admit(std::string_view file);
	void clear() { used_.clear(); }

private:
	std::set<std::string, std::less<>> used_;
};

// One log. A write to one that did not open does nothing: a script is not told
// about the player's disk.
class Log
{
public:
	// Empties the file, or makes it. Refuses a folder or a file that is a
	// link, and a file with a second name, which could each lead elsewhere.
	bool open(const std::filesystem::path& folder, std::string_view file);
	void write(std::string_view text);	// nothing past kMaxBytes
	void close();

private:
	std::ofstream out_;
	std::size_t bytes_ = 0;
};

} // namespace mc2::scriptlog
