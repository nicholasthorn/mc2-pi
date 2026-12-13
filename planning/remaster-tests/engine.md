# Remaster test inventory: ABL VM, math, Stuff, MLR, gosFX, TGL, misc engine

THEIRS = mc2-vulkan-remastered/tests/unit, OURS = align-tests worktree. Commits are THEIRS commits.
"Stuff link" means OURS mc2_tests would need mclib/stuff sources it does not link yet (memorystream.cpp, registeredclass.cpp,
stuff.cpp for the class init, mstring.cpp, plus Stuff's gos heap hooks: gos_PushCurrentHeap/gos_PopCurrentHeap/gos_GetCurrentHeap
in heap_shim.cpp; Verify/Check_Object compile out without _ARMOR).

| file | test case | verdict | reason | for PORT: OURS .cpp files to link and translation notes |
|---|---|---|---|---|
| test_abl_builtin_stack_balance.cpp | a typed-return builtin that pushes nothing does not corrupt the frame | DUP | OURS evens the stack after every callback (mclib/ablxstd.cpp evenStackAfterCallback); covered by test_ablscan.cpp "ABL commands that break the stack contract cannot corrupt the frame" (fuzznopush) | |
| test_abl_builtin_stack_balance.cpp | arguments are consumed and the missing result slot is supplied | DUP | same OURS test: fuzznopush(i)->i pops its arg and pushes nothing; `result = fuzznopush(5)` checks the supplied 0 | |
| test_abl_builtin_stack_balance.cpp | a void builtin that leaks slots is trimmed | DUP | same OURS test: fuzzextrapush (void, leaks a slot) | |
| test_abl_builtin_stack_balance.cpp | a well-formed builtin keeps its result | PORT | evenStackAfterCallback leaves a correct tos alone; no OURS test asserts a well-formed result survives | ABL already linked (fuzz/fuzz_abl.cpp). Add a well-formed callback (push 7) to the fuzz registration, check `result = tbok` via getStaticInteger. Drop the probe-depth check or read `tos - stackFrameBasePtr` (OURS globals, not g_ablExec). |
| test_abl_builtin_stack_balance.cpp | ABL gate query: the real isgateopen consumes its id... | DIFFERS | OURS execIsGateOpen (code/ablmc2.cpp:4373) is a USE_GATES stub: peeks/pokes false, stack-correct, but lives in ablmc2.cpp which mc2_tests cannot link; remaster has real gates | |
| test_abl_magic_compat.cpp | ABLCompile/source line beyond the legacy 2048 byte limit compiles | LIKELY-BUG-OURS | OURS mclib/ablgen.h MAXLEN_SOURCELINE = 2048; readLineEx splits a longer line so a token at the boundary breaks. Remaster d378993d7 raised it to 8192 (plus a3ef9ebfb bounded line reads in file.cpp) | test would port to test_ablscan.cpp harness (ablTestCompile) once fixed |
| test_abl_magic_compat.cpp | MagicBrain/every campaign warrior compiles FixABL'd against the Magic library | NOT-HERE | needs installed mission.fst plus the Magic brain mod and the game's full initABL (code/) registration | |
| test_abl_debugger_lifetime.cpp | ABL debugger managers are created by one helper | NOT-HERE | source pin of a remaster refactor (initDebuggerManagers, make_unique), not a bug fix | |
| test_cast_census.cpp | CastCensus/MString hash equals the legacy formula for lengths 0..200 | LIKELY-BUG-OURS | OURS mclib/stuff/mstring.hpp GetHashValue: `r = ((int*)stringText)[i]` (type pun), `r >> i` with i >= 32 for strings of 128+ chars (UB; UBSan halts), signed `ret += r` overflow, and the tail reads a whole int word past short text. Remaster 248e1ac7e (memcpy words, `i & 31`, unsigned sum, tail memcpy of 1-3 bytes) keeps the same values | after the fix: Stuff link (mstring.cpp + stuff class init) |
| test_cast_census.cpp | CastCensus/double2long rounds half to even through the representation bits | PORT | OURS double2long (code/ablmc2.cpp:331, mclib/ablxstd.cpp:23) adds 1.5*2^52 and memcpy's the low 4 bytes: same bits as the remaster's bit_cast on little-endian | no link; double2long is a file-local inline in two .cpp files, so hoist it to a header (e.g. ablgen.h) or copy it into the test; drop ablmc2_internal.h |
| test_cast_census.cpp | CastCensus/WORD conversion preserves legacy half-even rounding | PORT | OURS Stuff::Truncate_Float_To_Word (mclib/stuff/scalar.hpp:75) already memcpy's the low WORD, same as remaster 7b05b88cc | header only (stuff/scalar.hpp, needs stuff include dir and Verify macro via stuff headers); 65536x4 CHECKs, consider one CHECK on a bool |
| test_memorystream.cpp | ReadBytes returns the stream's bytes and advances | PORT | OURS MemoryStream::ReadBytes copies and advances for in-range reads | Stuff link: memorystream.cpp, registeredclass.cpp (InitializeClass/TerminateClass) |
| test_memorystream.cpp | ReadBytes past the end zero-fills the missing tail and stops at the end | LIKELY-BUG-OURS | OURS mclib/stuff/memorystream.cpp:92 bound check sits under `#if defined(_ARMOR)` (never defined): Mem_Copy reads past the buffer and AdvancePointer runs past the end. Remaster 12a2a843c zero-fills and clamps | Stuff link as above |
| test_memorystream.cpp | DynamicMemoryStream born small grows on writes through a MemoryStream reference (BUGS row 79) | LIKELY-BUG-OURS | OURS DynamicMemoryStream::WriteBytes takes `DWORD` while the base virtual takes `size_t` (memorystream.hpp:461 vs 706), so on 64-bit it does not override: a write through MemoryStream& never grows and overruns. Remaster f8b556bd1 | Stuff link |
| test_memorystream.cpp | DynamicMemoryStream copy owns its own bytes; a borrowed buffer is never freed | PORT | OURS copy ctor allocates and copies, ownsStream=false for the borrowed ctor (memorystream.cpp:796-840) | Stuff link |
| test_memorystream.cpp | WriteSwappedBytes / ReadSwappedBytes round-trip through the scratch buffer | PORT | OURS implementation identical in effect (memorystream.cpp:233,287) | Stuff link |
| test_memorystream.cpp | std::vector stream payload is byte-identical to DynamicArrayOf for every B6 element type | NOT-HERE | tests the remaster's std::vector MemoryStreamIO overloads and glm types; OURS still uses DynamicArrayOf | |
| test_memorystream.cpp | std::vector stream payload matches DynamicArrayOf for CurveKey, Vector4D and DWORD | NOT-HERE | same (B6 std::vector holders) | |
| test_sim_math.cpp | sim math portable golden bits | NOT-HERE | mc2::sim::math (3rdparty detmath) is remaster-only | |
| test_sim_math.cpp | sim math gameplay call sites | NOT-HERE | remaster's deterministic my_acos/mc2_atan2 routing, glm quatFromEulerSim | |
| test_terrain_height_compat.cpp | TerrainHeightCompat/visual bake and near plane ridge | NOT-HERE | TerrainRuntime visual-height bake is remaster-only | |
| test_terrain_height_compat.cpp | contact pick: visual sampler uses accepted 4x bake and clears on unload | NOT-HERE | same | |
| test_terrain_height_compat.cpp | TerrainHeightCompat/production query corpus stays bit identical | NOT-HERE | remaster corpus over its own MapData variants (phong/displacement) and options gates | |
| test_projection.cpp | projectZ on a vert at the near plane returns ~0 | NOT-HERE | inside `#if 0`, scope-stopped placeholder | |
| test_projection.cpp | projectZ on a vert just inside far returns ~1 | NOT-HERE | `#if 0` | |
| test_projection.cpp | projectZ is robust to negative clip.w | NOT-HERE | `#if 0` | |
| test_projection.cpp | projectZ output for in-front points lies in [0, 1) | NOT-HERE | `#if 0` | |
| test_projection.cpp | inverseProjectZ is the left-inverse of projectZ | NOT-HERE | `#if 0` | |
| test_projection.cpp | projectZ is monotonic in clip-space depth | NOT-HERE | `#if 0` | |
| test_projection.cpp | projection tests scope-stopped | NOT-HERE | doctest::skip placeholder | |
| test_argb_pack.cpp | ARGB pack -> SSBO bit-decode is a lossless round-trip | NOT-HERE | tests a local mirror of the packer against the remaster's SSBO decode; no engine symbol | |
| test_argb_pack.cpp | ARGB DWORD lays out as B,G,R,A bytes in memory (LE) | NOT-HERE | local mirror only | |
| test_argb_pack.cpp | Alpha channel is preserved when R/G/B are zero | NOT-HERE | local mirror only | |
| test_argb_pack.cpp | Per-channel isolation: setting one channel never bleeds | NOT-HERE | local mirror only | |
| test_tg_type_node_dtor.cpp | TG_TypeNode: delete through the base runs the derived destructor once | DIFFERS | OURS TG_TypeNode has no virtual destructor; TG_TypeMultiShape::destroy (msl.cpp:331) calls destroy() then the class operator delete (tglHeap). Formally UB to delete a derived object through the base, harmless while TG_TypeShape has no non-trivial members; remaster moved to vectors/unique_ptr | |
| test_tg_type_node_dtor.cpp | TG_TypeNode: explicit destroy() before delete releases once (idempotent) | DIFFERS | OURS TG_TypeShape::destroy (tgl.cpp:708) is idempotent too (nulls pointers), but the test relies on the virtual destructor | |
| test_tg_type_node_dtor.cpp | TG_TypeNode: a bare helper node deletes through the base | DIFFERS | as above | |
| test_tg_type_node_dtor.cpp | TG_TypeShape: the real destroy() releases stores and GPU handles once, through a unique_ptr | NOT-HERE | remaster vector stores, TglNodeRegistry stable ids, unique_ptr ownership | |
| test_tg_shape_rec_transfer.cpp | legacy island mixed-node ownership preserves source vertices | NOT-HERE | Vulkan legacy shape island | |
| test_tg_shape_rec_transfer.cpp | TG_Light/source color and intensity stay separate | DIFFERS | OURS TG_Light has no GetSourceRGB, SetIntensity does not store `intensity` (parameter shadows the member) and SetaRGB does not reset it; remaster feature cb6fcca7d. Nothing in OURS reads TG_Light::intensity (only camera.h writes it), so no visible bug | |
| test_tg_shape_rec_transfer.cpp | TG_ShapeRec::transferFrom moves the node and resets the per-frame fields | NOT-HERE | transferFrom/unique_ptr node are remaster; OURS uses operator= with the same resets (tgl.h:361) | |
| test_tg_shape_rec_transfer.cpp | compaction by transfer, then the parent rebuild points every parent into the new array | NOT-HERE | rebuildShapeRecParents is remaster | |
| test_tg_shape_rec_transfer.cpp | real nodes through detach and compaction are destroyed exactly once | NOT-HERE | remaster ownership model | |
| test_tg_shape_rec_transfer.cpp | repeated teardown destroys nothing twice and the repeated cycle does not leak | NOT-HERE | remaster ownership model | |
| test_tg_shape_rec_transfer.cpp | detach immediately borrows the destination texture slots | NOT-HERE | remaster instanceTextures_ | |
| test_tg_shape_rec_transfer.cpp | TG_LightContext/contexts do not alias | NOT-HERE | TG_LightContext is remaster (render thread) | |
| test_glm_math_identity.cpp | convention adapters keep the Stuff bodies | NOT-HERE | glm conversion layer | |
| test_glm_math_identity.cpp | the row-vector convention (guard and negative control) | NOT-HERE | glm conversion layer | |
| test_glm_math_identity.cpp | byte formats old files read back (E1-E3) | NOT-HERE | glm conversion layer | |
| test_glm_math_identity.cpp | E1-E3 preserve boundary-value bits on write and read | NOT-HERE | glm conversion layer | |
| test_xform_convention.cpp | all 11 cases (AxisSwap x2, ReverseZ x2, ClipW, RowMajorRepack, StaticProp shapeToWorld, PixelHomogToGLNDC, axis_convert x3) | NOT-HERE | remaster xform conventions / Vulkan reverse-Z | |
| test_mech_up_axis.cpp | selection bounds frame stock and offset imported mesh across views | NOT-HERE | remaster imported meshes, glm | |
| test_mech_up_axis.cpp | mech: a sky-facing surface has +1 in .z of mc2ToRender(normal) | NOT-HERE | axis conversion layer | |
| test_mech_up_axis.cpp | mech: a north-facing side surface is +1 in .y | NOT-HERE | axis conversion layer | |
| test_mech_up_axis.cpp | prop path: nMC2.z is up | NOT-HERE | Vulkan prop shader | |
| test_mech_up_axis.cpp | worldToClipGL consumes raw MC2 world | NOT-HERE | axis conversion layer | |
| test_texture_decode.cpp | Image::loadBMP rejects degenerate dimensions instead of running off the buffer | LIKELY-BUG-OURS | OURS GameOS/gameos/utils/Image.cpp:428 takes biWidth/biHeight unchecked: 0 or 0xFFFFFFFF dims make the row loops (swapChannels, palette expand) run off the buffer, and width*height*3 can overflow. Remaster c627aab81 rejects 0 and > 65536 | after the fix: Image.cpp (already linked for test_image_tga), std::tmpfile |
| test_texture_decode.cpp | the other 41 cases (texture decode: TGA origins / malformed / RLE headers / TGA file header check / placeholder / BC7 x2 / Detect / Solid / PNG x3 / 24-bit TGA; texture lock fused BGRA; StockPbr; mipmaps opt-in; cursor image keyed TGA; stock font coverage; campaign marker; mip box filter x5 incl. sRGB and R8; HUD atlas mips x3; texture array level sizes / cache; stored KTX; mod-sized mip chains; authored prop detail x3; vehicle paint; content cook contract x2; prop material rows; native upload format; block array fallback; BC7 array from cooked chains) | NOT-HERE | all exercise the remaster's mc2tex texture service, KTX/BC7/PNG decode and Vulkan upload paths; OURS TGA readers are covered by test_tga_readers.cpp / test_image_tga.cpp | |
| test_texture_decode.cpp | json escape: quotes, backslash, control bytes and null | NOT-HERE | utils/json_escape.h is remaster-only | |
| test_carbon_correctness.cpp | carbon correctness: leg effectiveness follows leg damage | LIKELY-BUG-OURS | OURS code/mech.cpp:8980 (BattleMech::getTotalEffectiveness) `armorLeg = curArm / maxArm * 0.4 + (0.6);` uses arm armor for the leg term. Remaster 2f7fa6e9a uses curLeg / maxLeg. Test slices the source between markers at configure time (mc2_height_slice) | slice harness only (CMake string slice of code/mech.cpp), no link |
| test_carbon_correctness.cpp | carbon correctness: difficulty distinguishes opposing commanders | LIKELY-BUG-OURS | OURS code/mover.cpp:6316-6319 tests `getCommanderId() == Commander::home->getId()` in both branches, so the enemy branch (applyDifficultySkill(..., FALSE)) never runs. Remaster 58ea0c56a uses `!=` in the else-if | slice harness of code/mover.cpp |
| test_contract_smoke_harness.cpp | contract_smoke_harness/pass | NOT-HERE | self-test of the remaster's contract harness, no engine code | |
| test_contract_smoke_harness.cpp | contract_smoke_harness/fail | NOT-HERE | same | |
| test_contract_smoke_harness.cpp | contract_smoke_harness/seeded | NOT-HERE | same | |
| test_anim_binding_cache.cpp | anim_binding_cache/reuse and destination node order | NOT-HERE | anim_binding.h is remaster-only | |
| test_anim_binding_cache.cpp | anim_binding_cache/invalidation and reload | NOT-HERE | same | |
| test_platform_portability.cpp | platform/user directory rejects an empty span | NOT-HERE | remaster Platform/FileSystem.cpp | |
| test_platform_portability.cpp | platform/MC2_USER_DIR replaces the per-user root | NOT-HERE | remaster gate + Platform layer | |
| test_platform_portability.cpp | platform/Win32 data widths and monotonic counter | DIFFERS | OURS LONG is `long` (8 bytes on LP64 Linux) and INT_PTR is `int` (4 bytes on 64-bit: wrong width, but only WPARAM uses UINT_PTR); mc2::time::ticks64 is remaster-only | |
| test_platform_portability.cpp | platform/native path preserves parents for new and ambiguous children | NOT-HERE | remaster Platform layer | |
| test_platform_portability.cpp | platform/file dispositions and failures report native errors | NOT-HERE | remaster Platform layer | |
| test_platform_portability.cpp | platform/file handles and atomic replacement preserve bytes | NOT-HERE | remaster Platform layer | |
| test_platform_portability.cpp | platform/ListDirectory matches GlobLooseFiles plus QueryPath per entry | NOT-HERE | remaster Platform layer | |
| test_platform_portability.cpp | platform/S_strcmp and S_strncmp order both ways (vehicle-chassis false positive) | LIKELY-BUG-OURS | OURS GameOS/src/platform_str.cpp:11-46 returns `((d&0x70000000)>>30) - 1`: 0 ("equal") for every s1 < s2 and -1 for s1 > s2, and compares signed chars. Remaster 778d8d291 returns d<0?-1:1 over unsigned char. Latent: OURS has no callers of S_strcmp/S_strncmp | after the fix: GameOS/src/platform_str.cpp |
| test_platform_portability.cpp | platform/services counter units memory and native worker | NOT-HERE | remaster Platform services | |
| test_platform_portability.cpp | platform/services background process exit and launch failure | NOT-HERE | remaster Platform services | |
| test_audio_backend.cpp | all 13 AudioBackend/* cases | NOT-HERE | remaster SDL3 audio backend, streaming, ADPCM music; OURS has test_audio_pan.cpp / test_wave_parse.cpp | |
| test_audio_backend.cpp | ModAudio/streamed audio resolves stock < mod | NOT-HERE | remaster mod audio catalog | |
| test_frame_packets.cpp | all 18 cases (ground footprint, frame streams, fx packets x2, terrain dust view, publish/view sets x7, slot arenas, retained CPU arenas, CPU sequence, R1 double buffer, SceneDraw, gosFX draw clones) | NOT-HERE | remaster render-thread frame packets | |
| test_vfx_frozen_clouds.cpp | carbon_mclib/empty and pre-first-key curves are bounded | LIKELY-BUG-OURS | OURS mclib/gosfx/fcurve.hpp ComplexCurve::ComputeValue/ComputeSlope index `(*this)[GetKeyIndex(time)]`; GetKeyIndex returns -1 for an empty curve or a time before the first key: out-of-bounds read. Remaster eacb1e922 returns 0 for empty and clamps the index to 0 | Stuff link + mclib/gosfx/fcurve.cpp (ComplexCurve stream ctor, SetCurve, SetLinearKey); MemoryStream over a zero count |
| test_vfx_frozen_clouds.cpp | vfx_mesh/submaterials and polygon fans preserve RNG | NOT-HERE | remaster native VFX oracle gate, glm | |
| test_vfx_frozen_clouds.cpp | gos_image_pool/remove, unload and reload keep the name map consistent | DIFFERS | remaster 0a07fc58f replaced the Plug/HashOf pool with unordered_map; OURS GOSImage is a Stuff::Plug, so delete unlinks it from imageHash and the same behaviour holds by a different mechanism; the probe reads imageHash.size() | |
| test_vfx_frozen_clouds.cpp | vfx_frozen/CardCloud draw flush and clip leave RNG unchanged | NOT-HERE | remaster GPU particle batcher | |
| test_vfx_frozen_clouds.cpp | vfx_frozen/PointCloud draw flush and clip leave RNG unchanged | NOT-HERE | same | |
| test_vfx_frozen_clouds.cpp | vfx_frozen/ShardCloud draw flush and clip leave RNG unchanged | NOT-HERE | same | |
| test_vfx_frozen_clouds.cpp | vfx_frozen/PertCloud variable polygons preserve live payload and RNG | NOT-HERE | same | |
| test_vfx_frozen_clouds.cpp | vfx_frozen/card budget counts quads and resets after flush | NOT-HERE | mc2::particles::Batcher | |
| test_vfx_frozen_clouds.cpp | vfx_frozen/B6 holder: textured multipass MLR_I_MT_PMesh saves and loads back identically | LIKELY-BUG-OURS | OURS mclib/mlr/mlr_i_mt_pmesh.cpp:112, in the stream constructor, calls `multiReferenceState[i].Save(stream)` instead of `.Load(stream, version)`, so a saved multipass mesh loads with garbage states and a desynced stream; Copy() also leaks pass slots 1..n. Remaster f31aafb50 (no stock effect has an MT mesh) | after the fix: Stuff + MLR link (mlr_i_mt_pmesh.cpp, mlr_i_pmesh.cpp, mlrprimitivebase, mlrstate, mlrtexturepool, gosimagepool, ...); drop the mc2fx native reader half and glm |
| test_vfx_frozen_clouds.cpp | vfx_frozen/B6 holder: debris cloud specification saves and loads back identically | LIKELY-BUG-OURS | same root cause: the debris pieces are textured MT meshes, so OURS load fails at mlr_i_mt_pmesh.cpp:112; debris spec stream code itself matches (debriscloud.cpp) | heavy (Stuff + MLR + gosFX link); drop mc2fx catalog half |
| test_vfx_frozen_clouds.cpp | vfx_frozen/Event copy constructor copies m_localToParent | LIKELY-BUG-OURS | OURS mclib/gosfx/effect.cpp:16 copies m_time, m_flags, m_effectID but not m_localToParent; used by EffectSpecification::Copy (effect.cpp:286), so a copied spec's child events get an uninitialised transform. Remaster 573beb1f4 | Stuff link + gosfx/effect.cpp (Event needs Plug, gos heap); translate glm::mat4 to Stuff::LinearMatrix4D |
| test_vfx_native_playback.cpp | fx_playback/spec index matches linear catalog lookup and first duplicate | NOT-HERE | mc2::particles::SpecLibrary | |
| test_vfx_native_playback.cpp | fx_playback/stock classes match legacy lifecycle RNG bounds and geometry | NOT-HERE | remaster native playback, stock fixture | |
| test_vfx_native_playback.cpp | fx_playback/controlled nested loops dead-slot reuse ... | NOT-HERE | remaster native playback | |
| test_vfx_native_playback.cpp | fx_clone/added effect takes the next id and no stock id moves | NOT-HERE | SpecLibrary::CloneAs (mod fxdef) | |
| test_abl_archive.cpp | save fields: ABL native union and module census; ABL variable independent census; ABL value restore rebuilds addresses | NOT-HERE | remaster save_field_probe / abl_value_archive | |
| test_abl_environment_archive.cpp | save fields: ABL environment independent census | NOT-HERE | remaster save archive | |
| test_abl_module_archive.cpp | save fields: ABL module independent census | NOT-HERE | remaster save archive | |
| test_abl_concat.cpp | an append that fits is complete and the text stays terminated | DUP | test_str_bounded.cpp "appendBounded: appends when it fits" (OURS concat uses GameOS/gameos/utils/str_bounded appendBounded) | |
| test_abl_concat.cpp | an append that overflows is cut at the capacity and reports the dropped count | DUP | test_str_bounded.cpp "appendBounded: truncates to the buffer"; OURS returns void, no dropped count | |
| test_abl_concat.cpp | an unterminated variable counts as full and is terminated at its capacity | DIFFERS | OURS appendBounded leaves an unterminated buffer untouched (test_str_bounded "missing terminator change nothing"); remaster terminates it | |
| test_abl_concat.cpp | a destination without a known size takes nothing | DIFFERS | zero size is DUP, but OURS execStdConcat (ablxstd.cpp:661) falls back to unbounded strcat when the destination's array size is unknown; remaster appends nothing | |
| test_abl_concat.cpp | getmodule-style copies replace the text, are cut at the capacity... | DUP | test_str_bounded.cpp copyBounded cases (cut, exact fit, empty and NULL source) | |
| test_abl_concat.cpp | an append that fills the variable exactly drops nothing and one more character drops one | PORT | OURS appendBounded fills to destSize-1 and terminates | str_bounded.cpp (already linked); drop the dropped-count CHECKs, use appendBounded(dest, size, src) |
| test_abl_concat.cpp | a one-byte variable holds only the NUL and an append drops the whole item | PORT | OURS: len 0, room 0, writes only the NUL | str_bounded.cpp; drop count |
| test_abl_concat.cpp | an empty item appends nothing, drops nothing and keeps the text terminated | PORT | OURS handles "" (n = 0) | str_bounded.cpp; drop the string_view{} line |
| test_abl_concat.cpp | concat(s, s) appends the variable to itself, cut at the capacity | PORT | OURS takes strlen(src) before memmove, so self-append gives "abcabc" / "abca" | str_bounded.cpp; drop count |
| test_abl_concat.cpp | a char-array argument yields a span of its declared count and anything else yields nothing | DIFFERS | OURS equivalent is the file-static popCharArray in ablxstd.cpp:609, not a testable helper | |
| test_abl_include_path.cpp | ABL include path: mixed separators keep the directory and use '/' | DIFFERS | OURS resolves include_ inline in ablscan.cpp:660 and only recognises '/' (LINUX_BUILD everywhere, paths built with '/'); the forward-slash lines would pass, the _WIN32 backslash lines would not; no ablIncludePath helper | |
| test_abl_outarrays.cpp | all 7 cases (session reset budgets, integer output clamp, exact fit, unknown extents, paired outputs, position binding, point binding) | NOT-HERE | remaster abl_exec_shim + abl_script_events output budgets | |
| test_abl_position.cpp | getRelativePositionToObject on an object that is not a mover writes the zero vector | DIFFERS | OURS execGetRelativePositionToObject (code/ablmc2.cpp:4440) zeroes first, then writes object->relativePosition for any object, mover or not (deliberate, for coreEscort of buildings); needs ablmc2.cpp | |
| test_abl_position.cpp | getRelativePositionToObject on an unknown id writes the zero vector | NOT-HERE | OURS behaves the same (zero), but the test runs through the remaster abl_exec_shim and ablmc2_position.cpp split; OURS binding is in unlinkable ablmc2.cpp | |
| test_abl_position.cpp | getRelativePositionToObject with no output variable logs one bad_argument line | NOT-HERE | remaster argument guard (s_ablArgGuard) | |
| test_abl_stack_limit.cpp | ABL stack limit equals the storage end after resetStack | DUP | test_ablscan.cpp "ABL locals that fill the stack stop with a stack overflow, inside it" (OURS checks pushes against the allocated end, ablexec.cpp:49); AblExecContext is remaster | |
| test_pqueue_contract.cpp | HP1 the smallest key pops first | DUP | test_pqueue.cpp "pqueue: still a min-heap" | |
| test_pqueue_contract.cpp | HP2 and HP3 tie order and change on ties: the pop order the OLD heap gave | PORT | goldens were generated from the OLD PriorityQueue, which OURS mclib/pqueue.cpp still is (upHeap moves on >=) | pqueue.cpp (already linked); copy golden/pqueue_golden.h; adapter over PriorityQueue insert/remove/change/find |
| test_pqueue_contract.cpp | HP2 the NEWEST of equal keys rises above an equal parent | PORT | OURS upHeap `while (pqList[curIndex/2].key >= stopKey)` (pqueue.cpp:58) | pqueue.cpp; getItem(i) for at() |
| test_pqueue_contract.cpp | HP4 find returns the heap index of the first match, or 0 | PORT | OURS find keeps the old scan's answers (test_pqueue checks against linearFind); sentinel slot 0 gives 0 | pqueue.cpp |
| test_pqueue_contract.cpp | HP5 clear zeroes the count and the heap is reusable | PORT | OURS clear() resets numItems and the id index | pqueue.cpp |
| test_pqueue_contract.cpp | HP7 a heap sized for 4 nodes holds 5 | DIFFERS | OURS PriorityQueue is fixed-size and refuses at maxItems-1 (test_pqueue "a full queue refuses the next insert"); remaster OpenHeap grows | |
| test_pqueue_contract.cpp | HP7 the 5001 nodes the old 5000-slot open list held fit | DIFFERS | as above | |
| test_pqueue_contract.cpp | H18 change() takes a HEAP INDEX | LIKELY-BUG-OURS | the contract test itself would pass on OURS, but it pins a bug OURS still has: mclib/move.cpp:3496 GlobalMap::propogateCost calls `openList->change(door, ...)` after computing `openIndex = openList->find(door)`, re-keying whichever node sits in slot `door` (and writing past the list for a large id). Remaster f00894207 | pqueue.cpp; port as-is, plus fix move.cpp:3496 to change(openIndex, ...) |
| test_pqueue_contract.cpp | HP6 golden scripts: 2000 random A*-shaped scripts reproduce the committed hashes | PORT | same OLD-class goldens | pqueue.cpp + golden header; size 300 heap per script |
| test_pqueue_contract.cpp | OH3, OH4, OH5, OH6, OH7 (open heap growth, rekey, root rise, reallocation count, indexed rekey differential) | NOT-HERE | mc2::OpenHeap is the remaster's replacement class | |
| test_msl_node_walk.cpp | all 5 msl_node_walk cases | NOT-HERE | msl_node_walk.h cached-order walk is remaster | |
| test_fx_native.cpp | all 7 fx_native cases | NOT-HERE | remaster fx_catalog native format | |
| test_vfx_frozen_driver.cpp | all 4 cases | NOT-HERE | remaster contract-process drivers, gates | |
| test_authored_order_seam.cpp | ABLExec/stack overflow stops every push with both softfail flags enabled | NOT-HERE | AblExecContext, softfail throw; OURS overflow covered by test_ablscan.cpp stack tests | |
| test_authored_order_seam.cpp | CarbonABL/binary array assignment uses declared byte extents | LIKELY-BUG-OURS | OURS mclib/ablxstmt.cpp:253-272 copies every array (integer and real too) with `strnlen(src, ...)`, so a non-char array assignment stops at the first zero byte: {0, 0x11223344, -9} copies nothing and writes a 0 into dest[0]. Remaster dd56665c4 (and cd1986c71) uses strnlen/copyBounded only for char arrays and memcpy(min size) otherwise | ABL already linked; port to the test_ablscan.cpp harness (ablTestCompile + getStaticData) |
| test_authored_order_seam.cpp | ABLCompile/syntax rejection rolls back before the next compile | NOT-HERE | needs remaster ABL_liveBlocks arena and rollback | |
| test_authored_order_seam.cpp | ABLArena/the environment owns its blocks | NOT-HERE | remaster ABL arena | |
| test_authored_order_seam.cpp | ABLSave/* (6 cases: completed orders, tagged values, tagged and legacy arrays, tagged restore, corrupt value records, corrupt module records) | NOT-HERE | remaster tagged ABL save format | |
| test_authored_order_seam.cpp | ABLCompile/statements includes and library calls preserve parent bytecode after rejection | NOT-HERE | remaster compile rollback | |
| test_authored_order_seam.cpp | ABLExec/two contexts interleaved through a host call match the serial runs | NOT-HERE | AblExecContext (OURS has one global executor) | |
| test_authored_order_seam.cpp | ABLGuard/stock fatals return and profile warriors retry before quarantine | NOT-HERE | remaster ABL quarantine | |
| test_authored_order_seam.cpp | StringOwnership/copies detach...; serialized length and payload | NOT-HERE | remaster string ownership types | |

Not covered here (other areas): the game-level cases in test_authored_order_seam.cpp, test_authored_movement_fixture.cpp,
test_combat_retirement_seam.cpp, test_object_value_codec.cpp, test_mech_loadout_stock.cpp, test_appearance_rng.cpp,
test_object_zero_new.cpp, test_prop_lod_state.cpp, test_frame_graph.cpp, test_world_light_tags.cpp, test_precook_pack.cpp,
and the file-format tests that include file.h/inifile.h/packet.h/fastfile.h/csvfile.h.

## Counts (individual TEST_CASEs, grouped rows expanded)

245 cases: PORT 15, DUP 8, LIKELY-BUG-OURS 14, DIFFERS 14, NOT-HERE 194.
