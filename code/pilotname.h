// code/pilotname.h
//
// The name a pilot file gives its pilot. Stock pilot files name theirs by
// DescIndex, a string in the resource library. A campaign's own pilots, which
// have no string there, give theirs as text: st DisplayName = "Adam Steiner".

#ifndef PILOTNAME_H
#define PILOTNAME_H

class FitIniFile;

// Bytes a DisplayName may take, with its terminator: what a MechWarrior's name
// has room for. The roster has more, but the two are matched by name after a
// mission, so both must take or refuse the same names.
constexpr int MAX_DISPLAY_NAME = 79;

// Fills out (outSize bytes, always terminated) from the current block of
// pilotFile, its [General]: DisplayName when it has one that fits, otherwise
// the resource string descIndex.
void pilotDisplayName(FitIniFile& pilotFile, long descIndex, char* out, int outSize);

#endif
