#!/bin/bash
# Builds a Linux / WSL build directory made by scripts/configure_build.sh.
#
# usage: scripts/build.sh --build-dir DIR [cmake --build arguments...]
#        scripts/build.sh --build-dir ~/mc2-build/wt3a/gl --target mc2_tests
#
# Use this, not "cmake --build": for a checkout on a Windows disk the build reads
# a copy on Linux's disk (scripts/native_source.sh), and this brings the copy up
# to date first. "cmake --build" alone would build the source of the last time,
# so for a copy it fails (mc2_source_is_current in CMakeLists.txt).
#
# It is also polite. A session is one of several on the machine, and with no
# limit ninja runs as many jobs as there are processors plus two, and so does
# each of the network libraries' own builds (ExternalProject) during a first
# build: one check held 76 compilers and 5 GB of WSL's 8 that way. So:
#   - CMAKE_BUILD_PARALLEL_LEVEL, half the processors unless the caller set it:
#     "cmake --build" reads it, the nested builds included.
#   - -l, ninja's and make's load limit: no new job starts while the machine's
#     load is above one and a half times its processor count, whoever is
#     causing it. Not lower: at the processor count itself, three sessions
#     building four jobs each left a fourth with one job at a time.
#
# MC2_SOURCE_READY=1 skips the copy (check.sh has just made it).
#
# Exit status: the build's, or 2 for bad arguments.

set -u

SRC_DIR="$(cd "$(dirname "$0")/.." && pwd -P)"
case "${1:-}" in
    --build-dir) DIR="$(cd "${2:-}" 2>/dev/null && pwd -P)" || { echo "build: no such directory: ${2:-}" >&2; exit 2; }
                 shift 2 ;;
    -h|--help)   sed -n '2,26p' "$0"; exit 0 ;;
    *)           echo "build: the first argument is --build-dir DIR" >&2; exit 2 ;;
esac
if [ -z "${MC2_SOURCE_READY:-}" ]; then
    bash "$SRC_DIR/scripts/native_source.sh" "$SRC_DIR" --build-dir "$DIR" >/dev/null || exit 2
fi
export MC2_SOURCE_READY=1    # the build looks for it

NPROC=$(nproc 2>/dev/null || echo 4)
if [ -z "${CMAKE_BUILD_PARALLEL_LEVEL:-}" ]; then
    export CMAKE_BUILD_PARALLEL_LEVEL=$(( NPROC > 3 ? NPROC / 2 : 1 ))
fi
exec cmake --build "$DIR" "$@" -- -l "$(( NPROC * 3 / 2 ))"
