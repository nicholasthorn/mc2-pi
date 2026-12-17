2026-12-17: the cppcheck gate checks again in build directories made by
`scripts/configure_build.sh`: their `src` link put every finding outside the
checkout as `abspath` saw it, so the gate dropped them all and `check.sh`
passed what CI failed (PR #300). Paths now go through `realpath`, the `-i`
excludes also name the linked source, and a build directory that compiles
nothing in the checkout stops the gate with exit 2 instead of passing. PR #304.
