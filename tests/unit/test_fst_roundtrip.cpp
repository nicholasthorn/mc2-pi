// tests/unit/test_fst_roundtrip.cpp
//
// MINIMAL-VIABLE-HARNESS-2 (TU-2): proves the loose-vs-FST resolution ladder
// end to end with NO new engine TU -- ffile.cpp's create/writeFast and
// fastfile.cpp's registry (FastFileInit/Find/Fini) are already linked by
// MINIMAL-VIABLE-HARNESS-1. This authors a tiny .fst in scratch, registers it,
// and drives File::open through both branches.
//
// THE CONTRACT everything relies on (file.cpp::File::open, READ branch):
//   1. A loose disk file is tried FIRST (_open). Only on INVALID_HANDLE_VALUE
//      does resolution fall through to FastFileFind (the FST).
//   => loose OVERRIDES packed; packed SERVES when loose is absent.
// This was previously untested; the initVariants / mech-CSV / .fit load paths
// all assume it. Pattern doc: docs/testing/minimal-viable-harness.md.
//
// FST authoring path mirrors the makefst tool: create(name,true) ->
// reserve(n) -> writeFast(entryName, buf, len) per entry -> close(). Entries
// are LZ/zlib compressed (compressed=true), matching every stock FST.

#include "doctest.h"

#include "file.h"
#include "ffile.h"
#include "fastfile.h"
#include "inifile.h"
#include "lz.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{

// FST entry keys are stored/looked up lowercase with forward slashes
// (File::open lowercases + '\\'->'/' before FastFileFind; fastfile.cpp uses
// forward-slash keys). Keep the authored key already-normalized so the query
// path matches without surprises. A FLAT name in cwd is used deliberately so
// the loose-override half of the ladder can create the file without needing a
// data/objects/ subtree to exist (FastFileFind imposes no data/ prefix -- that
// gate is mod-search-only, exercised in test_paths_mod.cpp).
const char kFstEntryName[]  = "mvh_scratch_fst_entry.txt";
const char kFstPayload[]    = "packed-from-fst-archive";
const char kLoosePayload[]  = "LOOSE-OVERRIDE-WINS";

std::string scratchPath (const char *name)
{
	std::string p("mvh_scratch_");
	p += name;
	return p;
}

// Read a whole File (loose or FST-backed) into a std::string.
std::string readAll (File &f)
{
	const long len = (long)f.getLength();
	std::string out;
	out.resize(len > 0 ? (size_t)len : 0u);
	if (len > 0)
	{
		f.seek(0);
		f.read((MemoryPtr)&out[0], len);
	}
	return out;
}

// Write a loose disk file with raw CRT (bypasses File so the test controls the
// on-disk state the resolver sees).
void writeLoose (const char *path, const char *data, size_t len)
{
	FILE *fp = fopen(path, "wb");
	REQUIRE(fp != nullptr);
	fwrite(data, 1, len, fp);
	fclose(fp);
}

// One-time-per-case FST registry lifecycle. The engine allocates the
// fastFiles[] array at boot (mechcmd2.cpp); the harness owns it here.
struct FstRegistry
{
	explicit FstRegistry (const char *fstPath)
	{
		maxFastFiles = 4;
		numFastFiles = 0;
		fastFiles = (FastFile **)malloc(sizeof(FastFile *) * maxFastFiles);
		for (long i = 0; i < maxFastFiles; ++i) fastFiles[i] = nullptr;
		ok = FastFileInit(fstPath);
	}
	~FstRegistry ()
	{
		FastFileFini();   // frees fastFiles + closes archives
	}
	bool ok = false;
};

