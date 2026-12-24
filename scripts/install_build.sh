#!/bin/bash
# Puts a build's game binary and resource library into a game directory, for
# the scripts that take --build-dir (smoke.sh, bench.sh, net_smoke.sh,
# net_content_smoke.sh).
#
# usage: scripts/install_build.sh BUILD_DIR GAME_DIR
#
# Each file is copied beside its place and renamed over it, never written in
# place. A game that is running keeps the file it loaded: a copy in place
# empties that file first, and a running game's library then loses the
# addresses the loader had filled in, so its next string lookup jumps to
# nowhere (seen as a segfault at a small address, in gos_GetResourceString,
# minutes into another session's run). Game directories on one machine share
# these files through links, so one script's copy reached every running game.
# The rename also gives the directory its own file in place of a link.
#
# Exit status: 0, or 2 when a file could not be put in place.

set -u
[ $# -eq 2 ] || { echo "usage: $0 BUILD_DIR GAME_DIR" >&2; exit 2; }
BUILD_DIR="$1"; GAME_DIR="$2"

for src in "$BUILD_DIR/mc2" "$BUILD_DIR/out/res/libmc2res_64.so"; do
    dst="$GAME_DIR/$(basename "$src")"
    [ "$src" -ef "$dst" ] && continue       # the game directory is the build's own
    tmp="$dst.new.$$"
    if ! cp "$src" "$tmp" || ! mv -f "$tmp" "$dst"; then
        rm -f "$tmp"
        echo "install_build: could not put $src in $GAME_DIR" >&2
        exit 2
    fi
done
