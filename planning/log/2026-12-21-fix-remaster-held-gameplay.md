# 2026-12-21: the held gameplay fixes from the remaster (`fix/remaster-held-gameplay`)

The seven Vulkan remaster fixes held back from PRs #325 to #327 because
they touch code that decides play: ABL `pushByte` clears the whole stack
item (beda729f7); an unarmed mech's status rating is no longer 0/0
(952f2841f); a hit table row under 100 gives no hit instead of an index
past the armour, and mech creation survives an empty sensor pool
(cad7a17e3); a mover is not added to its team's roster twice
(e71cbad67); an animation frame past its track is clamped (53878137a);
a special area over 49 cells no longer writes into the next
(e6c776256). Ported once a sweep showed no change in play: all 24 stock
missions (desktop GL, four of them on GLES too) and 22 Omnitech missions
across its four campaigns, `-deterministic` at 3000 frames, gave the
same `[STATEHASH]` on `pi-port` and on the branch, and a temporary log
at each fix showed none of them firing on that data.