// Author a minimal single-entry FST on disk (compressed, like stock).
void authorFst (const std::string &fstPath, const char *entryName,
                const char *payload, int payloadLen)
{
	FastFile ff;
	REQUIRE(ff.create(fstPath.c_str(), /*compressed=*/true) == NO_ERR);
	REQUIRE(ff.reserve(1) == NO_ERR);
	// writeFast takes a non-const buffer (it may compress in place via a work
	// buffer, but the source is treated read-only here); copy to be safe.
	std::string buf(payload, payload + payloadLen);
	REQUIRE(ff.writeFast(entryName, (void *)buf.data(), payloadLen) == NO_ERR);
	ff.close();
}

// An archive that is only a header: version, then a claimed entry count.
void authorHeaderOnlyFst (const std::string &fstPath, uint32_t numEntries)
{
	FILE *f = fopen(fstPath.c_str(), "wb");
	REQUIRE(f != nullptr);
	const uint32_t version = FASTFILE_VERSION;
	fwrite(&version, 1, sizeof(version), f);
	fwrite(&numEntries, 1, sizeof(numEntries), f);
	fclose(f);
}

} // namespace

TEST_SUITE("FstRoundtrip")
{

TEST_CASE("packed serves when loose absent; loose overrides packed")
{
	const std::string fstPath = scratchPath("archive.fst");
	authorFst(fstPath, kFstEntryName, kFstPayload, (int)strlen(kFstPayload));

	// Make sure no loose file with the entry's name exists from a prior run.
	remove(kFstEntryName);

	// Inner scope so the FstRegistry (and its open FST handle) is destroyed
	// before we remove the .fst file below -- Windows refuses to delete a file
	// that still has an open handle.
	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);

		SUBCASE("FST hit when no loose file exists")
		{
			// Sanity: the registry can find the entry directly.
			long h = -1;
			CHECK(FastFileFind(kFstEntryName, h) != nullptr);

			File f;
			REQUIRE(f.open(kFstEntryName) == NO_ERR);   // resolves via FST branch
			CHECK(readAll(f) == kFstPayload);
			f.close();
		}

		SUBCASE("loose file with the same name overrides the FST entry")
		{
			// Author a loose file at the exact (lowercased) resolve path. File::open
			// lowercases before _open, and the key is already lowercase, so the
			// loose path IS kFstEntryName.
			writeLoose(kFstEntryName, kLoosePayload, strlen(kLoosePayload));

			File f;
			REQUIRE(f.open(kFstEntryName) == NO_ERR);   // loose branch wins
			CHECK(readAll(f) == kLoosePayload);
			f.close();

			// Remove the loose override; resolution must fall back to the FST.
			remove(kFstEntryName);
			File f2;
			REQUIRE(f2.open(kFstEntryName) == NO_ERR);
			CHECK(readAll(f2) == kFstPayload);
			f2.close();
		}
	}

	remove(fstPath.c_str());
	remove(kFstEntryName);
}

TEST_CASE("an FST written on Windows (backslash names) is found with '/' paths")
{
	// Omnitech's (and Windows-built) archives store "data\\tgl\\x.tgl";
	// FastFile::open normalises entry names so '/' lookups find them.
	// Mixed case too: lookups hash the lowercased path.
	const std::string fstPath = scratchPath("archive_bs.fst");
	authorFst(fstPath, "MVH_Scratch_Dir\\Fst_Entry.txt", kFstPayload, (int)strlen(kFstPayload));
	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);
		long h = -1;
		CHECK(FastFileFind("mvh_scratch_dir/fst_entry.txt", h) != nullptr);

		File f;
		REQUIRE(f.open("mvh_scratch_dir/fst_entry.txt") == NO_ERR);
		CHECK(readAll(f) == kFstPayload);
		f.close();
	}
	remove(fstPath.c_str());
}

