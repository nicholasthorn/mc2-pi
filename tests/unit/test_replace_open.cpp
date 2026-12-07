// tests/unit/test_replace_open.cpp
//
// A save or a generated file restored with adb belongs to the shell user, so
// the game could read it but not overwrite it: saving over it failed, and the
// mercenary mode could not rewrite its contracts (2026-12-06, Quest). Writers
// now replace a file that is in the way (utils/replace_open.h). Root ignores
// file modes, so the cases that need the plain open to fail check that first.

#include "doctest.h"

#include "utils/replace_open.h"

#include "file.h"
#include "platform_io.h"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <string>

namespace
{

void writeText(const char* path, const char* text)
{
	FILE* f = fopen(path, "wb");
	REQUIRE(f != nullptr);
	fputs(text, f);
	fclose(f);
}

std::string readText(const char* path)
{
	std::string text;
	FILE* f = fopen(path, "rb");
	if (!f)
		return text;
	int c;
	while ((c = fgetc(f)) != EOF)
		text.push_back((char)c);
	fclose(f);
	return text;
}

void makeReadOnly(const char* path, const char* text)
{
	writeText(path, text);
	REQUIRE(_chmod(path, _S_IREAD) == 0);
}

// a plain open for writing is refused (not so for root on Linux)
bool refusesWrites(const char* path)
{
	FILE* f = fopen(path, "ab");
	if (f)
		fclose(f);
	return f == nullptr;
}

void cleanUp(const char* path)
{
	_chmod(path, _S_IREAD | _S_IWRITE);
	remove(path);
}

} // namespace

TEST_SUITE("ReplaceOpen")
{

TEST_CASE("a refused open removes the regular file in the way")
{
	const char* path = "replace_open_refused.tmp";
	makeReadOnly(path, "old");
	CHECK(removeUnwritableFile(path, EACCES));
	CHECK(readText(path).empty());
	FILE* f = fopen(path, "rb");
	CHECK(f == nullptr);
	if (f)
		fclose(f);
	cleanUp(path);
}

TEST_CASE("other failures remove nothing")
{
	const char* path = "replace_open_kept.tmp";
	makeReadOnly(path, "keep");
	CHECK_FALSE(removeUnwritableFile(path, ENOENT));
	CHECK_FALSE(removeUnwritableFile(path, ENOSPC));
	CHECK_FALSE(removeUnwritableFile(nullptr, EACCES));
	CHECK(readText(path) == "keep");
	cleanUp(path);

	// nothing there, and a directory is never removed
	CHECK_FALSE(removeUnwritableFile("replace_open_missing.tmp", EACCES));
	CHECK_FALSE(removeUnwritableFile(".", EACCES));
}

TEST_CASE("fopenReplacing writes over a read-only file")
{
	const char* path = "replace_open_fopen.tmp";
	makeReadOnly(path, "old contents");
	FILE* f = fopenReplacing(path, "wb");
	REQUIRE(f != nullptr);
	fputs("new", f);
	fclose(f);
	CHECK(readText(path) == "new");
	cleanUp(path);
}

TEST_CASE("fopenReplacing leaves a file alone unless the mode truncates")
{
	const char* path = "replace_open_append.tmp";
	makeReadOnly(path, "log");
	if (refusesWrites(path)) {
		CHECK(fopenReplacing(path, "ab") == nullptr);
		CHECK(errno == EACCES);
	}
	FILE* f = fopenReplacing(path, "rb");
	REQUIRE(f != nullptr);
	fclose(f);
	CHECK(readText(path) == "log");
	cleanUp(path);
}

TEST_CASE("fopenReplacing still fails where there is nothing to replace")
{
	CHECK(fopenReplacing("replace_open_no_such_dir/file.tmp", "wb") == nullptr);
}

TEST_CASE("openReplacing writes over a read-only file, only when truncating")
{
	const char* path = "replace_open_open.tmp";
	makeReadOnly(path, "old contents");
	if (refusesWrites(path))
		CHECK(openReplacing(path, _O_RDWR | _O_BINARY, 0) < 0);
	CHECK(readText(path) == "old contents");

	const int fd = openReplacing(path, _O_CREAT | _O_TRUNC | _O_BINARY | _O_RDWR, _S_IREAD | _S_IWRITE);
	REQUIRE(fd >= 0);
	CHECK(_write(fd, "new", 3) == 3);
	_close(fd);
	CHECK(readText(path) == "new");
	cleanUp(path);
}

TEST_CASE("File::create and a File opened for CREATE write over a read-only file")
{
	// saves, in-mission saves and options all go through these two
	char path[] = "replace_open_file.tmp";
	makeReadOnly(path, "old save");
	{
		File file;
		REQUIRE(file.create(path) == NO_ERR);
		file.write((MemoryPtr) "new save", 8);
		file.close();
	}
	CHECK(readText(path) == "new save");

	REQUIRE(_chmod(path, _S_IREAD) == 0);
	{
		File file;
		REQUIRE(file.open(path, CREATE) == NO_ERR);
		file.write((MemoryPtr) "again", 5);
		file.close();
	}
	CHECK(readText(path) == "again");
	cleanUp(path);
}

} // TEST_SUITE
