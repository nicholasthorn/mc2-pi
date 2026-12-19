#ifndef PLATFORM_CRASHDUMP_H
#define PLATFORM_CRASHDUMP_H

#include <string_view>

// Windows minidumps for the crash bundle (gos_logfile.cpp,
// planning/future-features/CRASH-BUNDLE.md). Elsewhere these do nothing and
// return false: Linux and Android keep the log's backtrace only.

// Loads dbghelp and keeps where a crash's dump goes (its folder must exist).
// Before any crash: nothing is loaded in the exception filter.
bool platform_crashdump_prepare(std::string_view path);

// From the exception filter: writes the dump for its EXCEPTION_POINTERS.
bool platform_crashdump_write(void* exceptionPointers);

// From the stall watchdog's thread (STALL-DUMP.md): every thread, no
// exception, to path. After platform_crashdump_prepare.
bool platform_crashdump_stall(std::string_view path);

// The path given to platform_crashdump_prepare, "" before it.
const char* platform_crashdump_path();

#endif // PLATFORM_CRASHDUMP_H