TEST_CASE("the first of two entries with one name is found, and each of two with one hash")
{
	// elfHash("aq") == elfHash("ba"), so with the same ending these collide.
	const std::string fstPath = scratchPath("archive_index.fst");
	const char* const names[] = { "zz_last.txt", "aq_same.txt", "twice.txt", "ba_same.txt", "twice.txt" };
	REQUIRE(elfHash(names[1]) == elfHash(names[3]));
	{
		FastFile ff;
		REQUIRE(ff.create(fstPath.c_str(), /*compressed=*/true) == NO_ERR);
		REQUIRE(ff.reserve(5) == NO_ERR);
		for (long i = 0; i < 5; ++i)
		{
			char payload[] = "entry 0 entry 0 entry 0";
			REQUIRE(ff.writeFast(names[i], payload, (int)sizeof(payload)) == NO_ERR);
		}
		// an archive being written is searched as well
		CHECK(ff.openFast(elfHash("twice.txt"), "twice.txt") == 2);
		ff.close();
	}
	{
		FastFile ff;
		REQUIRE(ff.open(fstPath.c_str()) == NO_ERR);
		CHECK(ff.openFast(elfHash("zz_last.txt"), "zz_last.txt") == 0);
		CHECK(ff.openFast(elfHash("aq_same.txt"), "aq_same.txt") == 1);
		CHECK(ff.openFast(elfHash("ba_same.txt"), "ba_same.txt") == 3);
		CHECK(ff.openFast(elfHash("twice.txt"), "twice.txt") == 2);
		CHECK(ff.openFast(elfHash("missing.txt"), "missing.txt") == -1);
		// the right hash under another name is not a match
		CHECK(ff.openFast(elfHash("twice.txt"), "missing.txt") == -1);
		ff.close();
		CHECK(ff.openFast(elfHash("twice.txt"), "twice.txt") == -1);
	}
	remove(fstPath.c_str());
}

TEST_CASE("a FIT stored in an FST opens through a FitIniFile parent")
{
	// How ObjectTypeManager hands a mod's type .fit to ObjectType::init when
	// the .fit came from an archive: the FST entry is the parent.
	static const char fit[] =
		"FITini\r\n\r\n[ObjectClass]\r\nl ObjectTypeNum = 3\r\n\r\nFITend\r\n";
	const std::string fstPath = scratchPath("archive_fit.fst");
	authorFst(fstPath, "mvh_scratch_type.fit", fit, (int)strlen(fit));
	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);
		File f;
		REQUIRE(f.open("mvh_scratch_type.fit") == NO_ERR);
		REQUIRE((f.getMemoryView() != NULL));

		FitIniFile ini;
		// a size past the image is clamped to it
		REQUIRE(ini.open(&f, (unsigned long)f.getLength() + 100) == NO_ERR);
		REQUIRE(ini.seekBlock("ObjectClass") == NO_ERR);
		long typeNum = 0;
		CHECK(ini.readIdLong("ObjectTypeNum", typeNum) == NO_ERR);
		CHECK(typeNum == 3);
		ini.close();
		f.close();
	}
	remove(fstPath.c_str());
}

TEST_CASE("fileExists reports loose (1) vs FST (2) tiers")
{
	// fileExists() encodes the same ladder as a destination bitmask:
	//   loose/hard-drive => bit 1, FastFile => bit 2.
	const std::string fstPath = scratchPath("archive2.fst");
	authorFst(fstPath, kFstEntryName, kFstPayload, (int)strlen(kFstPayload));
	remove(kFstEntryName);

	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);

		// No loose file: fileExists sees it only in the FST => tier 2.
		CHECK(fileExists(kFstEntryName) == 2);

		// Add a loose copy: now the hard-drive tier (1) short-circuits first.
		writeLoose(kFstEntryName, kLoosePayload, strlen(kLoosePayload));
		CHECK(fileExists(kFstEntryName) == 1);
	}

	remove(kFstEntryName);
	remove(fstPath.c_str());
}

