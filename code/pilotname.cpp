// code/pilotname.cpp: see pilotname.h

#include "pilotname.h"

#include "inifile.h"
#include "utilities.h"

void pilotDisplayName(FitIniFile& pilotFile, long descIndex, char* out, int outSize)
{
	if (!out || outSize <= 0)
		return;
	const int room = outSize < MAX_DISPLAY_NAME ? outSize : MAX_DISPLAY_NAME;
	if (pilotFile.readIdString("DisplayName", out, static_cast<unsigned long>(room)) == NO_ERR && out[0])
		return;
	cLoadString(descIndex, out, outSize);	// clears what did not fit
}
