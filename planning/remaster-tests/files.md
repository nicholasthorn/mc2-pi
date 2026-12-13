# File formats and IO: remaster test inventory against OURS

OURS = mc2 worktree align-tests-d2708e. THEIRS = mc2-vulkan-remastered. Commits cited are THEIRS.
Every OURS file named below is already in tests/unit/CMakeLists.txt unless the row says "link".

Counts: PORT 29, DUP 16, LIKELY-BUG-OURS 20, DIFFERS 26, NOT-HERE 134 (225 cases).

## test_csvfile.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_csvfile.cpp | CSVFile opens a Buildings.csv-shaped fixture from disk | DUP | OURS test_csvfile.cpp, same name (fixture buildings_smoke.csv byte-identical). |
| test_csvfile.cpp | readString past the last record returns 1 (the initVariants break condition) | DUP | OURS same name. |
| test_csvfile.cpp | readString into a too-small buffer returns -2 (initVariants skips the row) | DUP | OURS subcase "a cell longer than the buffer is cut and terminated, and reported" (checks != 0 and termination; OURS copyString does return -2). |
| test_csvfile.cpp | empty cells read back as zero without error | DUP | OURS same name. |
| test_csvfile.cpp | countCols off-by-one: the final column (index == column count) is unreachable | DUP | OURS same name. |
| test_csvfile.cpp | CSV dialect edge cases: quotes and embedded commas are NOT RFC-4180 | DUP | OURS same name. |
| test_csvfile.cpp | CSVFile RAM row scans match the disk parser | PORT | CSVFile::open(FilePtr,size,-1) reads the image into RAM in OURS; afterOpen() is protected so the LegacyCsv subclass compiles. CRLF fixture with short lines avoids OURS RAM readLine bugs below. No new link. |
| test_csvfile.cpp | CSVFile cached reopen matches legacy disk rows and cells | DIFFERS | Tests THEIRS RAM cache inside CSVFile::open(path); OURS open(path) reads from disk, so the comparison is disk vs disk. Retargeting it to a parent-RAM open would fail on OURS because of the File::readLine RAM bug (see "File RAM lines..."), inputs "A,B\n\nC,D" and 2047-char lines. |
| test_csvfile.cpp | CSVFile counts its last row with and without a final line break, and no row after it | LIKELY-BUG-OURS | 8d83b3bb0. OURS CSVFile::countRows increments only when !eof() after a readLine, so the last row (with or without a final line break) is never counted and seekRowCol refuses it: every CSV loses its last record. THEIRS tests eof() before each read. OURS tests pin the bug ("countRows stops one short" in "cells read in any order", trailing row in "CSV whole numbers past 32 bits"); they need updating with the fix. |
| test_csvfile.cpp | File RAM lines and parent CSV chunk boundaries match disk | LIKELY-BUG-OURS | f4114cd19 and 8e9de8563. OURS File::readLine RAM branch skips the next byte whenever it is '\n' (`readAddress[i]=='\n'` after the terminator), so "\n\n" is read as one CRLF-like line (disk reads two), and a line cut at maxLength that stops on '\r' also swallows the following '\n' (disk does not). THEIRS skips '\n' only after a consumed '\r' within maxLength. |
| test_csvfile.cpp | CSVFile refuses row 0 and the compat-kit chassis check reads row 1 | DUP | Row-0 part: OURS "a cell read leaves the file where reading its row does, and row 0 is no row" (seekRowCol returns -1 for row 0). chassisCsvLooksLikeChassis is THEIRS-only (code/chassis_vehicle_detect.h). |
| test_csvfile.cpp | chassis classification reads component name from column 6 | NOT-HERE | code/chassis_vehicle_detect.h does not exist in OURS. |

