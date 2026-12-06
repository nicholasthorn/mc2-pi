#ifndef REPLACE_OPEN_H
#define REPLACE_OPEN_H

#include <cstdio>

// Opening a file to overwrite it, when a file of that name is in the way and
// cannot be written: one put there by another user (a save restored with adb
// belongs to the shell user, not the app), or one marked read-only. Its
// contents were about to be discarded anyway, so the file is removed and the
// open tried once more. Whether it can be removed is up to the directory, so
// this never reaches past what the user may already do there.
// GL- and SDL-free so it can be unit tested.

// fopen(). Only a truncating mode ("w...") replaces; appending or reading
// fails as fopen does.
FILE* fopenReplacing(const char* path, const char* mode);

// open() (io.h's _open on Windows), for callers that keep a descriptor. Only
// flags with O_TRUNC replace.
int openReplacing(const char* path, int flags, int permissions);

// The step both share, after an open failed with errno `error`: removes path
// when the open was refused (EACCES, EPERM) and path is a regular file. True
// when it was removed and the open is worth trying again.
bool removeUnwritableFile(const char* path, int error);

#endif // REPLACE_OPEN_H