TEST_CASE("LZDecomp stops at destLen instead of overflowing")
{
	// A cached terrain .txm built at TerrainTextureRes 256 (256 KB) decoded
	// into a buffer for 64 (16 KB) used to overflow it.
	std::string src(40000, 'x');
	for (size_t i = 0; i < src.size(); i += 7)
		src[i] = (char)('a' + (i % 26));
	std::string packed(src.size() * 2 + 64, '\0');
	const size_t packedLen = LZCompress((MemoryPtr)&packed[0], (MemoryPtr)&src[0], src.size());
	REQUIRE(packedLen > 0);

	std::string out(src.size() + 16, '#');
	CHECK(LZDecomp((MemoryPtr)&out[0], (MemoryPtr)&packed[0], packedLen, src.size()) == src.size());
	CHECK(out.compare(0, src.size(), src) == 0);

	std::string tooSmall(20016, '#');
	CHECK(LZDecomp((MemoryPtr)&tooSmall[0], (MemoryPtr)&packed[0], packedLen, 20000) == 0);
	for (size_t i = 20000; i < tooSmall.size(); i++)
		REQUIRE(tooSmall[i] == '#');

	// no limit given: the old behaviour
	CHECK(LZDecomp((MemoryPtr)&out[0], (MemoryPtr)&packed[0], packedLen) == src.size());
}

TEST_CASE("an FST claiming more entries than it holds is refused")
{
	const std::string fstPath = scratchPath("corrupt.fst");
	uint32_t claimed = 3;
	SUBCASE("a few") { claimed = 3; }
	SUBCASE("too many to allocate") { claimed = 0xFFFFFFFFu; }
	authorHeaderOnlyFst(fstPath, claimed);

	{
		FastFile ff;
		CHECK(ff.open(fstPath.c_str()) == READ_PAST_EOF_ERR);
		CHECK(ff.getNumFiles() == 0);
	}
	{
		FstRegistry reg(fstPath.c_str());
		CHECK_FALSE(reg.ok);
		CHECK(numFastFiles == 0);
	}
	remove(fstPath.c_str());
}

TEST_CASE("an FST cut off inside its header is refused")
{
	const std::string fstPath = scratchPath("truncated.fst");
	size_t bytes = 6;
	SUBCASE("in the entry count") { bytes = 6; }
	SUBCASE("in the version") { bytes = 2; }
	FILE *f = fopen(fstPath.c_str(), "wb");
	REQUIRE(f != nullptr);
	const uint32_t header[2] = { FASTFILE_VERSION, 0x01010101u };
	fwrite(header, 1, bytes, f);
	fclose(f);

	{
		FastFile ff;
		CHECK(ff.open(fstPath.c_str()) == READ_PAST_EOF_ERR);
		CHECK(ff.getNumFiles() == 0);
	}
	{
		FstRegistry reg(fstPath.c_str());
		CHECK_FALSE(reg.ok);
		CHECK(numFastFiles == 0);
	}
	remove(fstPath.c_str());
}

TEST_CASE("an FST with no entries still opens")
{
	const std::string fstPath = scratchPath("empty.fst");
	authorHeaderOnlyFst(fstPath, 0);
	{
		FastFile ff;
		CHECK(ff.open(fstPath.c_str()) == NO_ERR);
		CHECK(ff.getNumFiles() == 0);
	}
	remove(fstPath.c_str());
}

TEST_CASE("readFastRAW refuses a buffer smaller than the entry")
{
	const std::string fstPath = scratchPath("raw_small.fst");
	authorFst(fstPath, kFstEntryName, kFstPayload, (int)strlen(kFstPayload));
	{
		FastFile ff;
		REQUIRE(ff.open(fstPath.c_str()) == NO_ERR);
		const long entry = ff.openFast(elfHash(kFstEntryName), kFstEntryName);
		REQUIRE(entry >= 0);
		REQUIRE(ff.lzSizeFast(entry) > 1);

		char tiny[2] = { 'x', 'y' };
		CHECK(ff.readFastRAW(entry, tiny, 1) == 0);
		CHECK(tiny[0] == 'x');
		CHECK(tiny[1] == 'y');

		// the size it asks for still works
		std::string whole((size_t)ff.lzSizeFast(entry), '\0');
		CHECK(ff.readFastRAW(entry, &whole[0], (DWORD)whole.size()) == ff.lzSizeFast(entry));
	}
	remove(fstPath.c_str());
}

