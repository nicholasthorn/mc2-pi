// tests/unit/test_memorystream.cpp
//
// Stuff::MemoryStream and DynamicMemoryStream, the byte streams that MLR
// meshes, gosFX effects and notation files load through.
//
// Ported from mc2-vulkan-remastered tests/unit/test_memorystream.cpp
// (c5bc87466). Two of the cases pin fixes that came over in the back-port
// PR (#211): ReadBytes past the end zero-fills and stops (remaster
// 12a2a843c; the check sat under _ARMOR, which no build defines), and a
// DynamicMemoryStream grows when written through a MemoryStream reference
// (remaster f8b556bd1; its WriteBytes took a DWORD and so did not override
// the size_t virtual on 64-bit). Their std::vector payload cases test the
// remaster's replacement of DynamicArrayOf, which we do not have.

#include "doctest.h"

#include "stuff/stuff.hpp"

#include <cstring>

namespace
{

// Stuff's class registry, as Stuff::InitializeClasses sets it up for the game
struct StreamClasses
{
	StreamClasses()
	{
		Stuff::RegisteredClass::InitializeClass();
		Stuff::MemoryStream::InitializeClass();
	}
	~StreamClasses()
	{
		Stuff::MemoryStream::TerminateClass();
		Stuff::RegisteredClass::TerminateClass();
	}
};

} // namespace

