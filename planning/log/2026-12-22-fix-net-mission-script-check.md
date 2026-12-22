# 2026-12-22: a network game refuses a different mission script (`fix/net-mission-script-check`)

Phase 5 of `ARCHITECTURE-REFACTORING.md`. Every machine runs the mission's
script, but the check of the players' files left it out: a client with a mod that
ended the mission from its script was let in, and dropped out alone.

The user decided that such a player is refused. The map's hash now covers the
script the mission names and the files it includes (`code/mission_script_files.h`),
so the refusal is the one a different copy of the map already gets. The warriors'
brains run on the host only and may still differ. The protocol goes to 14, so an
older build is told it is another version, not that its files differ.
