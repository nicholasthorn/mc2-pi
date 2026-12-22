// code/mission_script_files.h: the script files a mission runs
//
// Every machine in a network game runs the mission's script, so all must have
// the same one (multplyr.cpp). The warriors' brains are not here: the host
// alone runs them (planning/future-features/NETWORKING.md).

#ifndef MISSION_SCRIPT_FILES_H
#define MISSION_SCRIPT_FILES_H

#include <string>
#include <string_view>
#include <vector>

namespace mc2
{

// The file of the script a mission names, for its loaders too: with the folder
// and the extension once, even if the name has them.
std::string missionScriptPath(const char* scriptName);

// The script the mission at this path (its .fit) names, then the files it
// includes, each once, in the order they are met. The paths are as the ABL
// compiler opens them. A file on the list need not exist. Empty when the
// mission cannot be read or names no script.
std::vector<std::string> missionScriptFiles(std::string_view missionFitPath);

} // namespace mc2

#endif
