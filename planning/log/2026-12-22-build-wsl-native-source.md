# 2026-12-22: WSL builds read the source from WSL's disk (`build/wsl-native-source`)

Slow WSL builds were waiting for files on the Windows disk, not for processors.
`configure_build.sh`, `check.sh` and the new `build.sh` now build a copy on WSL's
disk, brought up to date each time by `scripts/native_source.sh`: with 4 jobs,
recompiling 24 files went from 109 to 133 s down to 28 to 32 s.
