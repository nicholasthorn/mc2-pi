#!/bin/bash
# Configures a Linux / WSL build directory for this checkout so that it shares
# what it can with every other checkout and worktree on the machine:
#
#   - compiled objects, through ccache. A build in a new worktree then takes
#     its objects from the last build of the same sources anywhere, the network
#     libraries (about half of a first build) included.
#   - SDL3 as cmake/mc2_sdl3.cmake builds it from source: built once per
#     version of that file and compiler, not once per build directory.
#   - the third-party source archives (MC2_DOWNLOAD_DIR).
#
# usage: scripts/configure_build.sh --name NAME [--gles] [--dir SUBDIR]
#                                   [--root DIR] [-- CMAKE ARGS...]
#
#   --name NAME   the worktree's name for its builds, e.g. wt3a
#   --gles        the GLES renderer (-DMC2_GLES=ON); default desktop GL
#   --dir SUBDIR  the build directory's name under NAME; default gl, or gles
#                 with --gles. For another kind of build give both, e.g.
#                 --dir san -- -DMC2_SANITIZE=address,undefined
#   --root DIR    where builds live; default $MC2_BUILD_ROOT, else ~/mc2-build
#
# The layout is ROOT/NAME/src (a link to this checkout) and ROOT/NAME/SUBDIR
# (the build directory, printed at the end; pass it to check.sh --build-dir).
# It is what makes the sharing work: ccache finds an object by the compiler's
# command line and the files it read, so two checkouts share only if neither
# shows its own path. Both are built as "../src" from a directory beside it,
# ccache turns every path under ROOT/NAME into a relative one (base_dir), and
# the debug information is written relative to ROOT/NAME as well
# (-fdebug-prefix-map), so an object from the cache never names another
# checkout's files. To debug, start gdb in ROOT/NAME. Sources are found
# through src, so NAME can be pointed at another checkout only by removing
# ROOT/NAME first.
#
# Without ccache installed the build is configured the same way, uncached.
# MC2_DOWNLOAD_DIR and MC2_SDL3_DIR are respected when already set.
#
# Exit status: cmake's, or 2 for bad arguments.

set -u

NAME=""
GLES=OFF
SUBDIR=""
ROOT="${MC2_BUILD_ROOT:-$HOME/mc2-build}"
SRC_DIR="$(cd "$(dirname "$0")/.." && pwd -P)"

while [ $# -gt 0 ]; do
    case "$1" in
        --name)    NAME="$2"; shift 2 ;;
        --gles)    GLES=ON; shift ;;
        --dir)     SUBDIR="$2"; shift 2 ;;
        --root)    ROOT="$2"; shift 2 ;;
        -h|--help) sed -n '2,37p' "$0"; exit 0 ;;
        --)        shift; break ;;
        *) echo "configure_build: unknown option $1" >&2; exit 2 ;;
    esac
done

case "$NAME" in
    ""|_*|*/*|*" "*) echo "configure_build: --name is required (no slash or space, not starting with _)" >&2; exit 2 ;;
esac
if [ -z "$SUBDIR" ]; then
    [ "$GLES" = ON ] && SUBDIR=gles || SUBDIR=gl
fi
case "$SUBDIR" in
    src|*/*|*" "*) echo "configure_build: --dir cannot be 'src' or contain a slash or space" >&2; exit 2 ;;
esac

mkdir -p "$ROOT" || exit 2
ROOT="$(cd "$ROOT" && pwd -P)"
TREE="$ROOT/$NAME"
mkdir -p "$TREE" || exit 2

# One checkout per NAME: objects in TREE's build directories came from it.
if [ -L "$TREE/src" ]; then
    have="$(cd "$TREE/src" 2>/dev/null && pwd -P)"
    if [ "$have" != "$SRC_DIR" ]; then
        echo "configure_build: $TREE is for ${have:-a checkout that is gone}, not $SRC_DIR:" >&2
        echo "                 pick another --name, or remove $TREE" >&2
        exit 2
    fi
elif [ -e "$TREE/src" ]; then
    echo "configure_build: $TREE/src exists and is not a link" >&2; exit 2
else
    ln -s "$SRC_DIR" "$TREE/src" || exit 2
fi

# Shared by every tree under ROOT. Names start with _ so no tree can take them.
export MC2_DOWNLOAD_DIR="${MC2_DOWNLOAD_DIR:-$ROOT/_downloads}"
if [ -z "${MC2_SDL3_DIR:-}" ]; then
    # A build of SDL3 belongs to the file that pins and configures it and to
    # the compiler (as CI's cache key has it, .github/actions/mc2-downloads).
    key=$( { cat "$SRC_DIR/cmake/mc2_sdl3.cmake"; "${CC:-cc}" --version 2>/dev/null | head -1; } | sha256sum | cut -c1-12)
    export MC2_SDL3_DIR="$ROOT/_sdl3/$key"
fi
mkdir -p "$MC2_DOWNLOAD_DIR" "$MC2_SDL3_DIR" || exit 2

ARGS=(-S "$TREE/src" -B "$TREE/$SUBDIR" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DMC2_GLES=$GLES"
      "-DCMAKE_C_FLAGS=-fdebug-prefix-map=$TREE=." "-DCMAKE_CXX_FLAGS=-fdebug-prefix-map=$TREE=.")

if command -v ccache >/dev/null; then
    # A script, not "ccache;base_dir=...": the launcher is handed on to the
    # SDL3 and network library builds inside CMake lists, which would split
    # it at the semicolons.
    #   base_dir: paths under TREE become relative, the same in every tree.
    #   hash_dir=false: the build directory's own path stays out of the hash;
    #     safe because the prefix map keeps it out of the object too.
    LAUNCHER="$TREE/ccache-launch"
    printf '#!/bin/sh\nexec ccache base_dir=%s hash_dir=false "$@"\n' "$TREE" > "$LAUNCHER" || exit 2
    chmod +x "$LAUNCHER"
    ARGS+=("-DCMAKE_C_COMPILER_LAUNCHER=$LAUNCHER" "-DCMAKE_CXX_COMPILER_LAUNCHER=$LAUNCHER")
else
    echo "configure_build: ccache is not installed: builds in $TREE/$SUBDIR will not be cached" >&2
fi

# The first configure for a key builds SDL3 into the shared folder: one at a
# time, so a second tree waits and then finds it built. Once its three
# libraries are there, configures only read the folder and run side by side
# (a shared lock, which still waits for a build in progress). A configure that
# names its own compiler, generator or toolchain may build SDL3 again there,
# so it keeps the folder to itself.
LOCK_MODE=-x
if [ -f "$MC2_SDL3_DIR/sdl3.stamp" ] && [ -f "$MC2_SDL3_DIR/sdl3_mixer.stamp" ] \
        && [ -f "$MC2_SDL3_DIR/sdl3_ttf.stamp" ] && [ -z "${CC:-}${CXX:-}" ]; then
    LOCK_MODE=-s
    for a in "$@"; do
        case "$a" in
            -G*|-T*|-A*|*COMPILER*|*TOOLCHAIN*|*MC2_SDL3*) LOCK_MODE=-x ;;
        esac
    done
fi
if command -v flock >/dev/null; then
    flock "$LOCK_MODE" "$MC2_SDL3_DIR.lock" cmake "${ARGS[@]}" "$@"
else
    cmake "${ARGS[@]}" "$@"
fi
rv=$?
[ $rv -eq 0 ] && echo "configure_build: $TREE/$SUBDIR"
exit $rv
