#include "derived_file.h"

#include "file.h"

#include <string>

bool derivedNeedsMaking (std::string_view source, std::string_view derived)
{
	const long sourceRank = fileRank(source);
	if (sourceRank < FILE_RANK_GAME_FOLDER)
		return false;
	const long derivedRank = fileRank(derived);
	if (sourceRank != derivedRank)
		return sourceRank > derivedRank;
	return file1OlderThan2(std::string(derived).c_str(), std::string(source).c_str());
}
