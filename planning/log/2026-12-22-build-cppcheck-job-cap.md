# 2026-12-22: cppcheck leaves room for the other sessions (`build/cppcheck-job-cap`)

`scripts/build.sh` limits a build to half the processors, or to
`CMAKE_BUILD_PARALLEL_LEVEL`. The cppcheck step of `scripts/check.sh` did not
follow: it ran one job per processor (16 here) whatever the caller had set, while
three other sessions were building.

`scripts/cppcheck_gate.py` now uses the same limit when `-j` is not given.
CI's jobs pass `-j "$(nproc)"`, so they run as before, and what is checked does
not change. One session's check on a quiet machine can take longer.
