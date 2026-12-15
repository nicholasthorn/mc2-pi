The ImGui overlay (`REMASTER-ALIGNMENT.md` item 17, first part, PR #288): Dear ImGui
1.91.8 in `thirdparty/imgui` and `gos_overlay`, one modal screen over the
interface, drawn by both renderers and fed from GameOS's own pointer, so mouse,
touch and the VR controllers reach it alike. No game screen uses it yet:
`MC2_OVERLAY_TEST=1` opens a test one. The GAME RULES screen is next.
