# 2026-12-22: one list of everything players must share (`refactor/net-shared-files`)

Last step of phase 5 in `ARCHITECTURE-REFACTORING.md`. What the lobby compares
was spread over four functions in `multplyr.cpp`: the mission's files, the units
and rules, and the mech bay's. It is now one ordered list, `code/netfiles.h`,
with unit tests that pin its order and how the hash is made. The hash, the
protocol and who may join are as before.

The check's log now has a line for each file (`[NETFILE] <path>: <hash> <size>`),
so when a player is refused, their log and the host's show which file it is.
`scripts/net_content_smoke.sh` checks that they name exactly the changed one.
