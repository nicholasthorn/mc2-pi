# 2026-12-24: fix/movers-radius-sortlist

`getMoversWithinRadius` (`code/ablmc2_camera.cpp`, behind the scripts' unit-count and threat queries) kept its sort list at `MAX_CONTACTS_PER_SENSOR` (200) while it walks every mover, up to `MAX_MOVERS` (255), and its callers pass 255-entry lists. `SortList::setId` ignores an index past the end, but `getId` does not check: with more than 200 movers in range the ones past 200 were dropped and the result was read from past the sort list's memory. The list is 255 now. Found in the review of PR 407, which fixed the same assumption in the contact lists.

Verified: `scripts/check.sh` on Linux x64 GCC, desktop GL. Not run: no stock or converted mission has more than 200 movers in one radius, so no mission run reaches the changed case.
