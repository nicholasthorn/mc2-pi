// tests/unit/test_file_family.cpp
//
// What the File family (File, FitIniFile, PacketFile) promises its callers:
// names, children, borrowed buffers, reopening, line reads and the FIT number
// readers. Ported from mc2-vulkan-remastered (c5bc87466):
// tests/unit/test_file_family_contract.cpp (FC1 to FC5, FC8, the line-read
// capacity case), test_file_inifile.cpp (two RAM-image cases) and
// test_fit_number.cpp. Their API differs in places (FitIniFile::open on a
// buffer, mc2::fit::textToLong); those cases go through a memory File parent
// and the protected FitIniFile readers instead.

#include "doctest.h"

#include "file.h"
#include "inifile.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{

// Lowercase on purpose: File::open lowercases a path before it reaches the OS.
std::string scratch (const char *name)
{
	return std::string("ffc_scratch_") + name;
}

void writeBytes (const std::string &path, const char *bytes, size_t n)
{
	File out;
	REQUIRE(out.create(path.c_str()) == NO_ERR);
	REQUIRE(out.write((MemoryPtr)bytes, n) == (long)n);
	out.close();
}

// The FIT number readers are protected members.
struct FitProbe : FitIniFile
{
	using FitIniFile::textToFloat;
	using FitIniFile::textToLong;
	using FitIniFile::textToULong;
};

} // namespace

