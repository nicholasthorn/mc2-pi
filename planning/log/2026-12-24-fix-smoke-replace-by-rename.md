# Test scripts no longer crash another session's running game (2026-12-24)

Branch `fix/smoke-replace-by-rename`. Scripts only: no engine change.

A game playing a long film segfaulted when the film ended, about one run in three on a busy
machine: a jump to a small address (0x18060) from `gos_GetResourceString`. The cause was not in
the game. `smoke.sh --build-dir` (and `bench.sh`, `net_smoke.sh`, `net_content_smoke.sh`,
`trace_mission.py`) copied `mc2` and `libmc2res_64.so` into the game directory in place. The
game directories on the machine share that library through links (one file, five names), so a
copy by any session emptied and rewrote the file under every running game. A running game then
lost the addresses the loader had filled into the library, and its next string lookup jumped to
the address as the file holds it.

They now go through `scripts/install_build.sh`: each file is copied beside its place and renamed
over it, so a running game keeps what it loaded, and the directory gets its own file in place of
a link.

Verified (WSL, desktop GL, llvmpipe, Omnitech data, a 50 s film at a campaign's start):

- The library copied in place during the film: exit 139, as before. Copied beside and renamed:
  passes. Left alone: passes.
- The changed `smoke.sh --build-dir` with `install_build.sh` run again during the film: passes.

Not verified: `bench.sh`, `net_smoke.sh`, `net_content_smoke.sh` and `trace_mission.py` were not
run after the change (the same one line in each). Sessions on an older checkout of these scripts
still copy in place until they update.
