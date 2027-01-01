# Orders, saves and the tutorial from the Vulkan remaster, batch 8 (2027-01-01)

Branch `fix/remaster-play-orders`. Their `main` read at `1d95a99dd3`; it was
force-pushed since the last reading (`8f8195664` is now `b5ac7963cb`). Faults
in ordinary play. Nothing here changes what a unit can do or how well.

**Orders**

- An order given while the last one is being finished is kept, not dropped
  (a2572108ca, 34f9fc72e1). After an alarm it still runs once, not twice.
- A capture order on a building that is destroyed first ends, with the radio
  line, instead of walking to the wreck for ever (59a1772131).
- A unit pushed out of the area its route starts in plans a new route
  (389cf417bf). A path search that starts outside its part of the map is no
  path (779d5d0903); it wrote outside the map's cells.
- An attack or capture goal with no target left is over (99f84d98a9,
  14a13302b3).
- Jump orders in a group go to the point that was clicked (f87ac48dec).
- RUN and GUARD show and answer their own state (f877db8b1c).
- Choosing a unit in the force bar as what to guard or repair does not also
  select it (5022f7c39f).

**Saves**

- Support paid for and not placed yet is given back in the save: loading it
  lost the points (f341209a46). This includes the Quest's save when it is put
  aside, and MC2X's support units.
- The camera comes back where it was, with its turn and tilt (dea040bc29). The
  zoom does not, as in theirs.
- The music that was playing plays on (401c901825). An older save has no
  `Music` line, and starts as before.
- Torso turn and gesture stay as loaded (2142e832fb).
- Loading while support is being placed keeps the support buttons busy
  (ae9fde6450).

**Other**

- A repair bay that repairs no one stops its animation (c62e879262).
- RESTART of the tutorial loads its script again, and the first-time help of
  the purchase screen and the mech lab is cleared for both (903bbf5e3f,
  662a4fbdd1).

**Checked**: Linux x64 desktop GL, GCC: build, unit tests, cppcheck, and
missions mc2_03 (saved and loaded), mc2_10 and mc2_16 (saved, loaded and
played on, compared tick by tick) and mc2_05 with the menu walks. GLES, Clang,
arm64 and Windows: built by CI only. Not seen on a screen.
