# 2026-12-24: fix/movers-radius-sortlist

`getMoversWithinRadius` (`code/ablmc2_camera.cpp`, behind the scripts' attack-plan and best-target queries) keeps a 200-entry sort list while it can count every mover, up to 255. `SortList::setId` ignores an index past the end, but `getId` does not check: with more than 200 movers in range the result was read from past the sort list's memory. The count is now capped at the list's size. Found in the review of PR 407.

The list was not made larger, on review: `SortList::sort` orders the whole list and `calcAttackPlan` and `calcBestTarget` break ties by position, so a 255-entry list could pick a different target among units of equal threat, depending on the C library's `qsort`. The cap changes nothing for 200 movers or fewer. More than 200 seems out of reach anyway (the engine hands out at most 199 pilots).

For the same reason the contact sort list goes back to 200 entries (`code/contact.cpp`): PR 407 had made it 255 with the working lists beside it. Those stay 255, which is what stopped the overflow; a sorted list of more than 200 contacts is cut to 200.

Verified: `scripts/check.sh` on Linux x64 GCC, desktop GL. Not run: no mission reaches the changed case.
