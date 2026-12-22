// code/logistics_files.cpp: see logistics_files.h

#include "logistics_files.h"

#include "csvfile.h"
#include "file.h"
#include "paths.h"
#include "platform_str.h"

#include <utility>

namespace mc2
{

std::vector<std::string> pilotNames(std::string_view pilotListPath)
{
	std::vector<std::string> names;
	File list;
	if (list.open(std::string(pilotListPath).c_str()) != NO_ERR)
		return names;
	unsigned char name[256];
	while (list.readLine(name, sizeof(name) - 1) >= 2)	// readLine terminates past maxLength
		names.emplace_back(reinterpret_cast<const char*>(name));
	list.close();
	return names;
}

std::string pilotFilePath(std::string_view pilotName)
{
	return std::string(warriorPath).append(pilotName).append(".fit");
}

// "MECH", in any case
static bool isMech(CSVFile& inventory, long row)
{
	char kind[256];
	return (inventory.readString(row, 4, kind, sizeof(kind)) == NO_ERR) && (S_stricmp(kind, "MECH") == 0);
}

std::string mechSheetPath(CSVFile& inventory, long row)
{
	char name[256];
	if (!isMech(inventory, row) || (inventory.readString(row, 1, name, sizeof(name)) != NO_ERR))
		return {};
	std::string path = std::string(objectPath) + name + ".csv";
	S_strlwr(path.data());
	return path;
}

std::vector<std::string> logisticsFiles(std::string_view componentTablePath, std::string_view pilotListPath,
                                        std::string_view inventoryPath)
{
	std::vector<std::string> files{ std::string(componentTablePath), std::string(pilotListPath) };
	for (const std::string& name : pilotNames(pilotListPath))
		files.push_back(pilotFilePath(name));
	files.emplace_back(inventoryPath);
	CSVFile inventory;
	if (inventory.open(files.back().c_str()) != NO_ERR)
		return files;
	char kind[256];
	for (long row = 1; inventory.readString(row, 4, kind, sizeof(kind)) == NO_ERR; row++) {
		std::string sheet = mechSheetPath(inventory, row);
		if (!sheet.empty())
			files.push_back(std::move(sheet));
	}
	inventory.close();
	return files;
}

} // namespace mc2
