// code/mission_script_files.cpp: see mission_script_files.h

#include "mission_script_files.h"

#include "cident.h"
#include "file.h"
#include "inifile.h"
#include "paths.h"
#include "utils/mod_layers.h"

#include <algorithm>
#include <cstddef>

namespace mc2
{

namespace
{

constexpr std::size_t kMostFiles = 256;		// the compiler takes fewer; a bound for files that include each other

std::string textOf(const std::string& path)
{
	File file;
	if (file.open(path.c_str()) != NO_ERR)
		return {};
	std::string text(file.getLength(), '\0');
	if (!text.empty())
		file.read(reinterpret_cast<unsigned char*>(text.data()), static_cast<long>(text.size()));
	file.close();
	return text;
}

// The file a line includes, as the ABL compiler opens it (languageDirective in
// ablscan.cpp): #include_ "x" from the script's folder, #include "x" as written.
std::string includedBy(std::string_view line, std::string_view folder)
{
	line = line.substr(0, line.find("//"));
	const std::size_t hash = line.find('#');
	if (hash == std::string_view::npos)
		return {};
	line.remove_prefix(hash + 1);
	const std::size_t open = line.find('"');
	if (open == std::string_view::npos)
		return {};
	const std::string_view name = line.substr(open + 1, line.find('"', open + 1) - open - 1);
	if (name.empty())
		return {};
	const std::string directive = mod_layers::lower(std::string(line.substr(0, open)));
	if (directive == "include_ ")
		return std::string(folder).append(name);
	return (directive == "include ") ? std::string(name) : std::string();
}

} // namespace

std::string missionScriptPath(const char* scriptName)
{
	FullPathFileName path;
	path.init(missionPath, scriptName, ".abl");
	return static_cast<const char*>(path);
}

std::vector<std::string> missionScriptFiles(std::string_view missionFitPath)
{
	std::vector<std::string> files;
	FitIniFile mission;
	if (mission.open(std::string(missionFitPath).c_str()) != NO_ERR)
		return files;
	char script[80] = {};
	if ((mission.seekBlock("Script") == NO_ERR) && (mission.readIdString("ScenarioScript", script, sizeof(script) - 1) == NO_ERR) && script[0])
		files.push_back(missionScriptPath(script));
	mission.close();
	if (files.empty())
		return files;

	const std::string folder = files[0].substr(0, files[0].rfind(PATH_SEPARATOR_AS_CHAR) + 1);
	for (std::size_t i = 0; i < files.size(); i++) {
		const std::string text = textOf(files[i]);
		for (std::size_t start = 0; start < text.size() && files.size() < kMostFiles;) {
			const std::size_t end = std::min(text.find('\n', start), text.size());
			std::string included = includedBy(std::string_view(text).substr(start, end - start), folder);
			if (!included.empty() && std::find(files.begin(), files.end(), included) == files.end())
				files.push_back(std::move(included));
			start = end + 1;
		}
	}
	return files;
}

} // namespace mc2
