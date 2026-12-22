// code/netfiles.cpp: see netfiles.h

#include "netfiles.h"

#include "cident.h"
#include "file.h"
#include "logistics_files.h"
#include "mc2xart.h"
#include "mission_script_files.h"
#include "netwire.h"
#include "paths.h"

#include <cstdio>

namespace netfiles {

static std::string fullPath(const char* folder, std::string_view name, const char* extension)
{
	FullPathFileName path;
	path.init(folder, std::string(name).c_str(), extension);
	return static_cast<const char*>(path);
}

std::vector<std::string> missionFiles(std::string_view mission)
{
	std::vector<std::string> files{ fullPath(missionPath, mission, ".fit") };
	for (const std::string& script : mc2::missionScriptFiles(files[0]))
		files.push_back(script);
	files.push_back(fullPath(missionPath, mission, ".pak"));
	return files;
}

std::vector<std::string> commonFiles(std::string_view componentTable, std::string_view pilotList, std::string_view inventory)
{
	char gameSystem[128];
	stockOrMC2XFileName(missionPath, "gamesys.fit", gameSystem, sizeof(gameSystem));
	std::vector<std::string> files{ fullPath(objectPath, "object2", ".pak"), fullPath(missionPath, gameSystem, "") };
	for (const std::string& file : mc2::logisticsFiles(componentTable, pilotList, inventory))
		files.push_back(file);
	return files;
}

Check check(const std::vector<std::string>& paths)
{
	Check all;
	all.hash = netwire::HASH_START;
	for (const std::string& path : paths) {
		File entry;
		entry.path = path;
		entry.hash = netwire::HASH_START;
		std::vector<unsigned char> bytes;
		::File file;
		if (file.open(path.c_str()) == NO_ERR) {
			entry.found = true;
			entry.size = file.getLength();
			bytes.resize(entry.size);
			if (!bytes.empty())
				file.read(bytes.data(), static_cast<long>(bytes.size()));
			file.close();
			entry.hash = netwire::hashBytes(entry.hash, bytes.data(), bytes.size());
			all.hash = netwire::hashBytes(all.hash, bytes.data(), bytes.size());
		}
		else
			all.hash = netwire::hashBytes(all.hash, "none", 4);
		all.size += entry.size;
		all.files.push_back(entry);
	}
	return all;
}

std::string describe(const File& file)
{
	char text[64] = "missing";
	if (file.found)
		std::snprintf(text, sizeof(text), "%08x %lu bytes", static_cast<unsigned>(file.hash), file.size);
	return file.path + ": " + text;
}

} // namespace netfiles
