# Dear ImGui 1.91.8, docking branch (vendored, unmodified)

Upstream: https://github.com/ocornut/imgui, tag v1.91.8-docking. Every file here but
`karla_font.inc`, `OFL.txt` and this one is upstream's (checked against the tag's blob hashes);
the demo, the other backends and the fonts folder are left out. Licence: MIT (`LICENSE.txt`).

Same version as the Vulkan remaster's `3rdparty/imgui`, which adds one hook to `imgui.cpp` for
its UI scripts; ours has no such change.

Nothing includes this directly but `GameOS/gameos/gos_overlay*.cpp` and the game's overlay
screens, through the `mc2_imgui` target. The GL backend is compiled by
`GameOS/gameos/gos_overlay_gl.cpp`, after `utils/graphics.h`, so it uses the engine's own GL
functions (GLEW, or GLES 3.1) and not a loader of its own.

`karla_font.inc` is the overlay's font, Karla Regular, packed (SIL Open Font License 1.1,
`OFL.txt`), so no data file has to ship for it.
