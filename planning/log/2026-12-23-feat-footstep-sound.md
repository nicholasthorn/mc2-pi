# 2026-12-23: footstep sounds, step 1 (`feat/footstep-sound`)

Mechs in sight are heard as they walk: louder and deeper with weight, quieter
with the camera's distance (the head's, in VR), from two recordings every sound
bank already has (`future-features/FOOTSTEP-SOUND.md`, which lists what the
code corrected in the spec). They have mixer channels of their own, so no weapon
loses its sound; `FootstepSound` in More Options is Off, Quiet or Normal, and
`MC2_LOG=audio:debug` prints each step. GameOS can now play a channel at another
pitch. Nobody has heard it yet: the user judges it by ear before step 2 (terrain).
