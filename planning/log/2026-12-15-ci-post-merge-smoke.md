The smoke missions run after each merge instead of on every code PR (decided by
the user): `smoke.yml` on pushes to `pi-port`, one run at a time, never
cancelled, with an issue opened on a failure and closed by a later pass
(`scripts/ci_smoke_report.sh`). PRs that change multiplayer code or smoke's own
files, or have the label `smoke`, still run it before the merge. `ci.yml` on
`pi-port` no longer cancels a run that has started.
