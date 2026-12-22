// mclib/derived_file.h
//
// Which of two files to load when one is made from the other: a shape's .ase
// source and the binary .tgl the game saves from it.

#ifndef DERIVED_FILE_H
#define DERIVED_FILE_H

#include <string_view>

// Whether to read source and make derived from it again. The layers decide
// first (fileRank, file.h): the file higher up is the one a mod meant to be
// used, whichever was written last. Times are compared only within a layer,
// where the two belong together. false when source is not a loose file.
bool derivedNeedsMaking (std::string_view source, std::string_view derived);

#endif
