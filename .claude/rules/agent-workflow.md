# Agent workflow: worktrees and three tiers of checks

Cheap checks locally on every commit; the full matrix and the smoke missions
on GitHub CI, through a draft PR opened early. The goal is fast commits
without letting untested or tangled code pile up, and without several
sessions queueing for the same WSL CPUs to repeat what CI does anyway.

## Setup: two permanent worktrees per session

A new worktree means a new build directory, and so a build from scratch:
about 11 minutes on Windows, half of it the network libraries. Worktrees are
therefore kept and reused. Each session works in a pair of permanent
worktrees, and a new branch goes inside a free one, where the build then
recompiles only what differs from that worktree's last branch.

- **Pairs.** The worktrees are `../mc2-wt<N>a` and `../mc2-wt<N>b`. Each keeps
  its own build directories for good, one per renderer: `build64` inside it
  on Windows, `~/mc2-build/wt<N>a/gl` and `~/mc2-build/wt<N>a/gles` on Linux /
  WSL, configured once from inside the worktree with
  `scripts/configure_build.sh --name wt<N>a` (and again with `--gles`). The
  script prints the build directory, and sets it up to share compiled objects
  (ccache), the SDL3 build and the source archives with every other worktree,
  so even a new pair's first build is mostly cache hits.
- **In WSL, build with `scripts/build.sh`, never `cmake --build`.** Slow builds
  here were not short of processors: they were waiting for files. WSL reads a
  Windows disk (`/mnt/c`) about 50 times slower than its own, and more jobs do
  not help. So `configure_build.sh`, `build.sh` and `check.sh` keep a copy of
  the worktree on WSL's disk, `~/mc2-build/<name>/src`, bring it up to date in
  a second or two each time, and build that (`scripts/native_source.sh`). Edit
  only the worktree, as before: edits in the copy are undone. `cmake --build`
  alone would build old source, so it fails there. So does the `check.sh` of a
  branch from before this: merge `pi-port` into that branch.
- **Keep other heavy file work off `/mnt/c` too:** game directories, logs,
  sanitizer and scratch builds, and searches run inside WSL. A build directory
  configured by hand from `/mnt/c` is the slow case; `check.sh` warns about it.
- **Build narrow.** WSL's processors and 8 GB are shared by every session.
  `scripts/build.sh` and `scripts/check.sh` limit themselves (half the
  processors, and they wait while the machine is loaded); set
  `CMAKE_BUILD_PARALLEL_LEVEL=4` when several sessions are building.
- **Claim a pair when the session starts.** `git worktree list` shows which
  worktrees are locked. Take the lowest `N` whose two worktrees are both
  unlocked, and lock them with the session's name:
  `git worktree lock --reason "<session>" ../mc2-wt<N>a` (and `b`). If every
  pair is locked, add a new one with
  `git worktree add --detach ../mc2-wt<N>a pi/pi-port` (and `b`) and configure
  its build directories; only its first build is a full one.
- **A new branch goes in a free worktree of the pair.** Free means no
  uncommitted changes and its branch pushed or landed:
  `git -C ../mc2-wt<N>a fetch pi && git -C ../mc2-wt<N>a switch -c <name> pi/pi-port`.
  Two worktrees let a session start the next branch while the last one waits
  on CI or review.
- On Windows + WSL: a worktree made by Windows git stores a `C:/` path that
  WSL's git cannot follow. `scripts/check.sh` falls back to Windows `git.exe`
  through interop; git 2.48+ on both sides with
  `git config worktree.useRelativePaths true` avoids the problem.
- Never edit, build or run in a worktree or build directory locked by another
  session. The main checkout is the user's. A lock whose session has ended is
  cleared by the user, not by another session.
- **The main checkout stays on the latest `pi-port`, with no work in it.**
  Sessions read `CLAUDE.md` and these rules from it, so an old one gives every
  session old rules. `scripts/update_main_checkout.sh` fast-forwards it when a
  session starts (`.claude/settings.json`); run it again after a merge. If it
  says NOT UPDATED, tell the user the reason it gives, and offer to move what is
  in the way to a branch. Never leave commits or edits there, plans and docs
  included: those go on a branch in your worktree and to a PR.
