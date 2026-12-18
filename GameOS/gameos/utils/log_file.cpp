#include "log_file.h"

#include <iterator>
#include <set>

namespace log_file {

std::string folder(const char* xdgConfigHome, const char* home)
{
    if (xdgConfigHome && xdgConfigHome[0])
        return std::string(xdgConfigHome) + "/.mechcommander2";
    if (home && home[0])
        return std::string(home) + "/.config/.mechcommander2";
    return std::string();
}

static std::string inFolder(const std::string& folder, const char* name)
{
    return folder.empty() ? std::string(name) : folder + "/" + name;
}

std::string logPath(const std::string& folder)
{
    return inFolder(folder, "mc2.log");
}

std::string previousPath(const std::string& folder)
{
    return inFolder(folder, "mc2.previous.log");
}

namespace {

// Appends to a fixed buffer, keeping room for the terminator.
struct Line {
    char* out;
    size_t size;
    size_t len;

    void text(const char* s)
    {
        for (; *s && len + 1 < size; ++s)
            out[len++] = *s;
        out[len] = '\0';
    }

    void text(std::string_view s)
    {
        for (size_t i = 0; i < s.size() && len + 1 < size; ++i)
            out[len++] = s[i];
        out[len] = '\0';
    }

    void number(uint64_t value, unsigned base)
    {
        char digits[24];
        size_t n = sizeof(digits) - 1;
        digits[n] = '\0';
        do {
            digits[--n] = "0123456789abcdef"[value % base];
            value /= base;
        } while (value != 0);
        text(digits + n);
    }
};

const char* fileName(const char* path)
{
    const char* name = path;
    for (const char* p = path; *p; ++p)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return name;
}

}

size_t formatCrash(char* out, size_t outSize, const char* what, uint32_t code, uint64_t address)
{
    Line line = { out, outSize, 0 };
    line.text("CRASH: ");
    line.text(what);
    line.text(" ");
    line.number(code, 10);
    line.text(" at 0x");
    line.number(address, 16);
    line.text("\n");
    return line.len;
}

size_t formatFrame(char* out, size_t outSize, int index, const char* module, uint64_t offset, std::string_view tag)
{
    Line line = { out, outSize, 0 };
    line.text(tag);
    line.text(":   #");
    line.number(static_cast<uint64_t>(index), 10);
    line.text(" ");
    line.text(module ? fileName(module) : "?");
    line.text("+0x");
    line.number(offset, 16);
    line.text("\n");
    return line.len;
}

std::string closedLine(int exitCode)
{
    return "[LOG] closed, exit code " + std::to_string(exitCode) + "\n";
}

static constexpr std::string_view STALL_START = "STALL: the main thread has not finished a frame in ";
static constexpr std::string_view STALL_OVER = "STALL: over after ";

std::string stallLine(long seconds)
{
    return std::string(STALL_START) + std::to_string(seconds) + " s\n";
}

std::string stallOverLine(long seconds)
{
    return std::string(STALL_OVER) + std::to_string(seconds) + " s\n";
}

static constexpr std::string_view CLOSING_PROMISE = "[LOG] a normal end closes this log with \"[LOG] closed\"";

std::string closingPromise()
{
    return std::string(CLOSING_PROMISE) + "\n";
}

// Where the last line starting with prefix starts, or npos.
static size_t lastLine(std::string_view log, std::string_view prefix)
{
    const size_t found = log.rfind("\n" + std::string(prefix));
    if (found != std::string_view::npos)
        return found + 1;
    return log.substr(0, prefix.size()) == prefix ? 0 : std::string_view::npos;
}

RunEnd classifyEnd(std::string_view log)
{
    constexpr size_t none = std::string_view::npos;
    if (lastLine(log, "CRASH: ") != none)
        return RunEnd::crash;
    // "STOP: " alone is a STOP the game carried on from (MC2_STOP_EXITS=0)
    if (lastLine(log, "STOP: exiting") != none)
        return RunEnd::stop;
    constexpr std::string_view closed = "[LOG] closed, exit code ";
    const size_t closedAt = lastLine(log, closed);
    if (closedAt != none) {
        const std::string_view code = log.substr(closedAt + closed.size());
        return code.substr(0, 2) == "0\n" || code == "0" ? RunEnd::clean : RunEnd::stop;
    }
    if (lastLine(log, CLOSING_PROMISE) == none)
        return RunEnd::clean;   // an older build's log: it cannot tell

    const size_t background = lastLine(log, "[APP] going into the background");
    const size_t foreground = lastLine(log, "[APP] back in the foreground");
    if (background != none && (foreground == none || foreground < background))
        return RunEnd::background;
    const size_t stalled = lastLine(log, STALL_START);
    const size_t over = lastLine(log, STALL_OVER);
    if (stalled != none && (over == none || over < stalled))
        return RunEnd::hung;
    return RunEnd::killed;
}

bool keepsLog(RunEnd end)
{
    return end == RunEnd::crash || end == RunEnd::stop || end == RunEnd::killed || end == RunEnd::hung;
}

const char* runEndName(RunEnd end)
{
    switch (end) {
    case RunEnd::clean: return "clean";
    case RunEnd::crash: return "crash";
    case RunEnd::stop: return "stop";
    case RunEnd::background: return "background";
    case RunEnd::killed: return "killed";
    case RunEnd::hung: return "hung";
    }
    return "killed";
}

const char* runEndText(RunEnd end)
{
    switch (end) {
    case RunEnd::clean: return "closed normally";
    case RunEnd::crash: return "crashed";
    case RunEnd::stop: return "stopped on an error";
    case RunEnd::background: return "was closed by the system in the background";
    case RunEnd::killed: return "ended without closing (killed, hung or out of power)";
    case RunEnd::hung: return "hung (the main thread stopped and the run never closed)";
    }
    return "ended without closing";
}

static bool digits(std::string_view s)
{
    for (char c : s)
        if (c < '0' || c > '9')
            return false;
    return true;
}

// "2026-12-18_012345": what file names start with
static bool isStamp(std::string_view s)
{
    return s.size() == 17 && digits(s.substr(0, 4)) && s[4] == '-' && digits(s.substr(5, 2)) && s[7] == '-' &&
        digits(s.substr(8, 2)) && s[10] == '_' && digits(s.substr(11, 6));
}

std::string fileStamp(std::string_view printed)
{
    if (printed.size() < 19 || printed[10] != ' ' || printed[13] != ':' || printed[16] != ':')
        return std::string();
    const std::string stamp = std::string(printed.substr(0, 10)) + "_" + std::string(printed.substr(11, 2)) +
        std::string(printed.substr(14, 2)) + std::string(printed.substr(17, 2));
    return isStamp(stamp) ? stamp : std::string();
}

std::string startTime(std::string_view head)
{
    constexpr std::string_view started = ", started ";
    const size_t line = head.find("[LOG] MechCommander 2 ");   // near the top: forwards
    if (line == std::string_view::npos)
        return std::string();
    std::string_view rest = head.substr(line);
    rest = rest.substr(0, rest.find('\n'));
    const size_t at = rest.find(started);
    return at == std::string_view::npos ? std::string() : fileStamp(rest.substr(at + started.size()));
}

std::string crashesFolder(std::string_view folder)
{
    return inFolder(std::string(folder), "crashes");
}

std::string keptName(std::string_view start, RunEnd end)
{
    return std::string(start) + "-" + runEndName(end) + ".log";
}

std::string dumpName(std::string_view start)
{
    return std::string(start) + "-crash.dmp";
}

std::string stallDumpName(std::string_view start)
{
    return std::string(start) + "-stall.dmp";
}

// "2026-12-18_012345-...": a run's file; the stamp is the run
static bool isRunFile(std::string_view name)
{
    return name.size() > 18 && isStamp(name.substr(0, 17)) && name[17] == '-';
}

std::vector<std::string> toRemove(const std::vector<std::string>& names, size_t keepRuns)
{
    std::set<std::string> runs;
    for (const std::string& name : names)
        if (isRunFile(name))
            runs.insert(name.substr(0, 17));
    if (runs.size() <= keepRuns)
        return {};
    // the newest keepRuns stamps stay: older than the oldest of those goes
    const std::string oldestKept = *std::next(runs.rbegin(), static_cast<std::ptrdiff_t>(keepRuns) - 1);
    std::vector<std::string> removed;
    for (const std::string& name : names)
        if (isRunFile(name) && name.substr(0, 17) < oldestKept)
            removed.push_back(name);
    return removed;
}

std::string joinKept(std::string_view head, std::string_view tail, size_t leftOut)
{
    return std::string(head) + "\n[LOG] ... " + std::to_string(leftOut) + " bytes left out ...\n" + std::string(tail);
}

}
