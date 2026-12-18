#include "log_file.h"

#include <algorithm>
#include <functional>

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

size_t formatFrame(char* out, size_t outSize, int index, const char* module, uint64_t offset)
{
    Line line = { out, outSize, 0 };
    line.text("CRASH:   #");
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

// Where the last line starting with prefix starts, or npos.
static size_t lastLine(std::string_view log, std::string_view prefix)
{
    for (size_t at = log.size(); at != std::string_view::npos && at > 0; ) {
        const size_t found = log.rfind(prefix, at - 1);
        if (found == std::string_view::npos)
            return found;
        if (found == 0 || log[found - 1] == '\n')
            return found;
        at = found;
    }
    return std::string_view::npos;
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
    const size_t background = lastLine(log, "[APP] going into the background");
    const size_t foreground = lastLine(log, "[APP] back in the foreground");
    if (background != none && (foreground == none || foreground < background))
        return RunEnd::background;
    return RunEnd::killed;
}

bool keepsLog(RunEnd end)
{
    return end == RunEnd::crash || end == RunEnd::stop || end == RunEnd::killed;
}

const char* runEndName(RunEnd end)
{
    switch (end) {
    case RunEnd::clean: return "clean";
    case RunEnd::crash: return "crash";
    case RunEnd::stop: return "stop";
    case RunEnd::background: return "background";
    case RunEnd::killed: return "killed";
    }
    return "killed";
}

static bool digits(std::string_view s)
{
    for (char c : s)
        if (c < '0' || c > '9')
            return false;
    return true;
}

std::string startTime(std::string_view head)
{
    constexpr std::string_view header = "[LOG] MechCommander 2 ";
    constexpr std::string_view started = ", started ";
    const size_t line = lastLine(head, header);
    if (line == std::string_view::npos)
        return std::string();
    std::string_view rest = head.substr(line);
    rest = rest.substr(0, rest.find('\n'));
    const size_t at = rest.find(started);
    if (at == std::string_view::npos)
        return std::string();
    const std::string_view t = rest.substr(at + started.size());   // "2026-12-18 01:23:45"
    if (t.size() < 19 || !digits(t.substr(0, 4)) || t[4] != '-' || !digits(t.substr(5, 2)) || t[7] != '-' ||
        !digits(t.substr(8, 2)) || t[10] != ' ' || !digits(t.substr(11, 2)) || t[13] != ':' ||
        !digits(t.substr(14, 2)) || t[16] != ':' || !digits(t.substr(17, 2)))
        return std::string();
    return std::string(t.substr(0, 10)) + "_" + std::string(t.substr(11, 2)) + std::string(t.substr(14, 2)) +
        std::string(t.substr(17, 2));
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

// "2026-12-18_012345-": the run a kept file belongs to
static constexpr size_t RUN_PREFIX = 18;

static bool isRunFile(std::string_view n)
{
    return n.size() > RUN_PREFIX && digits(n.substr(0, 4)) && n[4] == '-' && digits(n.substr(5, 2)) && n[7] == '-' &&
        digits(n.substr(8, 2)) && n[10] == '_' && digits(n.substr(11, 6)) && n[17] == '-';
}

std::vector<std::string> toRemove(const std::vector<std::string>& names, size_t keepRuns)
{
    std::vector<std::string> runs;
    for (const std::string& name : names)
        if (isRunFile(name))
            runs.push_back(name.substr(0, RUN_PREFIX));
    std::sort(runs.begin(), runs.end(), std::greater<std::string>());
    runs.erase(std::unique(runs.begin(), runs.end()), runs.end());
    if (runs.size() <= keepRuns)
        return {};
    runs.erase(runs.begin(), runs.begin() + static_cast<std::ptrdiff_t>(keepRuns));   // the older ones
    std::vector<std::string> removed;
    for (const std::string& name : names)
        if (isRunFile(name) && std::binary_search(runs.begin(), runs.end(), name.substr(0, RUN_PREFIX),
                std::greater<std::string>()))
            removed.push_back(name);
    return removed;
}

std::string headAndTail(std::string_view log, size_t headBytes, size_t tailBytes)
{
    if (log.size() <= headBytes + tailBytes)
        return std::string(log);
    return joinKept(log.substr(0, headBytes), log.substr(log.size() - tailBytes), log.size() - headBytes - tailBytes);
}

std::string joinKept(std::string_view head, std::string_view tail, size_t leftOut)
{
    return std::string(head) + "\n[LOG] ... " + std::to_string(leftOut) + " bytes left out ...\n" + std::string(tail);
}

}
