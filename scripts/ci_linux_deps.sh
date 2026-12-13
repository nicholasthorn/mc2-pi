#!/usr/bin/env bash
# The packages every Linux CI job needs to build the game, plus the job's own
# extras on the command line (scripts/ci_linux_deps.sh clang xvfb ...):
# the toolchain, zlib, both GL stacks (GLEW and desktop GL, GLES and EGL) and
# what SDL3 needs to build from source (scripts/sdl3-apt-packages.txt).
# Called by .github/actions/mc2-downloads with its "apt" input.
#
# On a hosted runner it installs through sudo. In a container job (the Pi
# release build) it runs as root with no sudo, and installs only what it is
# asked for, as that job always did.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
packages=(cmake ninja-build pkg-config zlib1g-dev libglew-dev libgl-dev)
while read -r p; do
    packages+=("$p")
done < <(grep -v '^#' "$here/sdl3-apt-packages.txt" | grep -v '^[[:space:]]*$')
packages+=("$@")

# DEBIAN_FRONTEND on the command line: sudo would drop it from the environment
if [ "$(id -u)" = 0 ] && ! command -v sudo >/dev/null; then
    run=(env DEBIAN_FRONTEND=noninteractive)
    opts=(--no-install-recommends)
else
    run=(sudo DEBIAN_FRONTEND=noninteractive)
    opts=()
fi
"${run[@]}" apt-get update -qq
"${run[@]}" apt-get install -y -qq "${opts[@]}" "${packages[@]}"