TEST_SUITE("MemoryStream")
{

TEST_CASE("ReadBytes returns the stream's bytes and advances")
{
	StreamClasses classes;
	unsigned char src[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	Stuff::MemoryStream ms(src, sizeof(src));

	unsigned char out[4] = {0};
	ms.ReadBytes(out, 4);
	CHECK(std::memcmp(out, src, 4) == 0);
	CHECK(ms.GetBytesRemaining() == 4);

	ms.ReadBytes(out, 4);		// exactly what is left: no zero fill
	CHECK(std::memcmp(out, src + 4, 4) == 0);
	CHECK(ms.GetBytesRemaining() == 0);
}

TEST_CASE("ReadBytes past the end zero-fills the missing tail and stops at the end")
{
	StreamClasses classes;
	unsigned char src[3] = {0xAA, 0xBB, 0xCC};
	Stuff::MemoryStream ms(src, sizeof(src));

	unsigned char out[8];
	std::memset(out, 0x5A, sizeof(out));
	ms.ReadBytes(out, sizeof(out));		// asks for 8, only 3 exist
	CHECK(out[0] == 0xAA);
	CHECK(out[1] == 0xBB);
	CHECK(out[2] == 0xCC);
	for (int i = 3; i < 8; ++i)
		CHECK(out[i] == 0);
	CHECK(ms.GetBytesRemaining() == 0);

	std::memset(out, 0x5A, sizeof(out));
	ms.ReadBytes(out, 4);		// nothing left at all
	for (int i = 0; i < 4; ++i)
		CHECK(out[i] == 0);
	CHECK(out[4] == 0x5A);		// and nothing beyond the request is touched
}

TEST_CASE("DynamicMemoryStream born small grows on writes through a MemoryStream reference")
{
	StreamClasses classes;
	Stuff::DynamicMemoryStream grown(5);	// as NotationFile builds a nested page
	Stuff::MemoryStream &base = grown;
	unsigned char chunk[100];
	for (int i = 0; i < 10; ++i)
	{
		std::memset(chunk, i + 1, sizeof(chunk));
		base.WriteBytes(chunk, sizeof(chunk));
	}
	base << "tail";
	CHECK(grown.GetBytesUsed() == 1004);
	CHECK(grown.GetBufferSize() >= 1004);
	grown.Rewind();
	const unsigned char *bytes = static_cast<const unsigned char *>(grown.GetPointer());
	for (int i = 0; i < 10; ++i)
		CHECK(bytes[i * 100] == i + 1);
	CHECK(std::memcmp(bytes + 1000, "tail", 4) == 0);
}

TEST_CASE("DynamicMemoryStream copy owns its own bytes; a borrowed buffer is never freed by the stream")
{
	StreamClasses classes;
	Stuff::DynamicMemoryStream original(4);
	const unsigned char abcd[4] = {'a', 'b', 'c', 'd'};
	original.WriteBytes(abcd, 4);
	{
		Stuff::DynamicMemoryStream copy(original);	// deep copy: a buffer of its own
		CHECK(copy.GetBytesUsed() == 4);
		CHECK(copy.GetPointer() != original.GetPointer());
		copy.Rewind();
		CHECK(std::memcmp(copy.GetPointer(), abcd, 4) == 0);
	}	// the copy's buffer goes here; the original must still read back
	original.Rewind();
	CHECK(std::memcmp(original.GetPointer(), abcd, 4) == 0);

	unsigned char borrowed[16] = {7, 7, 7, 7};
	{
		Stuff::DynamicMemoryStream view(borrowed, sizeof(borrowed));
		CHECK(view.GetPointer() == borrowed);
		const unsigned char nine = 9;
		view.WriteBytes(&nine, 1);
	}	// not owned: the array outlives the stream, changed only by the write
	CHECK(borrowed[0] == 9);
	CHECK(borrowed[1] == 7);
}

TEST_CASE("WriteSwappedBytes and ReadSwappedBytes round-trip")
{
	StreamClasses classes;
	unsigned char buf[4] = {0};
	Stuff::MemoryStream ms(buf, sizeof(buf));
	const unsigned char in[4] = {1, 2, 3, 4};
	ms.WriteSwappedBytes(in, 4);
	CHECK(buf[0] == 4);
	CHECK(buf[3] == 1);
	ms.Rewind();
	unsigned char out[4] = {0};
	ms.ReadSwappedBytes(out, 4);
	CHECK(std::memcmp(out, in, 4) == 0);
}

// Remaster d774cd98c: a fixed stream's write that does not fit is dropped,
// and the pointer never leaves the buffer. Mem_Copy is a plain memcpy when
// _ARMOR is off, so the old write ran past the end.
TEST_CASE("WriteBytes that does not fit is dropped and touches nothing")
{
	StreamClasses classes;
	unsigned char buf[8];
	std::memset(buf, 0x5A, sizeof(buf));
	Stuff::MemoryStream ms(buf, 4);		// the stream owns only the first 4
	const unsigned char in[6] = {1, 2, 3, 4, 5, 6};

	ms.WriteBytes(in, 6);
	CHECK(ms.GetBytesUsed() == 0);
	for (int i = 0; i < 8; ++i)
		CHECK(buf[i] == 0x5A);

	ms.WriteBytes(in, 4);		// exactly what fits
	CHECK(ms.GetBytesRemaining() == 0);
	CHECK(buf[3] == 4);
	CHECK(buf[4] == 0x5A);
}

TEST_CASE("SetPointer and RewindPointer stay inside the stream")
{
	StreamClasses classes;
	unsigned char buf[8] = {0};
	Stuff::MemoryStream ms(buf, sizeof(buf));

	ms.SetPointer(static_cast<DWORD>(100));
	CHECK(ms.GetBytesUsed() == 8);
	CHECK(ms.GetBytesRemaining() == 0);

	ms.SetPointer(static_cast<DWORD>(3));
	ms.RewindPointer(10);		// more than has been passed
	CHECK(ms.GetBytesUsed() == 0);
	CHECK(ms.GetPointer() == buf);
}

// Remaster 1d850c507: a saved string's length is file data. 0xFFFFFFFF
// wrapped to new char[0] and the read ran past it; a length longer than the
// stream allocated what the stream could never fill.
TEST_CASE("MString read refuses a length the stream cannot hold")
{
	StreamClasses classes;
	unsigned char buf[12] = {0xFF, 0xFF, 0xFF, 0xFF, 'a', 'b', 'c', 0, 0, 0, 0, 0};
	Stuff::MemoryStream wrap(buf, sizeof(buf));
	Stuff::MString s;
	MemoryStreamIO::Read(&wrap, &s);
	CHECK(s.GetLength() == 0);

	const uint32_t tooLong = 100;
	std::memcpy(buf, &tooLong, sizeof(tooLong));
	Stuff::MemoryStream longer(buf, sizeof(buf));
	MemoryStreamIO::Read(&longer, &s);
	CHECK(s.GetLength() == 0);

	const uint32_t three = 3;		// "abc" and its terminator: read
	std::memcpy(buf, &three, sizeof(three));
	Stuff::MemoryStream good(buf, sizeof(buf));
	MemoryStreamIO::Read(&good, &s);
	CHECK(s == "abc");
}

// A DynamicMemoryStream over a buffer it does not own cannot grow:
// AllocateBytes only grows an owned one, so the copy ran past the end.
TEST_CASE("DynamicMemoryStream over a borrowed buffer drops a write that does not fit")
{
	StreamClasses classes;
	unsigned char buf[8];
	std::memset(buf, 0x5A, sizeof(buf));
	Stuff::DynamicMemoryStream ms(buf, 4, 0);	// borrows the first 4
	const unsigned char in[6] = {1, 2, 3, 4, 5, 6};

	ms.WriteBytes(in, 6);
	for (int i = 0; i < 8; ++i)
		CHECK(buf[i] == 0x5A);

	ms.WriteBytes(in, 4);		// exactly what fits
	CHECK(buf[3] == 4);
	CHECK(buf[4] == 0x5A);
}

TEST_CASE("a refused MString read leaves the string empty, not stale")
{
	StreamClasses classes;
	unsigned char buf[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0};
	Stuff::MemoryStream wrap(buf, sizeof(buf));
	Stuff::MString s = "old";
	MemoryStreamIO::Read(&wrap, &s);
	CHECK(s.GetLength() == 0);
}

} // TEST_SUITE("MemoryStream")
