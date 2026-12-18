# 2026-12-18: save hardening from the remaster (`fix/remaster-save-hardening`, PR #325)

Back-ported from the Vulkan remaster (`c5bc87466..043494543`): list counts
read from a save (pilot kill and attacker lists, logistics variants,
pilots and inventory, campaign groups and missions, mission parts) are
bounded before they index an array or drive a loop; the logistics loops
stop at the first missing block; a pilot's FileName no longer overflows
its buffer. No save format change. Skipped: the remaster's staged save
(ours truncates the old save in place, a follow-up). `[STATEHASH]`
unchanged at 3000 frames, GL and GLES.
