#ifndef LOG_FILE_H
#define LOG_FILE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The player's log (gos_logfile.cpp): where it goes, and the crash lines. GL-
// and SDL-free for the unit tests.
namespace log_file {

// The game's config folder, as gos_LoadDataFromRegistry builds it, or "" for
// the current folder (the game's) when neither variable is set or non-empty.
std::string folder(const char* xdgConfigHome, const char* home);

// In a folder from folder().
std::string logPath(const std::string& folder);
std::string previousPath(const std::string& folder);

// "CRASH: <what> <code> at 0x<address>\n" and "CRASH:   #<index> <module's
// file name>+0x<offset>\n", cut to fit out and always terminated; they return
// the length. Safe in a signal handler: no printf, no allocation.
size_t formatCrash(char* out, size_t outSize, const char* what, uint32_t code, uint64_t address);
size_t formatFrame(char* out, size_t outSize, int index, const char* module, uint64_t offset,
                   std::string_view tag = "CRASH");     // "STALL" for a stalled main thread's stack

// How a run ended, from what its log ends with (the crash bundle,
// planning/future-features/CRASH-BUNDLE.md).
enum class RunEnd {
    clean,          // "[LOG] closed, exit code 0"
    crash,          // a "CRASH:" line
    stop,           // "STOP: exiting", or closed with another code
    background,     // closed by the system in the background (Android)
    killed,         // none of these: killed, hung and closed, or power lost
    hung,           // a stall that never ended, and no closing line (STALL-DUMP.md)
};

// The line a run that ends normally writes last, and the one near the start
// that says it will: a log without that one is an older build's, which wrote
// no closing line, so only a crash or a stop in it says how it ended.
std::string closedLine(int exitCode);
std::string closingPromise();

// The watchdog's lines when the main thread stalls and when it moves again
// (STALL-DUMP.md); the stack between them is formatFrame's, tagged "STALL".
std::string stallLine(long seconds);
std::string stallOverLine(long seconds);

RunEnd classifyEnd(std::string_view log);
bool keepsLog(RunEnd end);
const char* runEndName(RunEnd end);     // in file names: "crash"
const char* runEndText(RunEnd end);     // for the log: "crashed"

// "2026-12-18_012345" from the header line ("[LOG] MechCommander 2 <version>,
// started 2026-12-18 01:23:45") in a log's head, or "" without one;
// fileStamp makes it from the time as the header prints it.
std::string startTime(std::string_view head);
std::string fileStamp(std::string_view printed);

// In the crashes folder: a kept log, and a Windows minidump.
std::string crashesFolder(std::string_view folder);
std::string keptName(std::string_view start, RunEnd end);
std::string dumpName(std::string_view start);
std::string stallDumpName(std::string_view start);     // Windows: every thread, at a stall

// Of the names in the crashes folder, those to remove so that only the
// newest keepRuns runs' files are left. Names that are not ours stay.
std::vector<std::string> toRemove(const std::vector<std::string>& names, size_t keepRuns);

// A long log's first and last bytes, with a line between for what is left out.
std::string joinKept(std::string_view head, std::string_view tail, size_t leftOut);

}

#endif // LOG_FILE_H
