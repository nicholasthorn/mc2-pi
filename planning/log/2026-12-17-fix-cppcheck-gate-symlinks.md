2026-12-17: the cppcheck gate checks again in build directories made by
`scripts/configure_build.sh`: their `src` link put every finding outside the
checkout as `abspath` saw it, so the gate dropped them all and `check.sh`
passed what CI failed (PR #300). Paths now go through `realpath`, the `-i`
excludes also name the linked source, and findings that all lie outside the
checkout exit 2 instead of passing.