- **When the session ends:** leave both worktrees clean (work is committed and
  pushed, or dropped only with the user's say-so), detach them with
  `git switch --detach pi/pi-port` so they hold no branch, and
  `git worktree unlock` both. Do not remove them.
- When a branch has landed, delete it locally (`git branch -d <name>`) once no
  worktree has it checked out.
- WSL is one machine shared by every session: same `/tmp`, same process
  list, same CPUs. To wait for your own command, run it in the background
  and wait for that process; never poll with `pgrep -f smoke.sh` or similar,
  which also matches other sessions' runs.

## Tier 1: every commit (minutes at most)

```bash
scripts/check.sh --build-dir <build dir of the renderer you touched>
```

Incremental build, unit tests, shader validation when `shaders/` changed,
the legacy-idiom ratchet when C++ changed (`tools/cxx17_ratchet`, counts
may only go down), cppcheck on the changed `.cpp` files and on up to 4 files that
include a changed header, and checks on the changed lines: line
endings kept (legacy files are CRLF, new ones LF), no em dashes, trailing
whitespace (warning only). Pass a second `--build-dir` to cover both renderers.

Also before each commit:

- Read your own diff.
- Pure logic gets a unit test first (`testing-conventions.md`, "Where TDD
  applies").

No missions and no review agents at this tier.

## Tier 2: every batch, on CI

A batch is 3 to 5 commits or one finished logical step.

- Push to `pi`. After the first batch, open a **draft PR** against `pi-port`:
  `ci.yml` runs only on PRs (and pushes to `pi-port`), so the draft PR is
  what puts the branch on CI. Later batches are pushes to the same PR.
- CI then does the batch checks: `ci.yml` (four configurations, unit tests
  also under ASan + UBSan, shader validation, cppcheck on changed files). Do
  not repeat those locally.
- **The smoke missions run after the merge**, not on the PR (`smoke.yml`: five
  missions at 3000 frames on x64 desktop GL, arm64 GLES and x64 sanitized).
  Only multiplayer code (`scripts/ci_multiplayer.sh`) and smoke's own files
  run it on the PR; the label `smoke` no longer does anything (2026-12-22).
  When a change could break a mission in a way unit tests cannot see (the
  renderer, mission loading, saves, object lifetimes, the ABL VM), run
  `scripts/smoke.sh` on one or two missions it touches, locally, and say in
  the PR what ran.
- **If the issue "Smoke is failing on pi-port" is open** (`gh issue list
  --repo nicholasthorn/mc2-pi`), say so whenever you report a PR as ready: the
  cause is fixed or reverted before anything else is merged. The session whose
  PR caused it fixes it before its next item. A failure in setup steps only is
  re-run first; the issue says when that is the case.
- **Review while CI runs, not after it.** In the same turn as the push that
  starts CI (opening the draft PR, or a later batch's push), start
  `/simplify`, then `/code-review` on the commits since the last batch. Do not
  wait for CI to pass, or for the branch to be clean, before starting them:
  review and CI check different things, and waiting only adds the CI time to
  every batch. A red CI run and review findings are fixed together, in the
  next push.
- **Turn on Auto-fix in the turn that opens the draft PR** (the desktop
  app's watch on the session's PR). The app then wakes the session on a
  failed check, a merge conflict or a review comment, and the session fixes
  it and pushes without being asked. Nobody should have to ask a session to
  "check CI": never poll CI yourself either (no `gh` loops, no scheduled
  wake-ups). Where Auto-fix is not available (a terminal session), say so in
  the PR description, and check the last run once at the start of each later
  turn.
- A red run is fixed before the next batch.
- After a green run, a push that changes only docs (`*.md`, `planning/`,
  `.claude/`), or only merges `pi-port` in, skips both workflows
  (`scripts/ci_skip.sh`). Syncing with `pi-port` therefore costs nothing; a
  conflict fix that changes code runs everything. Code that came in from
  `pi-port` is tested in combination with yours only by `pi-port`'s own run
  after the merge.
- **Sync only for a conflict**, or for something on `pi-port` you need. GitHub
  does not ask for an up-to-date branch, and a sync pushed while a run is
  going cancels that run and starts it again.
- **Stay out of lines every PR edits.** The log entry is a file of its own
  (`planning/log/`), a new test needs no line in `tests/unit/CMakeLists.txt`,
  and a list you add to is kept in alphabetical order, not appended to.
  `planning/PROGRESS.md` still merges with `merge=union` (`.gitattributes`)
  for the edits it does get; GitHub ignores that and may show a conflict until
  a local merge is pushed.

Run `scripts/check.sh --level batch` (both renderers plus a local smoke)
only when CI's round trip is the slower path:

- debugging a crash or sanitizer finding, where you need the logs now;
- a change to GLES-only code or shaders, when one local GLES build catches a
  mistake faster than waiting for the arm64 job.

## Tier 3: the PR

- `/simplify`, then `/code-review high` on the whole branch, started in the
  same turn as the last code push, while CI runs on it. Do not wait for CI to
  pass first. Fix real findings; list the ones you defer in the PR
  description.
- Mark the PR ready once both are done and the review findings are handled.
  Do not hold it for CI: you would have to be asked to look. A red run on the
  final push comes back through Auto-fix, and you then fix it and say so.
- When the user has said to merge, "ready" means the same: do not hold the
  merge for checks that are still running, smoke least of all. A check that
  has failed is fixed first.
- The PR description says what was verified where (which renderer, which
  platform, run or only built).
- Write the log entry, `planning/log/<date>-<branch>.md` (see `CLAUDE.md`).
- Pi hardware runs (`scripts/bench.sh`) only on request.

## Keep going: stop only for a decision

The user runs several sessions at once. A session that stops after each push
and waits to be asked "what's next" turns the user into its scheduler, and a
stopped session then tells them nothing.

- **After a PR is ready, report once and carry on.** Say "ready to merge"
  with the PR number, in the format `CLAUDE.md` asks for, then start the next
  item of your brief (the next step of the plan or roadmap you were given) on
  a new branch in your pair's free worktree. Do not wait for the merge, for
  CI, or for an acknowledgement. If the next item needs the unmerged one,
  branch from it and say so in the new PR.
- **Stop, and ask, only when the next move is the user's:**
  - a choice between designs that changes what the game does or how a mod
    must be written;
  - anything "Kept as shipped", or a new case like it (`code-conventions.md`);
  - merging (never yours), a force push, deleting something you did not make,
    or anything else that cannot be undone;
  - work that needs the headset, the Pi or a display;
  - a failure you have tried to fix and cannot, with what you tried;
  - the end of your brief, with nothing written down to do next.
- **Ask well.** One question, the options, and your recommendation, so it can
  be answered in a word. Carry on with whatever does not depend on the answer.
- **Not a reason to stop:** CI is running; a PR is waiting to be merged; a
  check is slow; you would like the work so far confirmed.
- This does not widen what a session may do: never merge, never push to
  `origin`, never work in another session's worktree.
