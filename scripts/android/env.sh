# Shared settings for scripts/android/*.sh (sourced, not run).
# Paths come out in the native form (C:/... in Git Bash on Windows), which
# both Git Bash's tools and the Windows SDK executables accept.

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) WIN=1 ;;
    *) WIN=0 ;;
esac
native() { if [ $WIN = 1 ]; then cygpath -m "$1"; else echo "$1"; fi; }

ROOT="$(native "$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)")"
if [ -z "$ANDROID_HOME" ]; then
    if [ $WIN = 1 ]; then ANDROID_HOME="$LOCALAPPDATA/Android/Sdk"; else ANDROID_HOME="$HOME/Android/Sdk"; fi
fi
ANDROID_HOME="$(native "$ANDROID_HOME")"
BAT=""; [ $WIN = 1 ] && BAT=".bat"   # d8 and apksigner are .bat scripts on Windows

# SDL3 and SDL3_mixer: the versions, hashes and mixer options every other
# build uses, read from cmake/mc2_sdl3.cmake so they are pinned in one place
sdl3_pin() {   # the value of a one-line set(<name> <value>) there
    local v
    v=$(sed -n "s/^set($1 *\([^ )]*\))\r\{0,1\}$/\1/p" "$ROOT/cmake/mc2_sdl3.cmake")
    [ -n "$v" ] || { echo "env.sh: no $1 in cmake/mc2_sdl3.cmake" >&2; return 1; }
    echo "$v"
}
SDL3_VERSION=$(sdl3_pin MC2_SDL3_VERSION)
SDL3_MIXER_VERSION=$(sdl3_pin MC2_SDL3_MIXER_VERSION)
SDL3_SHA256=$(sdl3_pin _sdl3_src_sha)
SDL3_MIXER_SHA256=$(sdl3_pin _sdl3_mixer_sha)
mapfile -t SDL3_MIXER_OPTS < <(sed -n '/^set(_sdl3_mixer_opts/,/^)/p' "$ROOT/cmake/mc2_sdl3.cmake" |
    grep -o -- '-DSDLMIXER_[A-Z0-9_]*=[A-Z]*')
[ ${#SDL3_MIXER_OPTS[@]} -gt 0 ] || { echo "env.sh: no _sdl3_mixer_opts block in cmake/mc2_sdl3.cmake" >&2; return 1; }
SDL3_DIR=SDL3-$SDL3_VERSION
SDL3_MIXER_DIR=SDL3_mixer-$SDL3_MIXER_VERSION
OPENXR_DIR=openxr_loader-1.1.65   # the Khronos loader AAR, unpacked
ARCORE_DIR=arcore-1.57.0          # ARCore: the AAR unpacked, plus its C header

# MC2_ANDROID_FLAVOUR picks the app:
#   quest  Meta Quest, in VR through OpenXR (the default)
#   phone  phones and tablets: flat, no OpenXR, its own package name, so both
#          can be installed on one device (planning/future-features/MOBILE.md)
# Per flavour: the package, its manifest, the game's build folder (one each,
# as MC2_OPENXR differs), the game's OpenXR or ARCore options, and the
# libraries, Java classes and resources of those that go in the APK.
FLAVOUR=${MC2_ANDROID_FLAVOUR:-quest}
OPENXR_DEPS="$ROOT/android/deps/$OPENXR_DIR"
case "$FLAVOUR" in
    quest) PKG=com.nicholasthorn.mc2
           MANIFEST="$ROOT/android/AndroidManifest.xml"
           GAME_BUILD="$ROOT/android/build/game"
           XR_CMAKE=(-DMC2_OPENXR=ON "-DOPENXR_PREFAB=$OPENXR_DEPS/prefab/modules")
           XR_LIBS=("$OPENXR_DEPS/jni/arm64-v8a/libopenxr_loader.so")
           JAVA_JARS=()
           JAVA_RES=() ;;
    phone) PKG=com.nicholasthorn.mc2.phone
           MANIFEST="$ROOT/android/phone/AndroidManifest.xml"
           GAME_BUILD="$ROOT/android/build/game-phone"
           # the tabletop through ARCore (MC2_AR_TABLE=1): its C library, the
           # Java classes and resources it calls on
           AR_DEPS="$ROOT/android/deps/$ARCORE_DIR"
           XR_CMAKE=(-DMC2_OPENXR=OFF -DMC2_ARCORE=ON "-DARCORE_DIR=$AR_DEPS")
           XR_LIBS=("$AR_DEPS/jni/arm64-v8a/libarcore_sdk_c.so" "$AR_DEPS/jni/arm64-v8a/libarcore_sdk_jni.so")
           JAVA_JARS=("$AR_DEPS/classes.jar")
           JAVA_RES=("$AR_DEPS/res") ;;
    *) echo "android: MC2_ANDROID_FLAVOUR is quest or phone, not '$FLAVOUR'" >&2; exit 2 ;;
esac
APK="$ROOT/android/mc2-$FLAVOUR-test.apk"
# the activity's class keeps the Quest package's name in both apps
ACTIVITY="$PKG/com.nicholasthorn.mc2.MC2Activity"
