// code/logistics_files.h: the files the mech bay buys from, in one order
//
// LogisticsData loads them, and a network game compares them between players
// (multplyr.cpp): both ask here which files a pilot list and an inventory name.

#ifndef LOGISTICS_FILES_H
#define LOGISTICS_FILES_H

#include <string>
#include <string_view>
#include <vector>

class CSVFile;

namespace mc2
{

// The names in a pilot list, in order, up to its first empty line. Each one's
// file is pilotFilePath.
std::vector<std::string> pilotNames(std::string_view pilotListPath);
std::string pilotFilePath(std::string_view pilotName);

// The sheet of the mech in this row of the open inventory (rows from 1);
// empty for a row that is no mech.
std::string mechSheetPath(CSVFile& inventory, long row);

// All of them, in the order a network game's hash takes them: the component
// table, the pilot list, each pilot's file, the inventory, each mech's sheet.
// A name may be repeated, and its file need not exist.
std::vector<std::string> logisticsFiles(std::string_view componentTablePath, std::string_view pilotListPath,
                                        std::string_view inventoryPath);

} // namespace mc2

#endif
