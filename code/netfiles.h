// code/netfiles.h: the files the players of a network game must share
//
// One ordered list, for the check of whether two players may play together and
// for the log that shows which file differs. Which files are on it, and why
// others (art, warriors' brains) are not: planning/future-features/NETWORKING.md.
// The hash goes over the network, so another file on the list, or another
// order, needs a new netwire::PROTOCOL_VERSION.

#ifndef NETFILES_H
#define NETFILES_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace netfiles {

// A mission's settings (.fit), its script with what that includes, and its
// terrain and objects (.pak).
std::vector<std::string> missionFiles(std::string_view mission);

// Everything: the mission's files, then what every mission plays by: the units,
// the rules, and what the mech bay buys from, by way of its three tables
// (logistics_files.h). A lobby with no map chosen has an empty mission.
std::vector<std::string> gameFiles(std::string_view mission, std::string_view componentTable, std::string_view pilotList,
                                   std::string_view inventory);

struct File {
	std::string path;
	bool found = false;
	unsigned long size = 0;
	uint32_t hash = 0;		// of this file alone, for the log
};

struct Check {
	uint32_t hash = 0;		// of all of them in order: what the players compare
	unsigned long size = 0;
	std::vector<File> files;
};

// Reads them all. A missing file counts too: both ends must have it, or neither.
Check check(const std::vector<std::string>& paths);

// A line of the log for a file: the same on two machines exactly when the file is.
std::string describe(const File& file);

} // namespace netfiles

#endif
