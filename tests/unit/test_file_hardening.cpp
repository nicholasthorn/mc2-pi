// tests/unit/test_file_hardening.cpp
//
// Malformed or hostile input to the File family is refused, never read past
// its buffer. Ported from mc2-vulkan-remastered (c5bc87466), where each case
// came with a fix that our files lacked:
//   RAM seek relative to the file           test_file_inifile.cpp, 3b8fa9ae4
//   negative packet index                   test_file_inifile.cpp, 7102e4824
//   RAM reads bounded by the image          test_file_inifile.cpp, a770b3298
//   child closed after its parent is gone   test_file_family_contract.cpp FC6, b2c53f243
//   packet header claiming too many packets test_file_family_contract.cpp FC7, b2c53f243

#include "doctest.h"

#include "file.h"
#include "packet.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{

// Lowercase on purpose: File::open lowercases a path before it reaches the OS.
std::string scratch (const char *name)
{
	return std::string("fhd_scratch_") + name;
}

void writeBytes (const std::string &path, const void *bytes, size_t n)
{
	FILE *f = fopen(path.c_str(), "wb");
	REQUIRE(f != nullptr);
	REQUIRE(fwrite(bytes, 1, n, f) == n);
	fclose(f);
}

} // namespace

TEST_SUITE("FileHardening")
{

TEST_CASE("RAM seek is relative to each file after reads")
{
	char a[] = "abcdef", b[] = "uvwxyz";
	File first, second;
	REQUIRE(first.open(a, 6) == NO_ERR);
	REQUIRE(second.open(b, 6) == NO_ERR);
	REQUIRE(first.seek(1, SEEK_SET) == NO_ERR);
	unsigned char byte = 0;
	REQUIRE(first.read(&byte, 1) == 1);
	REQUIRE(second.seek(4, SEEK_SET) == NO_ERR);
	REQUIRE(first.seek(1, SEEK_CUR) == NO_ERR);
	REQUIRE(first.read(&byte, 1) == 1);
	CHECK(byte == 'd');
}

TEST_CASE("PacketFile rejects a negative packet index instead of reading seekTable[-n]")
{
	const std::string path = scratch("negindex.pak");
	char p0[] = "alpha";
	{
		PacketFile out;
		REQUIRE(out.create(path.c_str()) == NO_ERR);
		out.reserve(1);
		CHECK(out.writePacket(0, (MemoryPtr)p0, sizeof(p0)) == (int)sizeof(p0));
		out.close();
	}
	{
		PacketFile in;
		REQUIRE(in.open(path.c_str()) == NO_ERR);
		CHECK(in.readPacketOffset(-1) == -1);
		CHECK(in.readPacketOffset(-1000) == -1);
		CHECK(in.seekPacket(-1) == PACKET_OUT_OF_RANGE);
		CHECK(in.seekPacket(-7) == PACKET_OUT_OF_RANGE);
		REQUIRE(in.seekPacket(0) == NO_ERR);		// a valid index still works afterwards
		CHECK(in.getPacketSize() == (int)sizeof(p0));
		in.close();
	}
	remove(path.c_str());
}

TEST_CASE("RAM reads cannot escape the supplied image")
{
	char bytes[] = {1, 2, 3};
	File ram;
	REQUIRE(ram.open(bytes, 3) == NO_ERR);
	unsigned char out[8] = {};
	CHECK(ram.read(out, -1) == 0);
	CHECK(ram.read(100, out, 4) == 0);
	CHECK(ram.read(out, 8) == 3);
	CHECK(ram.readByte() == 0);
	CHECK(ram.readInt() == 0);
	CHECK(ram.getLogicalPosition() == 3);
	ram.seek(2);
	CHECK(ram.readInt() == 0);			// a partial value is no value
	CHECK(ram.getLogicalPosition() == 3);
}

TEST_CASE("a child closed after its parent was destroyed does not touch the parent")
{
	const std::string path = scratch("orphan.bin");
	writeBytes(path, "0123456789", 10);

	File child;
	{
		File parent;
		REQUIRE(parent.open(path.c_str()) == NO_ERR);
		REQUIRE(child.open(&parent, 4) == NO_ERR);
		// The parent closes (and so closes the child) and goes out of
		// scope; the child's own close, then its destructor, run later
		// (ASan: no use after scope).
		parent.close();
	}
	child.close();
	CHECK(child.getParent() == nullptr);

	remove(path.c_str());
}

TEST_CASE("closing a RAM child frees its image")
{
	const std::string path = scratch("ramchild.bin");
	writeBytes(path, "0123456789", 10);

	File parent;
	REQUIRE(parent.open(path.c_str()) == NO_ERR);
	File child;
	// numChild -1: the child reads its bytes into its own image
	REQUIRE(child.open(&parent, 4, -1) == NO_ERR);
	REQUIRE(child.isOpen());

	char out[4] = {};
	CHECK(child.read((MemoryPtr)out, 4) == 4);
	CHECK(memcmp(out, "0123", 4) == 0);

	// The image is the child's own: closing it frees it (ASan: no leak)
	// and leaves the child closed.
	child.close();
	CHECK_FALSE(child.isOpen());
	CHECK(child.getParent() == nullptr);

	parent.close();
	remove(path.c_str());
}

TEST_CASE("a packet file whose header claims more packets than the file holds is refused")
{
	const std::string path = scratch("lying.pak");
	// version, first-packet offset 0x7FFFFFF8 (claims about 536 million
	// packets), and 8 more bytes: 16 bytes in all.
	const unsigned char bytes[16] = {0xCE, 0xFA, 0xED, 0xFE, 0xF8, 0xFF, 0xFF, 0x7F, 0, 0, 0, 0, 0, 0, 0, 0};
	writeBytes(path, bytes, sizeof(bytes));

	PacketFile in;
	CHECK(in.open(path.c_str()) == PACKET_OUT_OF_RANGE);
	CHECK(in.getNumPackets() == 0);
	in.close();

	// A negative offset gives a negative count.
	const unsigned char negative[16] = {0xCE, 0xFA, 0xED, 0xFE, 0xF0, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0};
	writeBytes(path, negative, sizeof(negative));
	PacketFile in2;
	CHECK(in2.open(path.c_str()) == PACKET_OUT_OF_RANGE);
	CHECK(in2.getNumPackets() == 0);
	in2.close();

	remove(path.c_str());
}

} // TEST_SUITE("FileHardening")
