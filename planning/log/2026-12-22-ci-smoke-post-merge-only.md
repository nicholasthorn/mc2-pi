# 2026-12-22: smoke runs after the merge, with no label to ask for it sooner (`ci/smoke-post-merge-only`)

Smoke moved to after the merge on 2026-12-15, with a label, `smoke`, for risky
PRs. By 2026-12-22 six of nine architecture PRs carried it, and each run took 25
to 33 minutes against 7 to 12 for `ci.yml`. The user decided to drop the label.

- `smoke.yml` runs on a PR only for multiplayer code and smoke's own files. The
  label is ignored on PRs that still have it.
- The rules say so, and that a merge the user has asked for is not held for
  checks still running (a failed one is fixed first).
- `ci.yml` (builds, unit tests, shaders, cppcheck) still runs on every PR.

The accepted risk: a broken mission shows on `pi-port` about half an hour after
the merge, in the issue "Smoke is failing on pi-port", not on the PR.