TEST_SUITE("FileFamily")
{

TEST_CASE("FC1 the name is null while closed and the opened path while open")
{
	const std::string path = scratch("name.bin");
	writeBytes(path, "0123456789", 10);

	File f;
	CHECK(f.getFilename() == nullptr);
	REQUIRE(f.open(path.c_str()) == NO_ERR);
	REQUIRE(f.getFilename() != nullptr);
	CHECK(std::string(f.getFilename()) == path);
	CHECK(f.getLength() == 10);
	f.close();
	CHECK(f.getFilename() == nullptr);
	CHECK(!f.isOpen());

	remove(path.c_str());
}

TEST_CASE("FC2 a child reads its parent's bytes, shares its name and is closed with it")
{
	const std::string path = scratch("child.bin");
	writeBytes(path, "ABCDEFGHIJ", 10);

	File parent;
	REQUIRE(parent.open(path.c_str()) == NO_ERR);
	parent.seek(2);

	File child;
	REQUIRE(child.open(&parent, 4) == NO_ERR);
	CHECK(child.getParent() == &parent);
	REQUIRE(child.getFilename() != nullptr);
	CHECK(std::string(child.getFilename()) == path);

	unsigned char got[5] = {0};
	CHECK(child.read(got, 4) == 4);
	CHECK(memcmp(got, "CDEF", 4) == 0);

	// Closing the parent first closes every child that is still open.
	parent.close();
	CHECK(!child.isOpen());
	child.close();

	remove(path.c_str());
}

TEST_CASE("FC3 closing a file opened on a caller's buffer leaves the buffer alone")
{
	char buffer[] = "caller-owned bytes";
	const size_t n = sizeof(buffer) - 1;

	File f;
	REQUIRE(f.open(buffer, (int)n) == NO_ERR);

	char got[8] = {0};
	CHECK(f.read((MemoryPtr)got, 6) == 6);
	CHECK(memcmp(got, "caller", 6) == 0);
	f.close();

	CHECK(std::string(buffer) == "caller-owned bytes");
}

TEST_CASE("FC4 a closed file opens again and reports the new name")
{
	const std::string a = scratch("again_a.bin");
	const std::string b = scratch("again_b.bin");
	writeBytes(a, "aaaa", 4);
	writeBytes(b, "bbbbbbbb", 8);

	File f;
	REQUIRE(f.open(a.c_str()) == NO_ERR);
	CHECK(std::string(f.getFilename()) == a);
	f.close();
	REQUIRE(f.open(b.c_str()) == NO_ERR);
	CHECK(std::string(f.getFilename()) == b);
	CHECK(f.getLength() == 8);
	f.close();

	remove(a.c_str());
	remove(b.c_str());
}

TEST_CASE("FC4b a closed file reopened on a missing path reports a miss, not a phantom open")
{
	const std::string a = scratch("miss_a.bin");
	writeBytes(a, "aaaa", 4);

	File f;
	REQUIRE(f.open(a.c_str()) == NO_ERR);
	f.close();
	CHECK(f.open("ffc_scratch_does_not_exist.bin") != NO_ERR);
	CHECK(!f.isOpen());

	remove(a.c_str());
}

TEST_CASE("FC5 a parent holds its default 50 children and a closed child frees its slot")
{
	const std::string path = scratch("many.bin");
	writeBytes(path, "0123456789", 10);

	File parent;
	REQUIRE(parent.open(path.c_str()) == NO_ERR);

	File children[51];
	for (int i = 0; i < 50; i++)
		REQUIRE(children[i].open(&parent, 1) == NO_ERR);
	// The 51st child does not fit.
	CHECK(children[50].open(&parent, 1) != NO_ERR);

	children[7].close();
	CHECK(children[50].open(&parent, 1) == NO_ERR);

	parent.close();
	for (File &c : children)
		c.close();

	remove(path.c_str());
}

TEST_CASE("FC8 a fit file with no blocks opens and finds no block")
{
	char text[] = "FITini\r\n\r\nFITend\r\n";
	File mem;
	REQUIRE(mem.open(text, (int)(sizeof(text) - 1)) == NO_ERR);
	FitIniFile fit;
	REQUIRE(fit.open(&mem, sizeof(text) - 1) == NO_ERR);
	CHECK(fit.seekBlock("Anything") != NO_ERR);
	fit.close();
	mem.close();
}

TEST_CASE("File line read reserves its terminator at capacity")
{
	for (int length : {0, 7, 8, 9, 8192})
	{
		CAPTURE(length);
		std::string image((size_t)length, 'x');
		image += '\n';
		File file;
		REQUIRE(file.open(&image[0], (int)image.size()) == NO_ERR);
		unsigned char out[10] = {};
		out[8] = out[9] = 0x5a;
		const long consumed = std::min(length + 1, 7);
		CHECK(file.readLineEx(out, 8) == consumed + 1);
		CHECK((long)file.getLogicalPosition() == consumed);
		CHECK(out[consumed] == 0);
		CHECK(out[8] == 0x5a);
		CHECK(out[9] == 0x5a);
	}
}

TEST_CASE("RAM line with a final delimiter stops at EOF")
{
	char text[] = {'a', '\r'};
	File file;
	REQUIRE(file.open(text, sizeof text) == NO_ERR);
	unsigned char line[8] = {};
	CHECK(file.readLine(line, 7) == 2);
	CHECK(std::strcmp(reinterpret_cast<char *>(line), "a") == 0);
	CHECK(file.getLogicalPosition() == sizeof text);
}

TEST_CASE("File::open(buffer,len) rejects NULL / empty input")
{
	File f;
	CHECK(f.open((const char *)NULL, 16) != NO_ERR);
	char dummy[4] = "x";
	CHECK(f.open(dummy, 0) != NO_ERR);
}

// The FIT number readers: the divergences from a strtol reading that stock
// and mod data depend on.
TEST_CASE("FIT numbers: a decimal value followed by a comment that holds 0x reads the comment's hex")
{
	FitProbe fit;
	CHECK(fit.textToLong("7 // 0xff") == 255);
	CHECK(fit.textToULong("7 // 0xff") == 255ul);
}

TEST_CASE("FIT numbers: 0x followed by a non-hex character reads 0")
{
	FitProbe fit;
	CHECK(fit.textToLong("0x-1") == 0);
	CHECK(fit.textToULong("0x-1") == 0ul);
}

TEST_CASE("FIT numbers: an uppercase 0X is not hex, the decimal reader stops at the X")
{
	FitProbe fit;
	CHECK(fit.textToLong("0X16") == 0);
	CHECK(fit.textToULong("0X16") == 0ul);
}

TEST_CASE("FIT numbers: plain values read as before")
{
	FitProbe fit;
	CHECK(fit.textToLong("42") == 42);
	CHECK(fit.textToULong("0x1F") == 31ul);
	CHECK(fit.textToFloat("2.5") == doctest::Approx(2.5f));
	CHECK(fit.textToFloat("0x1p3") == doctest::Approx(8.0f));	// atof reads C99 hex floats
}

} // TEST_SUITE("FileFamily")
