# 2026-12-18: engine hardening from the remaster (`fix/remaster-engine-hardening`, PR #327)

Back-ported from the Vulkan remaster (`c5bc87466..043494543`): memory
streams (fixed and borrowed-buffer writes, pointer moves, string reads),
compbase master IDs, gui widgets (drop list rects, child removal, font
height, animation name), gosFX (card width, unknown effects, particle,
vertex and profile counts, point lights, a bounded tube UBias repair),
the ASE line reader and parent chains, ABL module counts and value
parameters, an MLR save, GameOS file streams, glyph files, texture and
font handles, the resource library, FindNextFile, and TGA files read
through the fuzzed memory loader. Held for a gameplay decision: ABL
pushByte, the msl frame clamp, special-area cells. `[STATEHASH]`
unchanged at 3000 frames, GL and GLES.
