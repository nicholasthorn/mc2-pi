#include "derived_file.h"

#include "file.h"

#include <chrono>
#include <filesystem>
#include <system_error>

bool derivedNeedsMaking (std::string_view source, std::string_view derived)
{
	const FoundFile from = findFile(source);
	if (from.path.empty())
		return false;
	const FoundFile made = findFile(derived);
	if (from.rank != made.rank)
		return from.rank > made.rank;
	// in whole seconds: files unpacked together count as one age
	const auto writtenAt = [] (const FoundFile& file)
	{
		std::error_code ec;
		return std::chrono::floor<std::chrono::seconds>(std::filesystem::last_write_time(file.path, ec));
	};
	return writtenAt(made) < writtenAt(from);
}
