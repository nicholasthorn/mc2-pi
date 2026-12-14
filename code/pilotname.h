// code/pilotname.h
//
// The name a pilot file gives its pilot. Stock pilot files name theirs by
// DescIndex, a string in the resource library. A campaign's own pilots, which
// have no string there, give theirs as text: st DisplayName = "Adam Steiner".

#ifndef PILOTNAME_H
#define PILOTNAME_H

class FitIniFile;

// Fills out (outSize bytes, always terminated) from the current block of
// pilotFile, its [General]: DisplayName when it has one that fits, otherwise
// the resource string descIndex.
void pilotDisplayName(FitIniFile& pilotFile, long descIndex, char* out, int outSize);

#endif
