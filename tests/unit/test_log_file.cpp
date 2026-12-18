// tests/unit/test_log_file.cpp
//
// log_file: where a player's mc2.log goes, the name the last run's log is kept
// under, and the crash lines, which a signal handler builds without printf.

#include "doctest.h"

#include "utils/log_file.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

TEST_SUITE("LogFile")
{

TEST_CASE("the log folder is the game's config folder, as the saved settings use")
{
	CHECK(log_file::folder("/xdg", "/home/me") == "/xdg/.mechcommander2");
	CHECK(log_file::folder(nullptr, "/home/me") == "/home/me/.config/.mechcommander2");
	CHECK(log_file::folder("", "/home/me") == "/home/me/.config/.mechcommander2");
}

TEST_CASE("with no home to go by (a Windows double-click), the log stays in the game folder")
{
	CHECK(log_file::folder(nullptr, nullptr) == "");
	CHECK(log_file::folder("", "") == "");
}

TEST_CASE("log paths")
{
	CHECK(log_file::logPath("") == "mc2.log");
	CHECK(log_file::previousPath("") == "mc2.previous.log");
	CHECK(log_file::logPath("/a/b") == "/a/b/mc2.log");
	CHECK(log_file::previousPath("/a/b") == "/a/b/mc2.previous.log");
}

TEST_CASE("the crash line names the signal and the address")
{
	char line[128];
	const size_t len = log_file::formatCrash(line, sizeof(line), "signal", 11, 0x1a2bu);
	CHECK(std::string(line) == "CRASH: signal 11 at 0x1a2b\n");
	CHECK(len == std::string(line).size());
}

TEST_CASE("a Windows exception code prints in full as the unsigned value it is")
{
	char line[128];
	log_file::formatCrash(line, sizeof(line), "exception", 0xC0000005u, 0u);
	CHECK(std::string(line) == "CRASH: exception 3221225477 at 0x0\n");
}

TEST_CASE("a stack line gives what addr2line needs: the module's bare name and the offset")
{
	char line[128];
	log_file::formatFrame(line, sizeof(line), 3, "/opt/game/libmain.so", 0xdeadbeefu);
	CHECK(std::string(line) == "CRASH:   #3 libmain.so+0xdeadbeef\n");
	log_file::formatFrame(line, sizeof(line), 0, "C:\\Games\\mc2\\mc2.exe", 0x10u);
	CHECK(std::string(line) == "CRASH:   #0 mc2.exe+0x10\n");
	log_file::formatFrame(line, sizeof(line), 12, nullptr, 0x10u);
	CHECK(std::string(line) == "CRASH:   #12 ?+0x10\n");
}

TEST_CASE("64-bit addresses are not cut short")
{
	char line[128];
	log_file::formatCrash(line, sizeof(line), "signal", 6, UINT64_C(0xffffffffffffffff));
	CHECK(std::string(line) == "CRASH: signal 6 at 0xffffffffffffffff\n");
}

TEST_CASE("a short buffer cuts the line and keeps it terminated")
{
	char line[10];
	const size_t len = log_file::formatFrame(line, sizeof(line), 3, "/opt/game/libmain.so", 0xdeadbeefu);
	CHECK(len == 9);
	CHECK(std::string(line) == "CRASH:   ");
}

TEST_CASE("how a run ended, from what its log ends with")
{
	using log_file::RunEnd;
	const std::string header = "[LOG] MechCommander 2 dev, started 2026-12-18 01:23:45\n[MISSION] mc2_01 started\n";
	CHECK(log_file::classifyEnd(header + "[LOG] closed, exit code 0\n") == RunEnd::clean);
	CHECK(log_file::classifyEnd(header + "CRASH: signal 11 at 0x0\nCRASH:   #0 mc2+0x10\n") == RunEnd::crash);
	CHECK(log_file::classifyEnd(header + "STOP: bad mission\nSTOP: exiting (stop)\n") == RunEnd::stop);
	CHECK(log_file::classifyEnd(header + "[LOG] closed, exit code 2\n") == RunEnd::stop);
	CHECK(log_file::classifyEnd(header) == RunEnd::killed);
	CHECK(log_file::classifyEnd("") == RunEnd::killed);
}

TEST_CASE("a crash counts, whatever came after it")
{
	using log_file::RunEnd;
	CHECK(log_file::classifyEnd("CRASH: signal 6 at 0x0\n[LOG] closed, exit code 0\n") == RunEnd::crash);
	// the log's very first line
	CHECK(log_file::classifyEnd("CRASH: exception 3221225477 at 0x1\n") == RunEnd::crash);
	// not a line of its own: a mission named after it, say
	CHECK(log_file::classifyEnd("[MODEL] fooCRASH: x\n[LOG] closed, exit code 0\n") == RunEnd::clean);
}

TEST_CASE("a STOP the game carried on from (MC2_STOP_EXITS=0) is not the end")
{
	CHECK(log_file::classifyEnd("STOP: bad data\n[LOG] closed, exit code 0\n") == log_file::RunEnd::clean);
}

TEST_CASE("closed by the system in the background, as Android does, is no failure")
{
	using log_file::RunEnd;
	CHECK(log_file::classifyEnd("[APP] going into the background\n") == RunEnd::background);
	CHECK(log_file::classifyEnd("[APP] going into the background\n[APP] back in the foreground\n") == RunEnd::killed);
	CHECK(log_file::classifyEnd("[APP] going into the background\n[APP] back in the foreground\n"
		"[APP] going into the background\n[TXM] x\n") == RunEnd::background);
	CHECK(log_file::classifyEnd("[APP] going into the background\nCRASH: signal 11 at 0x0\n") == RunEnd::crash);
}

TEST_CASE("which ends keep their log, and what they are called")
{
	using log_file::RunEnd;
	CHECK(log_file::keepsLog(RunEnd::crash));
	CHECK(log_file::keepsLog(RunEnd::stop));
	CHECK(log_file::keepsLog(RunEnd::killed));
	CHECK_FALSE(log_file::keepsLog(RunEnd::clean));
	CHECK_FALSE(log_file::keepsLog(RunEnd::background));
	CHECK(std::string(log_file::runEndName(RunEnd::crash)) == "crash");
	CHECK(std::string(log_file::runEndName(RunEnd::stop)) == "stop");
	CHECK(std::string(log_file::runEndName(RunEnd::killed)) == "killed");
}

TEST_CASE("the run's start time, from its header, as a file name")
{
	CHECK(log_file::startTime("[LOG] writing x\n[LOG] MechCommander 2 v1.2, started 2026-12-18 01:23:45\nmore") ==
		"2026-12-18_012345");
	CHECK(log_file::startTime("[ANDROID] files folder\n[LOG] MechCommander 2 dev, started 2026-01-02 03:04:05") ==
		"2026-01-02_030405");
	CHECK(log_file::startTime("no header here") == "");
	// cut short, or not a time
	CHECK(log_file::startTime("[LOG] MechCommander 2 dev, started 2026-12-18 01:2") == "");
	CHECK(log_file::startTime("[LOG] MechCommander 2 dev, started tomorrow at noon") == "");
	CHECK(log_file::keptName("2026-12-18_012345", log_file::RunEnd::killed) == "2026-12-18_012345-killed.log");
	CHECK(log_file::dumpName("2026-12-18_012345") == "2026-12-18_012345-crash.dmp");
}

TEST_CASE("the newest runs' files are kept, the rest removed")
{
	const std::vector<std::string> names = {
		"2026-12-01_100000-crash.log", "2026-12-01_100000-crash.dmp", "2026-12-03_090000-killed.log",
		"2026-12-02_235959-stop.log", "readme.txt", "2026-12-04_000000-crash.log",
	};
	std::vector<std::string> removed = log_file::toRemove(names, 2);
	std::sort(removed.begin(), removed.end());
	CHECK(removed == std::vector<std::string>{ "2026-12-01_100000-crash.dmp", "2026-12-01_100000-crash.log",
		"2026-12-02_235959-stop.log" });
	CHECK(log_file::toRemove(names, 10).empty());
	CHECK(log_file::toRemove({}, 0).empty());
}

TEST_CASE("a long log is kept as its head and its tail")
{
	const std::string log = std::string(100, 'h') + std::string(1000, 'm') + std::string(50, 't');
	const std::string kept = log_file::headAndTail(log, 100, 50);
	CHECK(kept.substr(0, 100) == std::string(100, 'h'));
	CHECK(kept.substr(kept.size() - 50) == std::string(50, 't'));
	CHECK(kept.find("[LOG] ... 1000 bytes left out ...") != std::string::npos);
	CHECK(log_file::headAndTail("short", 100, 50) == "short");
	CHECK(log_file::headAndTail(std::string(150, 'x'), 100, 50) == std::string(150, 'x'));
}

}
