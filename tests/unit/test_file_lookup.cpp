// tests/unit/test_file_lookup.cpp: findFile, fileExists and fileRank answer
// for the file File::open reads (mclib/file.h), whatever the spelling, and the
// same on a case-sensitive file system as on one that is not.

#include "doctest.h"

#include "fastfile.h"
#include "ffile.h"
#include "file.h"
#include "mod_scratch.h"

#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using mod_scratch::Scratch;
using mod_scratch::useMod;
using mod_scratch::write;

namespace
{

const std::string kFolder = "lookuptest/";

// a registered archive holding these names, each with its own name as text
class Archive
{
public:
	Archive(const std::string& path, std::initializer_list<const char*> names)
	{
		FastFile archive;
		REQUIRE(archive.create(path.c_str(), true) == NO_ERR);
		REQUIRE(archive.reserve(static_cast<int>(names.size())) == NO_ERR);
		for (const char* name : names)
		{
			std::string text = "archive";
			REQUIRE(archive.writeFast(name, text.data(), static_cast<int>(text.size())) == NO_ERR);
		}
		archive.close();
		maxFastFiles = 1;
		numFastFiles = 0;
		fastFiles = static_cast<FastFile**>(std::calloc(1, sizeof(FastFile*)));
		REQUIRE(FastFileInit(path.c_str()));
	}
	~Archive() { FastFileFini(); }
	Archive(const Archive&) = delete;
	Archive& operator=(const Archive&) = delete;
};

// What File::open reads for a name, "" when it does not open. Checks that
// every lookup says the same.
std::string opened(const std::string& name, Spelling spelling = Spelling::Folded)
{
	CAPTURE(name);
	std::string text;
	File file;
	const bool opens = file.open(name.c_str(), READ, 50, spelling == Spelling::AsWritten) == NO_ERR;
	if (opens)
	{
		text.resize(file.getLength());
		file.read(reinterpret_cast<MemoryPtr>(text.data()), static_cast<long>(text.size()));
		file.close();
	}

	const FoundFile found = findFile(name, spelling);
	CHECK((found.location() != FILE_NOT_FOUND) == opens);
	CHECK(fileExists(name.c_str(), spelling) == opens);
	CHECK((found.location() == FILE_ON_DISK) == !found.path.empty());
	CHECK((found.location() == FILE_ON_FST) == (text == "archive"));
	if (!found.path.empty())
	{
		// what it names is the very file
		File direct;
		REQUIRE(direct.open(found.path.c_str(), READ, 50, true) == NO_ERR);
		CHECK(direct.getLength() == text.size());
		direct.close();
	}
	if (spelling == Spelling::Folded)
	{
		CHECK(fileExists(name.c_str()) == found.location());
		CHECK(fileExists(name.c_str(), FILE_ON_DISK) == (found.location() & FILE_ON_DISK));
		CHECK(fileExists(name.c_str(), FILE_ON_FST) == (found.location() & FILE_ON_FST));
		CHECK(fileRank(name) == found.rank);
	}
	return text;
}

// whether the names a and A are two files here
bool caseMatters()
{
	return !fs::exists(kFolder + "CASE.TXT");
}

} // namespace

TEST_SUITE("FileLookup")
{

TEST_CASE("the lookups and File::open agree on every spelling")
{
	if (mod_scratch::runHasMods())
		return;
	const Scratch scratch(kFolder, { "looktop", "looklow" });
	const fs::path low = fs::path("mods/looklow") / kFolder, top = fs::path("mods/looktop") / kFolder;
	write(kFolder + "case.txt", "x");
	write(kFolder + "loose.txt", "loose");
	write(kFolder + "over.txt", "loose");
	write(kFolder + "Mixed.TXT", "mixed");
	write(kFolder + "Hides.TXT", "mixed");
	fs::create_directories(kFolder + "folder.txt");
	fs::create_directories(kFolder + "packedfolder.txt");
	const Archive archive(kFolder + "a.fst", { "lookuptest/packed.txt", "lookuptest/over.txt", "lookuptest/hides.txt",
	                                           "lookuptest/packedfolder.txt" });

	CHECK(opened("lookuptest/loose.txt") == "loose");
	CHECK(opened("LookupTest\\LOOSE.txt") == "loose");
	CHECK(opened("./lookuptest//loose.txt") == "loose");
	CHECK(opened("lookuptest/packed.txt") == "archive");
	CHECK(opened("LookupTest\\Packed.TXT") == "archive");
	CHECK(opened("lookuptest/over.txt") == "loose");
	CHECK(opened("lookuptest/none.txt").empty());

	// a data file is lower case on disk: another spelling is another file
	CHECK(opened("lookuptest/Mixed.TXT") == (caseMatters() ? "" : "mixed"));
	CHECK(opened("lookuptest/Hides.TXT") == (caseMatters() ? "archive" : "mixed"));

	// a folder is no file, and hides none
	CHECK(opened("lookuptest/folder.txt").empty());
#ifndef PLATFORM_WINDOWS                    // there a real dialog asks for the CD, and nobody answers
	Environment.checkCDForFiles = true;     // as the game runs: a second open, from "./"
	CHECK(opened("lookuptest/folder.txt").empty());
	Environment.checkCDForFiles = false;
#endif
	CHECK(opened("lookuptest/packedfolder.txt") == "archive");

	write(low / "loose.txt", "low mod");
	write(low / "packed.txt", "low mod");
	write(top / "packed.txt", "top");
	write(top / "Loose.txt", "wrong case");
	fs::create_directories(top / "over.txt");
	useMod("looktop", "looklow");
	CHECK(opened("LookupTest\\Loose.txt") == (caseMatters() ? "low mod" : "wrong case"));
	CHECK(opened("./lookuptest//PACKED.txt") == "top");
	CHECK(opened("lookuptest/over.txt") == "loose");
	CHECK(fileRank("lookuptest/packed.txt") == FILE_RANK_GAME_FOLDER + 2);
}

TEST_CASE("a player's own file is found and opened as it is spelled")
{
	const Scratch scratch(kFolder, {});
	write(kFolder + "case.txt", "x");
	write(kFolder + "Save 1.fit", "saved");
	CHECK(opened(kFolder + "Save 1.fit", Spelling::AsWritten) == "saved");
	CHECK(opened("lookuptest\\Save 1.fit", Spelling::AsWritten) == "saved");
	CHECK(opened(kFolder + "save 1.fit", Spelling::AsWritten) == (caseMatters() ? "" : "saved"));
}

} // TEST_SUITE("FileLookup")
