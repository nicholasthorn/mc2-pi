// code/logistics_files.h: the files the mech bay buys from, in one order
//
// LogisticsData loads them, and a network game compares them between players
// (multplyr.cpp): both ask here which files a pilot list and an inventory name.

#ifndef LOGISTICS_FILES_H
#define LOGISTICS_FILES_H

#include <string>
#include <string_view>
#include <vector>

namespace mc2
{

// The names in a pilot list, in order, up to its first empty line. Each one's
// file is pilotFilePath.
std::vector<std::string> pilotNames(std::string_view pilotListPath);
std::string pilotFilePath(std::string_view pilotName);

// The sheet of a mech, by its name in the inventory; in lower case.
std::string mechSheetPath(std::string_view mechName);

// All of them, in the order a network game's hash takes them: the component
// table, the pilot list, each pilot's file, the inventory, each mech's sheet.
// A name may be repeated, and its file need not exist.
std::vector<std::string> logisticsFiles(std::string_view componentTablePath, std::string_view pilotListPath,
                                        std::string_view inventoryPath);

} // namespace mc2

#endif
