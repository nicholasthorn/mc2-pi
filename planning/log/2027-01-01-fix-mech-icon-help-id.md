# 2027-01-01 fix/mech-icon-help-id

A Quest playthrough logged "Requested string id: 1818386803 not found" (the bytes "sabl") 93 times
on the screens between missions. `LogisticsMechIcon`'s constructor never set `helpID`, every icon
copies the template's, and only the pilot ready screen gives its icons one: pointing at a filled
slot of the mech bay asked for the help text of whatever was in memory, every frame. The
constructor now sets it to 0 (no help text), before the copy. Shown on desktop GL under llvmpipe
with a temporary print and `MALLOC_PERTURB_`: the template's id was the fill byte repeated
(0x5A5A..., then 0xC3C3...). Nothing else reads the field, and the other item classes built from a
template take their help id from `aObject`, which sets it. PR #419.
