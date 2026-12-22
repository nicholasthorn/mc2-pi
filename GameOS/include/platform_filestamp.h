// GameOS/include/platform_filestamp.h: whether a file is still the same one,
// without reading it.

#ifndef PLATFORM_FILESTAMP_H
#define PLATFORM_FILESTAMP_H

#include <filesystem>
#include <string>

// Text that changes with the file: its size, when it was written and when it
// was last changed on this disk. The last is the system's own record, so a file
// replaced by one of the same size and date gives another text (not on a disk
// that keeps no such record: FAT). Empty when there is no file there.
std::string gos_FileStamp(const std::filesystem::path& path);

#endif