## test_file_inifile.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_file_inifile.cpp | pilots/blank CSV rows do not terminate the roster | NOT-HERE | logistics_csv::pilotFileName (code/logistics_csv.h) is THEIRS-only. |
| test_file_inifile.cpp | carbon_mclib/RAM seek is relative to each file after reads | LIKELY-BUG-OURS | 3b8fa9ae4. OURS mclib/file.cpp has a file-scope global `long newPosition = 0;` and the in-RAM SEEK_CUR branch does `newPosition += pos` from that global, not from logicalPosition. Any read between seeks (or a seek on another File) makes SEEK_CUR land in the wrong place; the test gets 'c' instead of 'd'. THEIRS makes it a local initialised to logicalPosition. |
| test_file_inifile.cpp | carbon_mclib/RAM line with a final delimiter stops at EOF | PORT | OURS RAM readLine on {'a','\r'} returns 2, "a", position 2. No new link. |
| test_file_inifile.cpp | carbon_mclib/FIT strings reject missing quotes | LIKELY-BUG-OURS | 3b8fa9ae4. OURS FitIniFile::copyString returns NO_ERR for an unterminated string ("\"unfinished"); THEIRS returns SYNTAX_ERROR. A missing opening quote is DATA_NOT_CORRECT_TYPE in OURS (deliberate, THEIRS SYNTAX_ERROR), so the port must accept that code. Capacity cases (0,1,3,4) already behave as the test expects. |
| test_file_inifile.cpp | carbon_mclib/short paths append a longer extension once | LIKELY-BUG-OURS | 3b8fa9ae4. OURS mclib/cident.cpp FullPathFileName::init compares `fullName + strlen(fullName) - strlen(ext)` with no length guard: a name shorter than the extension ("a" + ".fit") reads before the heap buffer (ASan heap-buffer-overflow). Needs cident.cpp linked. |
| test_file_inifile.cpp | purchase_catalog/surviving purchased vehicles return through results and FIT reload | NOT-HERE | purchase_catalog.h, vehicle_recovery.inc. |
| test_file_inifile.cpp | purchase_catalog/full inventory identity survives real FIT save reload | NOT-HERE | purchase_catalog.h. |
| test_file_inifile.cpp | purchase_catalog/pack purchase survives real FIT save reload with duplicate names | NOT-HERE | purchase_catalog.h, objective_text.h. |
| test_file_inifile.cpp | ModelCredit/appearance manifest requires real author and source | NOT-HERE | code/model_credit.h. |
| test_file_inifile.cpp | FitIniFile parses a .fit fixture from disk | DUP | OURS same name, same fixture. |
| test_file_inifile.cpp | FitIniFile::open(buffer,len) parses in-memory .fit text (FITINI-INMEM) | DUP | OURS FitIniFile has no open(buffer,len) overload (it hides File's); OURS covers the same path in "FitIniFile reads a FIT through a memory-buffer parent" including the caller buffer staying intact. |
| test_file_inifile.cpp | FitIniFile::open(buffer,len) rejects NULL / empty input | PORT | Translate to File::open(NULL,16) and File::open(dummy,0) (both FILE_NOT_OPEN in OURS); FitIniFile has no such overload. |
| test_file_inifile.cpp | MPJoin/synced packet FIT reads come from the selected source: disk, in-memory cache, disk-backed cache | NOT-HERE | mc2::vfs match cache. |
| test_file_inifile.cpp | PacketFile write/read round-trip | DUP | OURS same name. |
| test_file_inifile.cpp | File resolves and reads a loose disk file (base-loose branch) | DUP | OURS same name. |
| test_file_inifile.cpp | FitIniFile block ids: the block-id copy is bounded for every header length | DIFFERS | OURS afterOpen already bounds the copy (no overrun), but STOPs when count >= 49 (ids of 48+ chars) and Asserts on an unterminated header; THEIRS accepts up to 49 chars and returns SYNTAX_ERROR silently. OURS heap shim aborts on STOP and has no g_mc2TestStopFatal. |
| test_file_inifile.cpp | PacketFile rejects a negative packet index instead of reading seekTable[-n] | LIKELY-BUG-OURS | 7102e4824. OURS readPacketOffset tests only `packet < numPackets` and seekPacket only `packet >= numPackets`, so readPacketOffset(-1) and seekPacket(-1) read seekTable[-1] out of bounds. THEIRS: -1 offset, PACKET_OUT_OF_RANGE, no STOP. |
| test_file_inifile.cpp | FIT multi-line quoted string keeps the line break after its first line | DUP | OURS "FitIniFile readIdString keeps the line breaks of a string spanning lines" (Crlf case "one\ntwo\nthree"). |
| test_file_inifile.cpp | MPJoin/FIT hostile strings arrays truncation and garbage stay bounded | DIFFERS | String and array bounds hold in OURS (readIdString cuts and terminates; readIdLongArray rejects 999999999 and a reversed bracket), but the corpus includes a 300-char and an unterminated "[" block header, which OURS STOPs/Asserts on by design (heap shim aborts). |
| test_file_inifile.cpp | MPJoin/match RAM reads cannot escape the supplied image | LIKELY-BUG-OURS | a770b3298. OURS File::read(pos, buf, len) in-RAM branch memcpy's `length` bytes from fileImage+pos with no bound (read(100,out,4) on a 3-byte image reads past it and returns 4). Also OURS readInt at 1 byte before EOF returns the partial value (3), THEIRS returns 0; read(buf,-1) is already 0 in OURS. |
| test_file_inifile.cpp | MPJoin/packet corpus rejects truncated tables offsets and oversized unpacked counts | LIKELY-BUG-OURS | a770b3298. OURS PacketFile::afterOpen trusts the first-packet offset: a negative or huge offset gives a garbage/huge numPackets, Malloc of the seek table and a read of it, and seekPacket uses unvalidated offsets and unpacked sizes. No check that the table or offsets fit the file. |
| test_file_inifile.cpp | FitIniFile: a string whose opening quote ends its line has no leading line break | LIKELY-BUG-OURS | 83e8c58d0. OURS readIdString joins later lines with "\n" before each, so `st Body = "` followed by lines yields "\nfirst line\nsecond"; THEIRS drops that one leading break. Port via a memory-File parent. |
| test_file_inifile.cpp | MPJoin/editor empty sparse and out-of-order packet tables remain readable | DIFFERS | THEIRS sizes a packet by the next larger offset and accepts an offset-0 NUL packet (needed after its own validation). OURS sizes by the next table entry (stock behaviour) and returns non-NO_ERR for offset 0, so sizes 0/4/4 do not come out. |

## test_file_family_contract.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_file_family_contract.cpp | FC1 the name is null while closed and the opened path while open | PORT | OURS close() nulls fileName; lowercase scratch path. No new link. |
| test_file_family_contract.cpp | FC2 a child reads its parent's bytes, shares its name and is closed with it | PORT | OURS child reads through the parent's handle at its position, getParent() exists, parent close() closes children. |
| test_file_family_contract.cpp | FC3 closing a file opened on a caller's buffer leaves the buffer alone | PORT | OURS frees fileImage only for fast or child files. |
| test_file_family_contract.cpp | FC6 read-only borrow rejects writes; writable borrow writes in place | NOT-HERE | File::ReadOnlyBytes / WritableBytes / openReadOnly / openWritable are THEIRS-only (OURS open(buffer,len) is RDWRITE). |
| test_file_family_contract.cpp | FC4 a closed file opens again and reports the new name | PORT | No new link. |
| test_file_family_contract.cpp | FC4b a closed file reopened on a missing path reports a miss, not a phantom open | PORT | OURS returns 2 with handle -1 (isOpen false) when Environment.checkCDForFiles is false (shim default). |
| test_file_family_contract.cpp | FC5 a parent holds its default 50 children and a closed child frees its slot | PORT | OURS addChild returns TOO_MANY_CHILDREN for the 51st; removeChild frees the slot. |
| test_file_family_contract.cpp | FC6 a child closed after its parent was destroyed does not touch the parent | LIKELY-BUG-OURS | b2c53f243. OURS File::close never clears `parent`, so a child closed after its parent was closed and deleted calls parent->removeChild(this) on freed memory (use-after-free under ASan). |
| test_file_family_contract.cpp | FC7 a packet file whose header claims more packets than the file holds is rejected | LIKELY-BUG-OURS | b2c53f243. OURS PacketFile::afterOpen turns first-packet offset 0x7FFFFFF8 into about 536 million packets, Mallocs and reads a 2 GB seek table and returns NO_ERR; a negative offset gives a negative count. THEIRS returns PACKET_OUT_OF_RANGE, 0 packets, one log line. Port without mc2log (drop the log-capture half) or check via stderr. |
| test_file_family_contract.cpp | FC8 a fit file with no blocks opens and finds no block | PORT | Translate fit.open(text,len) to a memory File parent plus FitIniFile::open(&mem,len). OURS Malloc(0) is a real pointer in the shim; seekBlock returns BLOCK_NOT_FOUND. |
| test_file_family_contract.cpp | FileFamilyContract/ABL line callback reduction matches bounded reference | DIFFERS | Needs ABLFile::remainingCB and THEIRS bounded readLineEx contract with [ABL_FILE_LINE_BAD] logs; OURS ABLFile only forwards to readLineExCB. |
| test_file_family_contract.cpp | FileFamilyContract/ABL final line stops at the RAM image boundary | DUP | OURS "File::readLine and readLineEx keep a long line inside maxLength" (last part: a memory file's last line with no newline stops at the end). OURS has no remainingCB. |
| test_file_family_contract.cpp | FileFamilyContract/File line read reserves its terminator at capacity | PORT | OURS File::readLineEx(out,8) consumes min(len+1,7), returns consumed+1, writes nothing past out[7] for lengths 0,7,8,9,8192 (checked by reading the code). |
| test_file_family_contract.cpp | FileFamilyContract/ABL overlong line cannot overwrite its destination | DIFFERS | THEIRS returns 0 and logs for a line of MAXLEN_SOURCELINE; OURS File::readLineEx cuts it (stays in bounds, reserves 2 bytes). |
| test_file_family_contract.cpp | FileFamilyContract/ABL oversized or unterminated string is rejected | DIFFERS | THEIRS ABLFile::readString(buf, cap); OURS readString(buf) has no capacity and forwards to File::readString. |
| test_file_family_contract.cpp | FileFamilyContract/ABL truncation and oversized reads never reach the unchecked callback | DIFFERS | remainingCB, [ABL_FILE_READ_BAD]/[ABL_FILE_OPEN_BAD] logging are THEIRS-only. |
| test_file_family_contract.cpp | MPJoin/ABL garbage truncation and oversized requests stay inside the image | DIFFERS | Same THEIRS ABLFile API (remainingCB, capacity checks). |
| test_file_family_contract.cpp | campaign dependencies/stock declared and metadata-less explicit assets | NOT-HERE | tools/mc2_modlint. |
| test_file_family_contract.cpp | FC9 the resolver corpus hands back the provider and bytes it names | NOT-HERE | vfs_resolution.json corpus, vfs providers. |
| test_file_family_contract.cpp | FC10 the resolver corpus attributes each mod hit to the layer the fixture names | NOT-HERE | Same. |
| test_file_family_contract.cpp | FC11 the resolver corpus does not depend on request order | NOT-HERE | Same. |

## test_fst_roundtrip.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_fst_roundtrip.cpp | packed serves when loose absent; loose overrides packed | DUP | OURS same name. |
| test_fst_roundtrip.cpp | legacy archive keys resolve canonically without rewriting the archive | PORT | OURS FastFile::open lowercases and '/'-converts entries that contain a backslash (in memory only) and rehashes; File::open canonicalizes the lookups. Extends OURS "an FST written on Windows (backslash names) is found with '/' paths" with mixed case and the archive-untouched check. |
| test_fst_roundtrip.cpp | fileExists reports loose (1) vs FST (2) tiers | DUP | OURS same name. |
| test_fst_roundtrip.cpp | an FST entry whose uncompressed size is implausible is rejected and released | LIKELY-BUG-OURS | abbc6afc8. OURS File::open (FST branch) has no plausibility cap: it mallocs realSize (1.25 GB here), and if malloc fails it returns NO_ERR with inRAM set and no image; if it succeeds, the short readFast closes the file and returns READ_PAST_EOF_ERR (THEIRS: FILE_NOT_OPEN before allocating, entry released, name cleared). |
| test_fst_roundtrip.cpp | multi-entry archive: reserve's span writes the whole table, writeFast's span one entry | PORT | OURS FastFile has reserve, writeFast, getNumFiles, getFilesInfo()[i].inuse, sizeFast, readFast. |
| test_fst_roundtrip.cpp | explicit archive teardown follows borrower close and permits reinitialization | PORT | OURS FastFileFini frees, nulls fastFiles, zeroes numFastFiles and is safe to call twice. |

## test_fst_backslash.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_fst_backslash.cpp | backslash + mixed-case members resolve; disk bytes untouched | LIKELY-BUG-OURS | 261297676 (same root as the path-permutation rows). Entry canonicalization passes in OURS (both patched names hold a backslash), but OURS FastFileFind hashes the caller's raw string, so FastFileFind("DATA\\Objects\\Bar.fit") misses. Also OURS lowercases only entries that contained a backslash, so a mixed-case forward-slash entry stays unreachable through File::open. Needs elfHash from fastfile.h (no fst_hash.h). |
| test_fst_backslash.cpp | stock fst parity: names/hashes identical to disk, all members resolve | PORT | Canonical stock entries are untouched by OURS FastFile::open. Hard-coded A:/Games/... roots skip everywhere else; make the root an env var. |

## test_path_permutations.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_path_permutations.cpp | FST-only: every spelling resolves via the FST for every ladder API | LIKELY-BUG-OURS | 469a569bd (red test) and 261297676 (fix). OURS fileExists passes the raw name to _stat and FastFileFind, and FastFileFind hashes the raw caller string, so "data\\x\\entry.fit" or upper-case spellings return 0 / nullptr while File::open (which lowercases and folds '\\') succeeds. Port without InitModSearchPaths/setActiveMod. |
| test_path_permutations.cpp | loose-only: every spelling resolves loose (tier 1), bytes identical | LIKELY-BUG-OURS | Same root: OURS fileExists(spelling) == 1 fails on Linux for backslash or upper-case spellings (raw _stat), File::open succeeds. Windows passes. |
| test_path_permutations.cpp | layer priority is spelling-independent: mod > loose > FST | DIFFERS | Mod layer via THEIRS InitModSearchPaths and .modindex-cache; OURS layers mods through gos_mods.cpp / mod_layers.cpp (MC2_ACTIVE_MOD, mods/<id>/). The loose/FST half reduces to the two rows above. |
| test_path_permutations.cpp | absent path: clean miss on every API, every spelling | PORT | OURS File::open returns 2, fileExists 0, FastFileFind nullptr with no registry, FitIniFile::open fails. Drop setActiveMod/InitModSearchPaths. |
| test_path_permutations.cpp | size-subdir strip ladder (File::open base-strip) is spelling-independent | NOT-HERE | OURS File::open has no numeric size-subdir strip. |
| test_path_permutations.cpp | PacketFile::open resolves loose and FST-backed paks across spellings | PORT | PacketFile::open goes through File::open, which canonicalizes before FastFileFind. Creates data/mvh_perm_data in the build dir; drop InitModSearchPaths. |
| test_path_permutations.cpp | vfs index: mod-only, loose-only, FST-only and shadowed names report the right provider and bytes | NOT-HERE | mc2::vfs. |
| test_path_permutations.cpp | vfs index: a mod-only map appears in the MP map list (data/missions/*.fit) | NOT-HERE | mc2::vfs. |
| test_path_permutations.cpp | stock campaign stays in the campaign list when a mod ships its own data/campaign/campaign.fit | NOT-HERE | mc2::vfs enumeration. |
| test_path_permutations.cpp | vfs join/key: one value-type helper, exactly one separator, canonical key | NOT-HERE | mc2::vfs. |
| test_path_permutations.cpp | newest save: (group, completedMissions, name) is order-independent | NOT-HERE | code/save_select.h. |
| test_path_permutations.cpp | vfs index: size-stripped alias keeps its ladder position and the chain is ordered | NOT-HERE | mc2::vfs. |
| test_path_permutations.cpp | vfs index: a larger-size loose file backs a missing size dir; present files never shadowed; FST-only is a ghost | NOT-HERE | mc2::vfs. |
| test_path_permutations.cpp | vfs index: a corrupt or unreadable winner falls back to the next candidate, precedence intact | NOT-HERE | mc2::vfs. |
| test_path_permutations.cpp | vfs openRead: File::open and enumerate agree on every key; mod/loose/FST conflicts resolve one way; post-build writes join | NOT-HERE | mc2::vfs. |

## test_pak_read_exact.cpp, test_saved_objects_check.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_pak_read_exact.cpp | readExact accepts an exact packet and rejects a wrong-size or missing one with one log line each | NOT-HERE | mclib/packet_exact.h (mc2::pak::readExact) is THEIRS-only. OURS has size checks only per caller (globalmapio). |
| test_saved_objects_check.cpp | saved objects: home identities reject malformed tagged and legacy fixtures | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: a sound run passes | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: active mover counts must fit capacity and the mover list | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: tagged classes ignore native sizes and enforce counts | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: an older build's record size is refused, not read | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: a class missing from the run is a count mismatch | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: a base record in a slot is refused | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: a file cut short is refused | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: the watch table must have one id per slot | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: classes the loader has no branch for are refused | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: implausible headers are not candidates | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: the first matching class wins, base records are named | NOT-HERE | saved_objects_check.h. |
| test_saved_objects_check.cpp | saved objects: sizes read back from a real PacketFile drive the check | NOT-HERE | saved_objects_check.h. |

## test_tga_scratch.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_tga_scratch.cpp | undefined terrain types have no mip table | NOT-HERE | mclib/tga_scratch.h (mc2::tga::mipData). |
| test_tga_scratch.cpp | terrain TGA RLE bounds packets across scanlines | NOT-HERE | mc2::tga::decodeRle. OURS RLE bounds are covered differently in test_tga_readers.cpp. |
| test_tga_scratch.cpp | bodyFits accepts exactly the pixels the header claims | NOT-HERE | mc2::tga::bodyFits (OURS analogue tgaPixelsFit, tested in test_tga_readers.cpp). |
| test_tga_scratch.cpp | readAllBytes returns the file, and refuses an empty, oversized or short-read file | NOT-HERE | mc2::tga::readAllBytes. |
| test_tga_scratch.cpp | production TGA destination bounds and failure clearing | LIKELY-BUG-OURS | 0e48530b5. OURS loadTGATexture (mclib/tgainfo.cpp) dereferences a null tgaFile (getFilename), on a refused file memsets width*height*4 even when width or height is negative (size_t wrap, huge memset), and for UNC_TRUE does not refuse a header whose width/height differ from the caller's (only gosASSERT, compiled out). Test also calls THEIRS mc2::content::resetMission; drop it. |

## test_gos_file_stream.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_gos_file_stream.cpp | gosFileStream: open, read, seek and close round-trip | PORT | Link GameOS/gameos/gameos_fileio.cpp (gos_mods.cpp and str_bounded.cpp already linked). OURS Seek returns fseek's 0; absolute temp paths pass through gos_ResolveReadPath unchanged. |
| test_gos_file_stream.cpp | gos_FileSize and gos_FileExists agree with the stream | PORT | Same TU. OURS gos_FileExists uses access(); gos_FileSize STOPs on a missing file (test does not hit that). |

## test_globalmap_init_refusal.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_globalmap_init_refusal.cpp | GlobalMap::init refuses an out-of-range header and returns the map's layout size so the next map is found | LIKELY-BUG-OURS | 16704d09d (and the header-range commit before it). OURS GlobalMap::init (mclib/move.cpp) checks only <= 0 / < 0, so numDoorLinks 1000000 or a huge height*width is accepted and drives Malloc sizes; a refused header STOPs and returns the packets read (10), not the layout size, so a following map is misread. Porting needs move.cpp in the test link (large frontier) and mc2log capture removed. |
| test_globalmap_init_refusal.cpp | GlobalMap::init falls back to the packets it read when the counts describe no layout | DIFFERS | OURS returns the same 10 packets and badLoad for negative numDoors, but through STOP (deliberate: unloadable mission ends the game unless MC2_STOP_EXITS=0); THEIRS logs. |
| test_globalmap_init_refusal.cpp | save fields: global map load retains active door link costs | NOT-HERE | GlobalMap::init(packet, which, bool fromSave) is THEIRS-only. |
| test_globalmap_init_refusal.cpp | GlobalMap packed reachability decodes every slot and preserves other cells | LIKELY-BUG-OURS | 0d444e1ce. OURS GlobalMap::getPathExists returns `*pathByte & pathBit` without shifting back, so for toArea % 4 != 0 it returns the value shifted left by 2, 4 or 6 bits and never equals GLOBALPATH_EXISTS_TRUE/FALSE/UNKNOWN (code/mover.cpp compares it to those). Needs move.cpp linked, or the two functions moved to a GL-free file. |

## test_logistics_mission_info_guards.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_logistics_mission_info_guards.cpp | campaign init: GroupCount 0 and a missing CampaignName are rejected | DIFFERS | THEIRS init returns std::optional and rejects both. OURS init Asserts on a missing CampaignName and accepts GroupCount 0; OURS refuses such a campaign before starting it instead (test_campaignstart.cpp "no group, or no campaign block, cannot"). |
| test_logistics_mission_info_guards.cpp | campaign accessors with no groups answer empty | LIKELY-BUG-OURS | d364cceb0. OURS getAvailableMissions, getCurrentMissions, getCurrentPurchaseFile, skipPurchasing index groups[currentStage] with no groupCount check (groups NULL or stage past the end); only setMissionComplete/skipLogistics guard. Mitigated by the campaign-start check. THEIRS API (optional, unique_ptr groups) differs, so the port is a rewrite. |
| test_logistics_mission_info_guards.cpp | campaign results use the completed mission's salvage and pilot review settings | LIKELY-BUG-OURS | af81230e8. OURS skipSalvageScreen/skipPilotReview read getPreviousMission() (currentMission - 1, or the group's last mission when currentMission is 0). After completing mission 1 of 3 out of order, currentMission becomes 0, so the flags come from "last", not the mission just played. THEIRS uses the completed mission (lastMission). |
| test_logistics_mission_info_guards.cpp | solo mission loads the player's lance: logistics is played, not quickstarted | PORT | OURS setSingleMission already sets playLogistics = true (the c7ed8f681 fix), so skipLogistics() is false. Needs code/logisticsmissioninfo.cpp linked (cLoadString, MPlayer, mc2xsupport, missionName/missionPath globals); `#define private public` include trick as in THEIRS. |

## test_preferences.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_preferences.cpp | Preferences/Windows profile paths retain Unicode | NOT-HERE | Platform/win32/ProfilePath.hpp. |
| test_preferences.cpp | Preferences/quickstart AI parses mixed overrides | NOT-HERE | mc2::options. |
| test_preferences.cpp | Preferences/AA fresh and legacy defaults use SMAA; explicit FSR survives reload | NOT-HERE | mc2::options render settings. |
| test_preferences.cpp | Preferences/building art persists and command line overrides only the process | NOT-HERE | mc2::options. |
| test_preferences.cpp | Preferences/updated trees defaults off and persists both values | NOT-HERE | mc2::options. |
| test_preferences.cpp | Preferences/unchanged options.cfg retains every byte | NOT-HERE | mc2::options::rewritePreferences. |
| test_preferences.cpp | Preferences/water quality defaults and all levels persist | NOT-HERE | mc2::options. |
| test_preferences.cpp | Preferences/string edits and newly created files retain the FIT grammar | NOT-HERE | mc2::options. |
| test_preferences.cpp | GameLog/long lines are untruncated and unused channels do not leak | DIFFERS | OURS mclib/gamelog.cpp writes to files through a MAX_GAMELOG_LINELEN buffer; THEIRS routes GameLog to mc2::log streams. |
| test_preferences.cpp | Preferences/real CPrefs load-save is byte identical and publishes startup volumes | NOT-HERE | CPrefs exists in OURS but the test needs mc2::options runtime preferences, save() returning optional, options.cfg.old backup. |
| test_preferences.cpp | Preferences/fresh options.cfg writes no GameRules key until one differs from the default | NOT-HERE | gameRules, mc2::mods, gates. |
| test_preferences.cpp | Preferences/explicit empty indexed names override the legacy fallback | NOT-HERE | mc2::options load(). |
| test_preferences.cpp | Preferences/UI saves preserve unknown keys and active overrides | NOT-HERE | mc2::options. |

## test_resource_strings.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_resource_strings.cpp | resource_strings/exact fit retains the complete value in both APIs | PORT | cLoadString half only (header-only in mclib/utilities.h; OURS returns 5, terminated). Test defines its own gos_StringRes and gos_GetResourceString (gameos_res.cpp is not linked); drop loadResourceString, gos_ResourceStringLength and diagnostics. |
| test_resource_strings.cpp | resource_strings/zero names no resource and never calls the provider | DIFFERS | OURS cLoadString calls the provider for id 0 (OURS gos_GetResourceString returns "" for id 0). |
| test_resource_strings.cpp | resource_strings/one over rejects only the bounded API with one diagnostic | DIFFERS | OURS STOPs on a string that does not fit (cuts it under MC2_STOP_EXITS=0); THEIRS rejects with zero fill. |
| test_resource_strings.cpp | resource_strings/mod sized text is owned and bounded rejections preserve canaries | DIFFERS | Same STOP design; loadResourceString is THEIRS-only. |
| test_resource_strings.cpp | resource_strings/valid empty is silent and clears the destination tail | PORT | OURS memsets the whole buffer and returns 0. cLoadString half only. |
| test_resource_strings.cpp | resource_strings/marker looking valid content is preserved without a diagnostic | PORT | OURS copies the 30 chars. cLoadString half only. |
| test_resource_strings.cpp | resource_strings/missing ID rejects provider marker with one diagnostic per API | DIFFERS | gos_ResourceStringLength and the missing-id rejection are THEIRS-only; OURS provider returns "missing string res". |
| test_resource_strings.cpp | resource_strings/null provider result is rejected once per API | DIFFERS | OURS cLoadString would strlen(NULL), but OURS gos_GetResourceString never returns NULL. |
| test_resource_strings.cpp | resource_strings/invalid destinations are untouched and never reach the provider | DIFFERS | OURS does not validate the destination (memset on NULL or negative size); no OURS caller passes those. |
| test_resource_strings.cpp | resource_strings/capacity one writes only NUL and rejects nonempty content | DIFFERS | OURS STOPs. |
| test_resource_strings.cpp | resource_strings/capacity one accepts valid empty without a diagnostic | PORT | OURS returns 0, writes one NUL. |
| test_resource_strings.cpp | resource_strings/null handles reject before the provider for both APIs | DIFFERS | OURS passes the null handle to the provider (gosASSERT only). |
| test_resource_strings.cpp | resource_strings/explicit handles select their table without changing the default | PORT | OURS cLoadString takes the handle as its fourth argument. cLoadString half only. |
| test_resource_strings.cpp | resource_strings/negative control old copy violates the same mod fixture contract | DIFFERS | Built on the reject-instead-of-STOP contract. |
| test_resource_strings.cpp | resource_strings/owning cLoadString preserves bounded rejection | NOT-HERE | std::string cLoadString overloads. |
| test_resource_strings.cpp | pilot callsign uses the authored name when the campaign resource is missing | NOT-HERE | code/unit_display_name.h. |
| test_resource_strings.cpp | resource_strings/slotOrFallback keeps only a name-like slot or one that already names the fallback | NOT-HERE | code/unit_name_slot.h. |

## test_objective_text.cpp, test_fit_number.cpp, test_career.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_objective_text.cpp | a missing key is an empty optional, an empty value is an empty string | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | line breaks: every one converts and the text after the last one is kept | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | a value longer than the reader's buffer is rejected, not cut | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | the length limit is inclusive: exactly kMaxTextLength characters are read, one more is rejected | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | readPlain: the value as stored, absent and over-long are empty optionals | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | a flag reference is its ID, else its decimal index | NOT-HERE | objective_flags.h. |
| test_objective_text.cpp | the writer always writes the key, with line breaks stored as a bare line feed | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | objective fields: the rule for each missing key | NOT-HERE | objective_text.h. |
| test_objective_text.cpp | boolean flags: IDs match ignoring ASCII case, an unknown flag reads false | NOT-HERE | objective_flags.h. |
| test_objective_text.cpp | boolean flags load: one over-long ID is skipped, the flags after it still load | NOT-HERE | objective_flags.h. |
| test_objective_text.cpp | boolean flags save in insertion order and load back | NOT-HERE | objective_flags.h. |
| test_objective_text.cpp | boolean flags: a flag without its value loads as false | NOT-HERE | objective_flags.h. |
| test_fit_number.cpp | a decimal value followed by a comment that holds 0x reads the comment's hex | PORT | Replace mc2::fit::textToLong/ULong with a FitProbe exposing OURS protected FitIniFile::textToLong/textToULong (const char*); OURS wholeNumberLow32 finds "0x" anywhere and gives 255. |
| test_fit_number.cpp | 0x followed by a non-hex character reads 0 | PORT | Same probe; OURS gives 0. |
| test_fit_number.cpp | an uppercase 0X is not hex: the decimal reader stops at the X | PORT | Same probe; OURS gives 0. |
| test_fit_number.cpp | plain values read as before | PORT | Same probe plus FitIniFile::textToFloat (atof, so "0x1p3" is 8). |
| test_fit_number.cpp | FitIniFile reads every pinned case as the shared readers do | NOT-HERE | Lockstep check between THEIRS fit_number.h and FitIniFile; OURS has one copy. |
| test_career.cpp | Career: finish settle save accept second contract, through a real FIT file | NOT-HERE | career_archive.h. |
| test_career.cpp | Career: an inactive career writes nothing (a no-career save is byte-identical) | NOT-HERE | career_archive.h. |
| test_career.cpp | Career: an unreadable block never fails the load, is kept raw, and is written back verbatim | NOT-HERE | career_archive.h. |
| test_career.cpp | Career: invariants are checked before the first byte is written | NOT-HERE | career_archive.h. |
| test_career.cpp | Career: mutators keep the state inside what the archive accepts | NOT-HERE | career_archive.h. |
| test_career.cpp | Career: catalog offers filter approval and fingerprint, and rotate deterministically | NOT-HERE | career_archive.h. |

## test_purchase_catalog.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_purchase_catalog.cpp | purchase_catalog/third party chassis outside the unlock table stay available | NOT-HERE | purchase_catalog.h, game_rules.h. |
| test_purchase_catalog.cpp | purchase_catalog/vehicle rule defaults off and filters every vehicle source | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/zero rating vehicle prices use shipped tonnage and role data | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/transition bounds and closed group keyboard traversal | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/screen end resets views and begin rebuilds them | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/installed assets mount without selecting a campaign | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/availability preserves stock progression | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/mission one and custom campaigns list every MW5 chassis | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/vehicles have separate stable dropdowns | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/normal launch exposes installed mech sections | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/large packs retain every variant and stable ties | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase categories filter by unit type and weight band | NOT-HERE | Same (OURS shop filtering is code/shopfilter, tested in test_shopfilter.cpp). |
| test_purchase_catalog.cpp | purchase_catalog/compat chassis unlock by weight class along the stock campaign | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/list shows only units the player can buy now | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/jevelin and javelin name one chassis | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/a save that passed stock missions regains their bonus files once | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/stock campaign mounts the chassis CSV of a compat mech that stock does not own | NOT-HERE | Same. |
| test_purchase_catalog.cpp | purchase_catalog/compat mechs join the stock table once, alias spellings included | NOT-HERE | Same. |

## test_paths_mod.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_paths_mod.cpp | VFS key normalization respects explicit view bounds | NOT-HERE | NormalizeKey, mc2::vfs. |
| test_paths_mod.cpp | paths.cpp exposes the engine's real path string globals | DUP | OURS test_paths.cpp, same name. |
| test_paths_mod.cpp | active mod override wins over loose base data (mods/ resolution order) | DIFFERS | THEIRS InitModSearchPaths / LookupModOwner index. OURS: gos_mods.cpp + mod_layers.cpp, covered by test_mod_layers.cpp "resolve: the first layer holding the file wins, else the path is unchanged". |
| test_paths_mod.cpp | a mod mount publishes its layer set in one step: one index invalidation per mount | NOT-HERE | mc2::vfs::generation. |
| test_paths_mod.cpp | a worker's lookups stay consistent while the main thread remounts mod layers | NOT-HERE | mc2::vfs, LookupMod* API. |
| test_paths_mod.cpp | mod search is gated: absolute paths and .. are never mod-resolved | DIFFERS | Same rule in OURS, different API: test_mod_layers.cpp "only relative paths inside the game folder are layered". |
| test_paths_mod.cpp | mod.json found: its id and declared dependency are what get mounted | DIFFERS | OURS reads mods/<id>/mod.json in gos_mods.cpp (parser covered by test_mod_layers.cpp); THEIRS mounts through InitModSearchPaths. |
| test_paths_mod.cpp | mod.json not found or without an id: the folder name becomes the id | DIFFERS | OURS gos_mods.cpp has the same folder-name rule but no InitModSearchPaths entry point; would need a gos_mods-level test. |
| test_paths_mod.cpp | write guard: CREATE under data/ with a mod active logs once; no mod, savegame and absolute paths stay silent | NOT-HERE | THEIRS write guard. |
| test_paths_mod.cpp | mod-index cache: a missing or malformed cache is a clean miss | NOT-HERE | .modindex-cache. |
| test_paths_mod.cpp | mod-index cache: a cache whose count line is negative is a miss, not a partial index | NOT-HERE | .modindex-cache. |
| test_paths_mod.cpp | mod VFS layer 0: a .scratch override wins; a planted duplicate is reported on fresh walk and on cache hit | NOT-HERE | mc2::vfs layer 0. |

## test_vfs_content_digest.cpp, test_pak_default.cpp, test_pak_provider.cpp, test_precook_pack.cpp, test_zlib_compat.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_vfs_content_digest.cpp | same-size edit changes the digest (stale path+size memo fault injection) | NOT-HERE | fast_hash.h, vfs digest. |
| test_vfs_content_digest.cpp | persistent digest snapshot hits, verifies, and rejects damaged files | NOT-HERE | Same. |
| test_vfs_content_digest.cpp | mod override outranks loose and the digest follows the winner | NOT-HERE | Same. |
| test_vfs_content_digest.cpp | stock compat keeps mech art and stock pilot portraits | NOT-HERE | Same. |
| test_vfs_content_digest.cpp | duplicate FST key keeps registration order as authority order | NOT-HERE | Same. |
| test_pak_default.cpp | pakdefault/digest of a pak winner is memoized by the pak stamp | NOT-HERE | pak_zip.h. |
| test_pak_default.cpp | pakdefault/a registered FST missing on disk is absent, not modified | NOT-HERE | pak_zip.h. |
| test_pak_default.cpp | pakdefault/LookupArchivePath names the source FST, never the pak | NOT-HERE | pak_zip.h. |
| test_pak_default.cpp | pakdefault/an extra root FST ranked ahead of the stock pak answers both probes | NOT-HERE | pak_zip.h. |
| test_pak_default.cpp | pakdefault/ReadArchiveBytes returns the pak bytes | NOT-HERE | pak_zip.h. |
| test_pak_default.cpp | pakdefault/a pak-backed File is a parent: the child is a RAM copy of its slice (packet archives in a pack) | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/identity authority digest and private RAM writes | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/provenance and earlier archive authority | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/mod loose strip pak fst ranks | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/shared release sound follows active mod and hashes its bytes | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/shared release campaign ranks above selected add-ons | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/stock compatibility filters hoisted object tables, sound, and terrain textures | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/corruption structural bounds and unsupported fallback | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/Store Deflate Zstandard odd offsets and ZIP64 records | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/stock_identity | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/writer round trip, method choice, ZIP64, 1.5.7 frames decode with the 1.4.9 engine decoder | NOT-HERE | pak_zip.h, zstd. |
| test_pak_provider.cpp | pak/pack directory dedupes by content; extract refuses names that escape the output folder | NOT-HERE | pak_zip.h, tools/asset_viewer. |
| test_pak_provider.cpp | pak/alias table rejects malformed tables | NOT-HERE | pak_zip.h. |
| test_pak_provider.cpp | pak/extras pack mounts with no setting and ranks above loose.mc2pak, below loose files | NOT-HERE | pak_zip.h. |
| test_precook_pack.cpp | precook: an emitted blob packed into mods/<id>/precooked.mc2pc loads without a cook and is rejected when stale | NOT-HERE | content_ir.h. |
| test_precook_pack.cpp | precook: pack file validation | NOT-HERE | content_ir.h. |
| test_precook_pack.cpp | precook: a pack that lists its sources serves them with the raw source absent (PRECOOK-02) | NOT-HERE | content_ir.h. |
| test_precook_pack.cpp | precook: base-pack source-free load and probe | NOT-HERE | content_ir.h. |
| test_zlib_compat.cpp | zlib/real archive and save streams match the 1.2.3 decoder | NOT-HERE | Pins THEIRS vendored zlib 1.3.1 and tests/fixtures/zlib; OURS uses the system zlib (OURS LZ/zlib decode covered in test_lzdecomp.cpp). |

## test_dropweight_save.cpp, test_campaign_supply_seam.cpp

| file | test case | verdict | reason / port notes |
|---|---|---|---|
| test_dropweight_save.cpp | drop weight: switching to another mission refunds what was bought for the one left | NOT-HERE | dropweight_rules.h (THEIRS drop-weight purchase feature). |
| test_dropweight_save.cpp | drop weight: a save re-selects the mission it was bought for; a completed mission's purchases are refunded | NOT-HERE | Same. |
| test_dropweight_save.cpp | drop weight: a pre-11-29 save is refunded at the old prices; a loaded refund is clamped to the price curve | NOT-HERE | Same. |
| test_campaign_supply_seam.cpp | campaign supply: stripping a salvaged mech returns its weapons to the spares and the cap still holds | NOT-HERE | economy_rules.h, weapon_supply.inc. |
| test_campaign_supply_seam.cpp | vehicle salvage: a completed mission hands enemy wrecks to the bay only under both toggles | NOT-HERE | vehicle_salvage.inc. |
