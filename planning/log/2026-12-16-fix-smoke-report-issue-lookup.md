The smoke report finds its own issue again (`scripts/ci_smoke_report.sh`): it
searched for `app/github-actions`, which matches nothing, so "Smoke is failing
on pi-port" (issue 292) stayed open through runs that passed, and a second
failure would have opened a second issue. The test's stand-in for `gh` answered
any search; it now answers only the name GitHub does.
