# 2026-12-22: one list of the files players must share (`refactor/net-content-list`)

First step of phase 5 in `ARCHITECTURE-REFACTORING.md`. The lobby's data check
listed the pilots' files and the mechs' sheets with its own copy of the code
`LogisticsData` loads them with. Both now ask `code/logistics_files.h`, which is
unit tested. The order is the old one, so the hash is too (`142fdfe6` for stock
`mc2_m08`'s lobby, before and after): old and new builds still play together.

Also found out, with a host and a client on one machine and a mod that changes a
single script on one end: the lobby lets every script difference in, and only
the mission script runs on a client (`NETWORKING.md`, "Which scripts matter to
both players"). Nothing refuses on it yet.
