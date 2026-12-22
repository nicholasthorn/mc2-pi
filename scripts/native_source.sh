#!/bin/bash
# Gives a Linux / WSL build a source folder on Linux's own disk.
#
# usage: scripts/native_source.sh CHECKOUT TREE
#        scripts/native_source.sh CHECKOUT --build-dir DIR
#
# The second form is for a build directory that may not be in such a tree: it
# does nothing for one configured by hand, and prints CHECKOUT.
#
# TREE is a build tree of scripts/configure_build.sh (ROOT/NAME). It makes
# TREE/src up to date with CHECKOUT and prints the folder that the checks should
# read. configure_build.sh, build.sh and check.sh call it; nobody else need to.
#
#   CHECKOUT on Linux's disk    TREE/src is a link to it, as it always was.
#   CHECKOUT on a Windows disk  (/mnt/c under WSL) TREE/src is a copy.
#
# Why a copy: WSL reaches a Windows disk through a file server (9p). Listing the
# source takes about 70 times as long there as on Linux's disk, and reading 600
# files took 5.8 s against 0.12 s (2026-12-22), so a build spends its time
# waiting for files while the processors are idle, and more jobs do not help.
# The copy is quick because Windows' git does the reading: it snapshots the
# checkout (tracked and untracked files, not ignored ones) and sends it as one
# stream, 1 to 3 s in all. rsync over the mount took 6 to 55 s. With 4 jobs,
# recompiling 24 files took 28 to 32 s from the copy and 109 to 133 s over the mount.
#
# The copy is remade on every call, so it cannot go stale and a stray edit in it
# is undone: never edit TREE/src. Only files whose content changed are written,
# so ninja rebuilds only those. The snapshot uses its own index: the checkout's
# staged changes are not touched. *.zip (3rdparty.zip, for Windows) is left out.
#
# MC2_NATIVE_SOURCE=1 or 0 forces the copy or the link (for the tests).
#
# Exit status: 0, or 2 with the reason on stderr.

set -u
set -o pipefail

die() { echo "native_source: $*" >&2; exit 2; }

on_windows_disk() {
    case "$(stat -f -c %T "$1" 2>/dev/null)" in
        v9fs|9p|drvfs|virtiofs) return 0 ;;
    esac
    return 1
}

CHECKOUT="$(cd "${1:-}" 2>/dev/null && pwd -P)" || die "no such checkout: ${1:-}"
if [ $# -eq 3 ] && [ "$2" = --build-dir ]; then
    dir="$(cd "$3" 2>/dev/null && pwd -P)" || die "no such build directory: $3"
    tree="$(dirname "$dir")"
    # what the build itself reads, not whether some folder called src is there
    if ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$tree/src" "$dir/CMakeCache.txt" 2>/dev/null; then
        on_windows_disk "$CHECKOUT" && ! on_windows_disk "$dir" &&
            echo "warn  $dir reads its source from a Windows disk, which is very slow: use scripts/configure_build.sh" >&2
        echo "$CHECKOUT"
        exit 0
    fi
    set -- "$1" "$tree"
fi
[ $# -eq 2 ] || die "usage: native_source.sh CHECKOUT TREE, or CHECKOUT --build-dir DIR"
TREE="$(cd "$2" 2>/dev/null && pwd -P)" || die "no such build tree: $2"
FROM="$TREE/.src-from"      # which checkout a copy is of

# One checkout per TREE: the objects in its build directories came from it.
have=""
if [ -L "$TREE/src" ]; then
    have="$(readlink -f "$TREE/src")"
elif [ -e "$TREE/src" ]; then
    [ -f "$FROM" ] || die "$TREE/src exists and is not ours"
    have="$(cat "$FROM")"
fi
if [ -n "$have" ] && [ "$have" != "$CHECKOUT" ]; then
    die "$TREE is for $have, not $CHECKOUT: pick another --name, or remove $TREE"
fi

copy="${MC2_NATIVE_SOURCE:-}"
if [ -z "$copy" ]; then
    if on_windows_disk "$CHECKOUT"; then copy=1; else copy=0; fi
fi

if [ "$copy" = 0 ]; then
    if [ ! -L "$TREE/src" ]; then
        rm -rf "$TREE/src" "$FROM"
        ln -s "$CHECKOUT" "$TREE/src" || exit 2
    fi
    echo "$CHECKOUT"
    exit 0
fi

command -v rsync >/dev/null || die "needs rsync (sudo apt install rsync)"
exec 9> "$TREE/.src-lock" && flock 9 || die "cannot lock $TREE"
cd "$CHECKOUT" || exit 2

# Windows' git reads its own disk directly, and follows the C:/ path in a
# worktree that it made. Without it (interop off), Linux's git, slowly.
GIT=git
if command -v git.exe >/dev/null && git.exe rev-parse --git-dir >/dev/null 2>&1; then
    GIT=git.exe
fi
index="$($GIT rev-parse --path-format=absolute --git-path index 2>/dev/null | tr -d '\r')" \
    || die "git cannot read $CHECKOUT"
snapshot="$index.native-source-$$"
if [ $GIT = git.exe ]; then
    here() { wslpath "$1"; }
    export WSLENV="${WSLENV:+$WSLENV:}GIT_INDEX_FILE"
else
    here() { echo "$1"; }
fi
new="$TREE/.src-new"
trap 'rm -rf "$(here "$snapshot")" "$(here "$snapshot").lock" "$new"' EXIT

# starting from the real index saves reading every unchanged file
cp "$(here "$index")" "$(here "$snapshot")" 2>/dev/null
GIT_INDEX_FILE="$snapshot" $GIT add -A . >/dev/null 2>&1 || die "git could not list $CHECKOUT"
id="$(GIT_INDEX_FILE="$snapshot" $GIT write-tree | tr -d '\r')" || die "git could not snapshot $CHECKOUT"

rm -rf "$new" && mkdir "$new" || exit 2
$GIT archive --format=tar "$id" -- . ':(exclude,glob)**/*.zip' | tar -x -C "$new" \
    || die "could not copy $CHECKOUT"
# the copy has no .git to ask: GameOS/gameos/CMakeLists.txt reads this instead,
# and it tells the top-level CMakeLists.txt that the source is a copy
$GIT describe --tags --always --dirty 2>/dev/null | tr -d '\r' > "$new/.mc2-version"

if [ -L "$TREE/src" ]; then rm "$TREE/src" || exit 2; fi
# before the files: a copy cut off half way is ours to finish next time
echo "$CHECKOUT" > "$FROM" && mkdir -p "$TREE/src" || exit 2
# by content, and without the archive's times: a file that changed gets the
# time of now, newer than its object, and the others keep theirs
rsync -rlpc --delete "$new/" "$TREE/src/" || die "could not update $TREE/src"
echo "$TREE/src"
