#!/bin/bash
# Release package for the Meta Quest build, after scripts/android/build.sh:
# the APK as it is (so it can be downloaded and sideloaded on its own), the
# files that go beside it on the headset, and the unstripped libraries.
#
# usage: scripts/android/package.sh --version VER [--out DIR]
#
# Writes to <out> (default: dist):
#   mc2-<ver>-quest-arm64.apk
#   mc2-<ver>-quest-arm64-files.tar.gz    shaders/, data/defs/, INSTALL.md, licences, VERSION
#   mc2-<ver>-quest-arm64-symbols.tar.gz  for reading crash stacks
set -e
. "$(dirname "$0")/env.sh"

VERSION=""; OUT="dist"
while [ $# -gt 0 ]; do
    case "$1" in
        --version) VERSION="$2"; shift 2 ;;
        --out)     OUT="$2"; shift 2 ;;
        -h|--help) sed -n '2,11p' "$0"; exit 0 ;;
        *) echo "package: unknown option $1" >&2; exit 2 ;;
    esac
done
[ -n "$VERSION" ] || { echo "package: --version is required" >&2; exit 2; }
[ -f "$APK" ] || { echo "package: no $APK; run scripts/android/build.sh first" >&2; exit 2; }

# the files beside it and INSTALL.md are the Quest's; a phone package comes
# with the data inside the APK (planning/future-features/MOBILE.md, phase 3)
[ "$FLAVOUR" = quest ] || { echo "package: only the quest flavour is packaged so far" >&2; exit 2; }

BUILD="$ROOT/android/build"
DEPS="$ROOT/android/deps"
NAME="mc2-$VERSION-quest-arm64"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
STAGE="$OUT/$NAME-files"
SYMS="$OUT/$NAME-symbols"
rm -rf "$STAGE" "$SYMS"
mkdir -p "$STAGE/licenses" "$SYMS"

cp "$APK" "$OUT/$NAME.apk"

cp -r "$ROOT/shaders" "$STAGE/"
mkdir -p "$STAGE/data" && cp -r "$ROOT/data/defs" "$STAGE/data/"
cp "$ROOT/license.txt" "$ROOT/dist/INSTALL.md" "$STAGE/"
cp "$ROOT/dist/licenses/README.md" "$ROOT/dist/licenses/pl_mpeg.txt" "$ROOT/dist/licenses/stb.txt" "$STAGE/licenses/"
# what the APK bundles: SDL3 and SDL3_mixer (build.sh turns off every decoder
# but the built-in dr_libs and stb_vorbis, whose licence is stb.txt), and the
# OpenXR loader, whose AAR holds its licence
cp "$ROOT/dist/licenses/SDL3.txt" "$ROOT/dist/licenses/SDL3_mixer.txt" \
   "$ROOT/dist/licenses/SDL3_mixer-dr_libs.txt" "$STAGE/licenses/"
cp "$DEPS/$OPENXR_DIR/META-INF/LICENSE" "$STAGE/licenses/OpenXR-loader.txt"
echo "$VERSION" > "$STAGE/VERSION"

cp "$GAME_BUILD/libmain.so" "$GAME_BUILD/out/res/libmc2res_64.so" \
   "$BUILD/prefix/lib/libSDL3.so" "$BUILD/prefix/lib/libSDL3_mixer.so" "$SYMS/"

tar -C "$OUT" -czf "$STAGE.tar.gz" "$NAME-files"
tar -C "$OUT" -czf "$SYMS.tar.gz" "$NAME-symbols"
rm -rf "$SYMS"
echo "package: $(ls "$OUT/$NAME".apk "$STAGE.tar.gz" "$SYMS.tar.gz" | tr '\n' ' ')"