// Where there is no dialog (Linux, Pi), MessageBox answers neither OK nor Cancel,
// so the retry loops must give up instead of spinning. On Windows these paths
// open a real dialog, which would block the tests.
#ifndef PLATFORM_WINDOWS
TEST_CASE("a missing FST is refused, not retried for ever")
{
	const std::string fstPath = scratchPath("not_there.fst");
	remove(fstPath.c_str());
	{
		FastFile ff;
		CHECK(ff.open(fstPath.c_str()) == FILE_NOT_FOUND_ERR);
		CHECK(ff.getNumFiles() == 0);
	}
	{
		FstRegistry reg(fstPath.c_str());
		CHECK_FALSE(reg.ok);
		CHECK(numFastFiles == 0);
	}
}

TEST_CASE("a file on no CD is not found, not retried for ever")
{
	Environment.checkCDForFiles = true;
	File f;
	CHECK(f.open(scratchPath("not_on_any_cd.txt").c_str()) == 2);
	Environment.checkCDForFiles = false;
}

TEST_CASE("an FST cut off before its data reads nothing, not retried for ever")
{
	const std::string fstPath = scratchPath("no_data.fst");
	authorFst(fstPath, kFstEntryName, kFstPayload, (int)strlen(kFstPayload));

	// keep the version, the count and the one entry; drop the data after them
	std::string head(8 + sizeof(FILEENTRY), '\0');
	FILE *in = fopen(fstPath.c_str(), "rb");
	REQUIRE(in != nullptr);
	REQUIRE(fread(&head[0], 1, head.size(), in) == head.size());
	fclose(in);
	FILE *out = fopen(fstPath.c_str(), "wb");
	REQUIRE(out != nullptr);
	fwrite(head.data(), 1, head.size(), out);
	fclose(out);

	{
		FastFile ff;
		REQUIRE(ff.open(fstPath.c_str()) == NO_ERR);
		const long entry = ff.openFast(elfHash(kFstEntryName), kFstEntryName);
		REQUIRE(entry >= 0);
		char buf[256];
		CHECK(ff.readFast(entry, buf, sizeof(buf)) == 0);
		CHECK(ff.readFastRAW(entry, buf, sizeof(buf)) == 0);
	}
	{
		// File::open reads the whole entry: no data must not look like a file
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);
		remove(kFstEntryName);
		File f;
		CHECK(f.open(kFstEntryName) == READ_PAST_EOF_ERR);
	}
	remove(fstPath.c_str());
}
#endif

// Ported from mc2-vulkan-remastered tests/unit/test_fst_roundtrip.cpp
// (c5bc87466): mixed-case backslash names in the archive, the multi-entry
// table and an explicit teardown.
TEST_CASE("legacy archive keys resolve canonically without rewriting the archive")
{
	const std::string fstPath = scratchPath("legacy_keys.fst");
	const char packedName[] = "DaTa\\ArT\\mvh_scratch_legacy_key.txt";
	const char canonicalName[] = "data/art/mvh_scratch_legacy_key.txt";
	authorFst(fstPath, packedName, kFstPayload, (int)strlen(kFstPayload));
	const auto archiveBytes = [&] {
		std::string out;
		FILE *f = fopen(fstPath.c_str(), "rb");
		REQUIRE(f != nullptr);
		char buf[256];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
			out.append(buf, n);
		fclose(f);
		return out;
	};
	const std::string before = archiveBytes();
	{
		FstRegistry registry(fstPath.c_str());
		REQUIRE(registry.ok);
		CHECK(fileExists(canonicalName) == 2);
		File file;
		REQUIRE(file.open(canonicalName) == NO_ERR);
		CHECK(readAll(file) == kFstPayload);
		file.close();
		File variant;
		REQUIRE(variant.open("DATA\\ART\\MVH_SCRATCH_LEGACY_KEY.TXT") == NO_ERR);
		CHECK(readAll(variant) == kFstPayload);
	}
	CHECK(archiveBytes() == before);
	remove(fstPath.c_str());
}

