# 2026-12-22: remaster fixes, batch 3 (`fix/remaster-batch-3`)

From the Vulkan remaster at `4d457631b`. The unit info panel no longer lists
equipment a unit does not have (its "none", 255, was held in a signed char:
646d6514e). Cancelling a mech purchase keeps the mechs' colours (ff26f090f).
Out-of-range counts in a damaged save (path locks, alarm triggers, target
priorities) are dropped, a script that skips target priority entries no longer
brings back old ones, and a pilot's kill list is cleared at its own size
(e35338aa9). A vehicle profile with more than 72 items is refused, as a mech's
is (cb70c4314). Firing at a mover with no pilot no longer crashes (37b6b457d).
`gosFileStream`'s READWRITE and APPEND modes do what `toolos.hpp` says
(3c4db4322); two `STOP` messages are no longer used as format strings
(0ccddc594).

Left for a decision: a campaign reloaded part way through a mission group
appears to be paid the next mission's `AdditionalCBills` again (c73db5d08).
