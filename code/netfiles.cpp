// code/netfiles.cpp: see netfiles.h

#include "netfiles.h"

#include "cident.h"
#include "file.h"
#include "logistics_files.h"
#include "mc2format.h"
#include "mc2xart.h"
#include "mission_script_files.h"
#include "netwire.h"
#include "paths.h"

namespace netfiles {

static std::string fullPath(const char* folder, std::string_view name, const char* extension)
{
	FullPathFileName path;
	path.init(folder, std::string(name).c_str(), extension);
	return static_cast<const char*>(path);
}

std::vector<std::string> missionFiles(std::string_view mission)
{
	const std::string fit = fullPath(missionPath, mission, ".fit");
	std::vector<std::string> files = mc2::missionScriptFiles(fit);
	files.insert(files.begin(), fit);
	files.push_back(fullPath(missionPath, mission, ".pak"));
	return files;
}

std::vector<std::string> gameFiles(std::string_view mission, std::string_view componentTable, std::string_view pilotList,
                                   std::string_view inventory)
{
	std::vector<std::string> files;
	if (!mission.empty())
		files = missionFiles(mission);
	char gameSystem[128];
	stockOrMC2XFileName(missionPath, "gamesys.fit", gameSystem, sizeof(gameSystem));
	files.push_back(fullPath(objectPath, "object2", ".pak"));
	files.push_back(fullPath(missionPath, gameSystem, ""));
	const std::vector<std::string> mechBay = mc2::logisticsFiles(componentTable, pilotList, inventory);
	files.insert(files.end(), mechBay.begin(), mechBay.end());
	return files;
}

Check check(const std::vector<std::string>& paths)
{
	Check all;
	all.hash = netwire::HASH_START;
	for (const std::string& path : paths) {
		File entry;
		entry.path = path;
		std::string bytes = "none";	// what a missing file counts as
		::File file;
		if (file.open(path.c_str()) == NO_ERR) {
			entry.found = true;
			entry.size = file.getLength();
			bytes.resize(entry.size);
			if (!bytes.empty())
				file.read(reinterpret_cast<MemoryPtr>(bytes.data()), static_cast<long>(bytes.size()));
			file.close();
		}
		entry.hash = netwire::hashBytes(netwire::HASH_START, bytes.data(), bytes.size());
		all.hash = netwire::hashBytes(all.hash, bytes.data(), bytes.size());
		all.size += entry.size;
		all.files.push_back(entry);
	}
	return all;
}

std::string describe(const File& file)
{
	if (!file.found)
		return file.path + ": missing";
	return mc2::fmt::format("{}: {:08x} {} bytes", file.path, file.hash, file.size);
}

} // namespace netfiles
