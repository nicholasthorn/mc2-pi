// code/pilotname.cpp: see pilotname.h

#include "pilotname.h"

#include "inifile.h"
#include "utilities.h"

#include <cstring>

void pilotDisplayName(FitIniFile& pilotFile, long descIndex, char* out, int outSize)
{
	if (!out || outSize <= 0)
		return;
	// read into a copy: a name that does not fit leaves the stock name in place
	char displayName[256] = {};
	const int room = outSize < static_cast<int>(sizeof(displayName)) ? outSize : static_cast<int>(sizeof(displayName));
	if (pilotFile.readIdString("DisplayName", displayName, room) == NO_ERR && displayName[0])
	{
		memset(out, 0, outSize);
		memcpy(out, displayName, strlen(displayName));
		return;
	}
	cLoadString(descIndex, out, outSize);
}
