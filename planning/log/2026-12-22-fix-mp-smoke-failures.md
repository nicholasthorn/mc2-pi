# 2026-12-22: three multiplayer smoke failures (`fix/mp-smoke-failures`)

Smoke on `pi-port` went red after PRs #343 and #344, which only made the
two-process battles run; the bugs are older (PR #349).

- **A client lost its results when the host left first.** Between "game
  over" and the results a client plays out the mission's last seconds. A
  host that closed its results in that time ended the client's game as a
  draw, with no results. The host going now counts only while the game is
  undecided (`Session::hostLostInPlay`, with a unit test).
- **Menu art freed while a screen still held it.** `GOSImage` passed its
  texture's slot to `removeTexture`, which takes a gos handle, so each
  effect texture took a user from whichever texture had that number, at
  every mission's end (2001 code, in upstream too). It no longer releases:
  the texture manager's flush frees effect textures with the mission.
- **The mech bay battle could end before its events.** The scenario stages a
  mine, a repair and a capture every 300 frames drawn, and on a slow
  machine a duel is over by then. It has its own, `bench/net_mechs.fit`,
  which stages them every 30.

Checked on GLES (llvmpipe). Two games in a row: 8 of 8 battles failed
before, 4 of 4 pass. The mech bay battle with the client held at "game over"
until the host had quit: fails before, passes now. The mech bay
battle on one CPU: 1 of 2 failed as in CI before, 4 of 4 pass.
