// tests/unit/test_scriptlog.cpp
//
// The files a mission script may write (mclib/scriptlog.h): fileopen took any
// path, and filewrite any handle, so a mod's script could empty a file of the
// player's or end the game.
#include "doctest.h"

#include "abl.h"
#include "fuzz/fuzz_targets.h"
#include "scriptlog.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace fs = std::filesystem;
using namespace mc2::scriptlog;

namespace {

// A folder of the build tree's, gone again after the test.
struct Scratch
{
	fs::path path = "scriptlog_test";
	Scratch() { fs::remove_all(path); fs::create_directories(path); }
	~Scratch() { std::error_code error; fs::remove_all(path, error); }
};

void put(const fs::path& path, const std::string& text)
{
	std::ofstream(path, std::ios::binary) << text;
}

std::string get(const fs::path& path)
{
	std::ifstream in(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(in), {}};
}

} // namespace

TEST_SUITE("ScriptLog") {

TEST_CASE("a plain name is one file whatever its case")
{
	CHECK(fileFor("Endless.LOG") == "endless.log");
	CHECK(fileFor("mech_1-a.dbg") == "mech_1-a.dbg");
	CHECK(fileFor(std::string(64, 'a')).size() == 64);
}

TEST_CASE("a name that could lead anywhere else is refused")
{
	for (const char* name : {"", ".", "..", "../x", "..\\x", "a/b", "a\\b", "/etc/x", "C:\\x", "c:x", "\\\\server\\x",
			"x.", "a b", "x\n", "con", "NUL.txt", "com1", "lpt9.log", "\xe9t\xe9"})
	{
		CAPTURE(name);
		CHECK(fileFor(name).empty());
	}
	CHECK(fileFor(std::string(65, 'a')).empty());
	CHECK_FALSE(fileFor("console.log").empty());
}

TEST_CASE("only so many names a mission")
{
	Names names;
	for (std::size_t i = 0; i < kMaxFiles; ++i)
		CHECK(names.admit("log" + std::to_string(i)));
	CHECK_FALSE(names.admit("one-more"));
	CHECK(names.admit("log0"));
	names.clear();
	CHECK(names.admit("one-more"));
}

TEST_CASE("a log starts empty and stops at its size")
{
	Scratch scratch;
	const fs::path folder = scratch.path / "logs";
	Log log;
	log.write("not open yet");
	REQUIRE(log.open(folder, "a.log"));
	log.write("first");
	log.close();
	CHECK(get(folder / "a.log") == "first");

	REQUIRE(log.open(folder, "a.log"));
	const std::string block(1024 * 1024 + 1, 'x');
	for (int i = 0; i < 10; ++i)
		log.write(block);
	log.close();
	CHECK(fs::file_size(folder / "a.log") == kMaxBytes);
}

TEST_CASE("a file with a second name elsewhere is left alone")
{
	Scratch scratch;
	const fs::path folder = scratch.path / "logs";
	fs::create_directories(folder);
	put(scratch.path / "precious", "keep");
	fs::create_hard_link(scratch.path / "precious", folder / "a.log");
	Log log;
	CHECK_FALSE(log.open(folder, "a.log"));
	log.write("lost");
	log.close();
	CHECK(get(scratch.path / "precious") == "keep");
}

TEST_CASE("links are not followed")
{
	Scratch scratch;
	const fs::path folder = scratch.path / "logs";
	fs::create_directories(folder);
	fs::create_directories(scratch.path / "other");
	put(scratch.path / "precious", "keep");
	std::error_code error;
	fs::create_symlink(fs::absolute(scratch.path / "precious"), folder / "a.log", error);
	if (error)
	{
		MESSAGE("no symlinks here (Windows without the right): not tested");
		return;
	}
	fs::create_directory_symlink(fs::absolute(scratch.path / "other"), scratch.path / "linked");
	Log log;
	CHECK_FALSE(log.open(folder, "a.log"));
	CHECK_FALSE(log.open(scratch.path / "linked", "b.log"));
	CHECK(get(scratch.path / "precious") == "keep");
	CHECK(fs::is_empty(scratch.path / "other"));
}

// The whole way, through the compiler and the interpreter.
TEST_CASE("a script writes its log and nothing else")
{
	Scratch scratch;
	put(scratch.path / "precious", "keep");
	const long handle = ablTestCompile(
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic integer log;\n"
		"\t\tstatic integer escape;\n"
		"\tcode\n"
		"\t\tescape = fileopen(\"scriptlog_test/precious\");\n"
		"\t\tfilewrite(escape, \"lost\");\n"
		"\t\tfileclose(escape);\n"
		"\t\tfilewrite(99, \"lost\");\n"
		"\t\tfileclose(99);\n"
		"\t\tlog = fileopen(\"Mine.log\");\n"
		"\t\tfilewrite(log, \"hello\");\n"
		"\t\tfileclose(log);\n"
		"\t\treturn(0);\n"
		"endmodule.\n");
	REQUIRE(handle >= 0);
	ABLi_setScriptLogFolder(scratch.path / "logs");
	{
		ABLModule m;
		REQUIRE(m.init(handle) == 0);
		m.execute();
		m.destroy();
	}
	ABLi_setScriptLogFolder({});
	ablTestClose();
	CHECK(get(scratch.path / "precious") == "keep");
	CHECK(get(scratch.path / "logs" / "mine.log").starts_with("hello\n"));
}

// 5df0bcb75 (Vulkan remaster): a line that filled the buffer lost its newline,
// and the next one ran on from it.
TEST_CASE("a long line still ends")
{
	Scratch scratch;
	const long handle = ablTestCompile((
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic integer log;\n"
		"\tcode\n"
		"\t\tlog = fileopen(\"long.log\");\n"
		"\t\tfilewrite(log, \"" + std::string(220, 'x') + "\");\n"
		"\t\tfilewrite(log, \"next\");\n"
		"\t\tfileclose(log);\n"
		"\t\treturn(0);\n"
		"endmodule.\n").c_str());
	REQUIRE(handle >= 0);
	ABLi_setScriptLogFolder(scratch.path / "logs");
	{
		ABLModule m;
		REQUIRE(m.init(handle) == 0);
		m.execute();
		m.destroy();
	}
	ABLi_setScriptLogFolder({});
	ablTestClose();
	const std::string text = get(scratch.path / "logs" / "long.log");
	CHECK(text.starts_with(std::string(190, 'x')));
	CHECK(text.find("x\nnext\n") != std::string::npos);
}

}