TEST_CASE("multi-entry archive: reserve writes the whole table, writeFast one entry")
{
	const char *names[] = {"mvh_scratch_fst_a.txt", "mvh_scratch_fst_b.txt",
	                       "mvh_scratch_fst_c.txt", "mvh_scratch_fst_d.txt"};
	const char *payloads[] = {kFstPayload, "second-entry-payload", "third", "fourth-entry-payload"};
	const int count = 4;
	const std::string fstPath = scratchPath("archive4.fst");

	{
		FastFile ff;
		REQUIRE(ff.create(fstPath.c_str(), /*compressed=*/true) == NO_ERR);
		REQUIRE(ff.reserve(count) == NO_ERR);
		REQUIRE(ff.getNumFiles() == count);
		for (int i = 0; i < count; ++i)
			CHECK(ff.getFilesInfo()[i].inuse == FALSE);
		for (int i = 0; i < count; ++i) {
			std::string buf(payloads[i]);
			REQUIRE(ff.writeFast(names[i], (void *)buf.data(), (int)buf.size()) == NO_ERR);
		}
		ff.close();
	}

	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);
		for (int i = 0; i < count; ++i) {
			long h = -1;
			FastFile *ff = FastFileFind(names[i], h);
			REQUIRE(ff != nullptr);
			const long len = ff->sizeFast(h);
			REQUIRE(len == (long)strlen(payloads[i]));
			std::string got((size_t)len, '\0');
			REQUIRE(ff->readFast(h, &got[0], (DWORD)len) == len);
			CHECK(got == payloads[i]);
			ff->closeFast(h);
		}
	}

	remove(fstPath.c_str());
}

TEST_CASE("explicit archive teardown follows borrower close and permits reinitialization")
{
	const std::string path = scratchPath("explicit_teardown.fst");
	remove(kFstEntryName);
	authorFst(path, kFstEntryName, kFstPayload, (int)strlen(kFstPayload));
	for (int cycle = 0; cycle < 2; ++cycle)
	{
		FstRegistry registry(path.c_str());
		REQUIRE(registry.ok);
		REQUIRE(numFastFiles == 1);
		{
			File borrower;
			REQUIRE(borrower.open(kFstEntryName) == NO_ERR);
			CHECK(readAll(borrower) == kFstPayload);
			borrower.close();
		}
		FastFileFini();
		CHECK(fastFiles == nullptr);
		CHECK(numFastFiles == 0);
		// The registry's destructor calls Fini again, as repeated shutdown may.
	}
	remove(path.c_str());
}

