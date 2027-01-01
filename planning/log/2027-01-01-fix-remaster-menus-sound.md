# Menu and sound fixes from the Vulkan remaster, batch 6 (2027-01-01)

Branch `fix/remaster-menus-sound`. Their `main` read at `8f8195664` (0.2.1).

**Menus**

- Selling the last stored mech of a design while another is deployed left its
  row in the shop, pointing at the mech just deleted (eb5c8e715). Selling
  plays one sound (a212998c7).
- Mech lab, the dialog for a design with parts no longer sold: it asks before
  saving over a saved design (314319627, d312e2d0a), through the same prompt
  as the ordinary one, and a click on the prompt no longer reaches the buttons
  under it. It leaves with its own animation (ed9793712).
- Options: Cancel puts the volumes back (the sound tab copied its sliders over
  them); Alt or a Windows key alone is not taken as a hot key (3b55fabd4).
- A screen wider than 1920 gets the 1920 loading screen and key reference, not
  the 640 ones (3b55fabd4, which uses 1600). One choice for both screens,
  `code/layoutsuffix.h`.
- An order's waypoint row follows its hot key from a key with Ctrl, Shift or
  Alt (e05e63cb3). Ours compares those too: theirs moves J's waypoint row when
  another order leaves Ctrl+J.
- The salvage screen shows a wreck in the colours it had (ab205159f); the red
  and green channels were swapped.

**Sound**

- The rain fades out when it ends (e0bb741a5); rain that starts again during
  the fade is not faded.
- The music slider keeps each track's own volume (3fa74b500).
- With the radio queue full, an urgent message drops only the last one and
  frees it (ca565d186); it lost two, and the second pilot stayed marked as
  talking.
- Loading a save in a mission stops the old mission's voice line (48bff8840).

**In the mission**

- Objective markers flash for every objective, not only the first (f1615dedb).
- A building's second effect stays at its own place (eed944101).
- Debris: the box that decides whether it is drawn no longer skips a piece
  (7e15f33bd).
- A bomber on its way in when the game was saved flies in again after the load
  (a8c98bbf3, that part); a sensor round over water keeps its effect
  (f7b36194e).
- The info panel's unit icon is freed with the mission (183380e68).
- An autosave that cannot be written is logged (ours).

**Left**

- From 3b55fabd4, what belongs to their defs menus, debug keys or graphics
  panel, which we do not have.
