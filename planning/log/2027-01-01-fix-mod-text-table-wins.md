# 2027-01-01: a mod's text library wins over the game's table (branch `fix/mod-text-table-wins`)

**The problem.** Under MechCommander Omnitech the pilot Lynx was shown as
"Unassigned" and Hunter as "DARKPRIEST", each without a large portrait (the
portrait is found by the name; a Quest log had the two missing
`mcl_pr_*.tga` files). Omnitech's `mc2res.dll` names them at ids 42028 and
28935, where the game's own table has those stock texts, and the DLL only
filled gaps.

**How wide it was.** Omnitech's DLL (4,281 strings) and the game's table
(4,006) share 3,990 ids. At 228 the text differs for real (not case, not a
placeholder): the two pilots, weapon and ammunition names, the specialist
skills (which Omnitech has at other ids, so the wrong skill was named),
ribbons, and "MechCommander Omnitech" for "MechCommander 2". Every one read
is Omnitech's intent. Compared with a script over both tables; nothing of
Omnitech's is in the repo.

**The fix.** `mc2res.dll` is its game's whole table, as `mc2xres.dll` is,
so its text wins and the game's table fills what it lacks
(`chooseResourceString` lost its flag; `gos_GetResourceString`). A
placeholder still never replaces real text. A stock game folder has no such
DLL, so stock is untouched.

**Verified.** Unit test `chooseResourceString` rewritten for the one rule.
`scripts/check.sh` on Linux x64 GCC, desktop GL. Run headless under
Omnitech (llvmpipe, a campaign start through the front end): the log says
"4281 strings from mc2res.dll over the game's table" and the unit bar reads
HAWK, HUNTER, LYNX with their pictures (before: DARKPRIEST, HAWK,
Unassigned). Not built locally: Clang,
arm64 GLES, MSVC (CI). Not run on the Quest.

**Left.** On Windows the game's own library is also called `mc2res.dll`; it
has no string table of that kind and is passed over, as before (not run).
A mod that ships a partial `mc2res.dll` with different text at a stock id
now shows its text there; none is known.