// Ported from mc2-vulkan-remastered tests/unit/test_fst_roundtrip.cpp
// (c5bc87466, fix abbc6afc8): an entry claiming 1.25 GB is refused before
// File::open allocates it, and its archive slot is released.
TEST_CASE("an FST entry whose uncompressed size is implausible is rejected and released")
{
	const std::string fstPath = scratchPath("archive3.fst");
	authorFst(fstPath, kFstEntryName, kFstPayload, (int)strlen(kFstPayload));
	remove(kFstEntryName);

	// realSize of the first entry: after the 4-byte version and 4-byte
	// count, at offset 8 inside FILEENTRY.
	const DWORD lyingSize = 0x50000000u;
	{
		FILE *fp = fopen(fstPath.c_str(), "r+b");
		REQUIRE(fp != nullptr);
		REQUIRE(fseek(fp, FASTFILE_ENTRY_TABLE_START + 8, SEEK_SET) == 0);
		REQUIRE(fwrite(&lyingSize, 1, sizeof(lyingSize), fp) == sizeof(lyingSize));
		fclose(fp);
	}

	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);

		long h = -1;
		FastFile *ff = FastFileFind(kFstEntryName, h);
		REQUIRE(ff != nullptr);
		CHECK(ff->sizeFast(h) == (long)lyingSize);
		ff->closeFast(h);

		File f;
		CHECK(f.open(kFstEntryName) == FILE_NOT_OPEN);
		CHECK_FALSE(f.isOpen());
		CHECK(f.getFilename() == nullptr);
		// Whatever slot File::open took, no slot of the archive is left in use.
		REQUIRE(ff->getNumFiles() > 0);
		for (long slot = 0; slot < ff->getNumFiles(); ++slot)
			CHECK(ff->sizeFast(slot) == -1);
	}

	remove(fstPath.c_str());
}

// After mc2-vulkan-remastered tests/unit/test_path_permutations.cpp and
// test_fst_backslash.cpp (c5bc87466, fix 261297676): a data file's own
// spelling of a path (backslashes, upper case) finds what File::open finds,
// loose or in an FST, through fileExists and FastFileFind too.
TEST_CASE("every spelling File::open accepts is found by fileExists and FastFileFind")
{
	const char *spellings[] = {"mvh_scratch_spell.txt", "MVH_SCRATCH_SPELL.TXT", "Mvh_Scratch_Spell.txt"};

	// loose
	writeLoose("mvh_scratch_spell.txt", kLoosePayload, strlen(kLoosePayload));
	for (const char *s : spellings)
	{
		CAPTURE(s);
		File f;
		REQUIRE(f.open(s) == NO_ERR);
		f.close();
		CHECK(fileExists(s) == 1);
	}
	remove("mvh_scratch_spell.txt");
	for (const char *s : spellings)
		CHECK(fileExists(s) == 0);

	// in an FST, under a mixed-case name with '/' and one with '\'
	const std::string fstPath = scratchPath("spell.fst");
	{
		FastFile ff;
		REQUIRE(ff.create(fstPath.c_str(), /*compressed=*/true) == NO_ERR);
		REQUIRE(ff.reserve(2) == NO_ERR);
		std::string a(kFstPayload), b(kFstPayload);
		REQUIRE(ff.writeFast("Data/Objects/Mvh_Spell_A.fit", (void *)a.data(), (int)a.size()) == NO_ERR);
		REQUIRE(ff.writeFast("DATA\\Objects\\mvh_spell_b.fit", (void *)b.data(), (int)b.size()) == NO_ERR);
		ff.close();
	}
	{
		FstRegistry reg(fstPath.c_str());
		REQUIRE(reg.ok);
		const char *names[] = {"data/objects/mvh_spell_a.fit", "DATA\\OBJECTS\\MVH_SPELL_A.FIT", "Data/Objects/Mvh_Spell_A.fit",
		                       "data/objects/mvh_spell_b.fit", "data\\objects\\mvh_spell_b.fit", "DATA\\Objects\\mvh_spell_b.fit"};
		for (const char *n : names)
		{
			CAPTURE(n);
			File f;
			REQUIRE(f.open(n) == NO_ERR);
			CHECK(readAll(f) == kFstPayload);
			f.close();
			CHECK(fileExists(n) == 2);
			long h = -1;
			FastFile *found = FastFileFind(n, h);
			REQUIRE(found != nullptr);
			found->closeFast(h);
		}
		long h = -1;
		CHECK(FastFileFind("data/objects/mvh_spell_c.fit", h) == nullptr);
		CHECK(fileExists("DATA\\OBJECTS\\MVH_SPELL_C.FIT") == 0);
	}
	remove(fstPath.c_str());
}

} // TEST_SUITE("FstRoundtrip")
