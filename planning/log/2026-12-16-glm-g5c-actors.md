Stuff math to glm, G5c (`REMASTER-ALIGNMENT.md` step 10, plan
`future-features/STUFF-TO-GLM.md`): the actors' own math (`genactor`,
`bdactor`, `gvactor`, `mech3d`: model placement and turning, effect and light
placement, vehicle tilt, jumps, blown-off arms, the headset ray test against
buildings) on glm with the exact helpers. The four actor headers no longer
include the bridge. What only passes between the camera, terrain and
appearance interfaces stays on Stuff until those convert.
The torso and turret turn and the blown-off arm's flight are one function each
now. `[STATEHASH]` unchanged on desktop GL and GLES, bench screenshots
byte-identical. Found and left as shipped: a destroyed vehicle's explosion is
updated at the map origin (`GVAppearance::updateGeometry`).
