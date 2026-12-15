A cut of several shots (`INGAME-CUTSCENES.md`, PR #281, on #279 and #278): a
`[[cutscene]]`'s `shots = [...]` plays any mix of fly-in, look and staged shots
back to back with hard cuts (a fly-in only last); in the headset each shot is a
held pose joined by a hard cut, or a fade with `vr_join = "fade"`. The campaigns
repo's `direct.py spec` writes a storyboard's picks as such a cut; Thorin's th01
win cut is three shots (mc2-campaigns PR #5). Played headless (llvmpipe, desktop
GL, `--autoplay`), flat and with `MC2_VR_PATHS=1`. Not checked: GLES, the Quest,
how comfortable a hard cut is in the headset.
