#!/usr/bin/env bash
# Which differences between two players' files a network game refuses, headless:
# a host and a client on this machine, one of them with a mod that changes one
# file. Fails when a player who must be refused gets into the game, when one who
# may differ is kept out, or when the refusal does not say why.
#
#   scripts/net_content_smoke.sh --game-dir ../mc2game --build-dir build
#
# What must match, and why: planning/future-features/NETWORKING.md. It adds mods
# named netcheck-* to the game directory's mods folder, and takes them out again.
# Logs: <log-dir>/<case>-host.log and <case>-client.log.

set -u

SRC_DIR="$(cd "$(dirname "$0")/.." && pwd)"
GAME_DIR=""
BUILD_DIR=""
LOG_DIR="net-content-logs"
MISSION="mc2_m08"
TIMEOUT=240	# a backstop for one case
JOBS=2		# cases side by side
SCREENS=yes	# also by way of the lobby's screens, which needs the discovery port free
PORT=$((29000 + $$ % 900))

while [ $# -gt 0 ]; do
    case "$1" in
        --game-dir) GAME_DIR="$2"; shift 2 ;;
        --build-dir) BUILD_DIR="$2"; shift 2 ;;
        --log-dir) LOG_DIR="$2"; shift 2 ;;
        --timeout) TIMEOUT="$2"; shift 2 ;;
        --jobs) JOBS="$2"; shift 2 ;;
        --screens) SCREENS="$2"; shift 2 ;;
        *) echo "net_content_smoke: unknown option $1" >&2; exit 2 ;;
    esac
done
if [ -z "$GAME_DIR" ] || [ ! -d "$GAME_DIR" ]; then
    echo "net_content_smoke: --game-dir <built game data> is needed" >&2
    exit 2
fi
command -v xvfb-run >/dev/null || { echo "net_content_smoke: xvfb-run not installed" >&2; exit 2; }
GAME_DIR="$(cd "$GAME_DIR" && pwd)"
if [ -n "$BUILD_DIR" ]; then
    "$SRC_DIR/scripts/install_build.sh" "$BUILD_DIR" "$GAME_DIR" || exit 2    # by rename: a running game keeps its files
    rm -rf "$GAME_DIR/shaders" && cp -r "$SRC_DIR/shaders" "$GAME_DIR/" || exit 2
fi
if [ ! -f "$GAME_DIR/options.cfg" ]; then
    cp "$GAME_DIR/minprefs.cfg" "$GAME_DIR/options.cfg" || exit 2
    [ -f "$GAME_DIR/orgprefs.cfg" ] || cp "$GAME_DIR/minprefs.cfg" "$GAME_DIR/orgprefs.cfg"
fi
mkdir -p "$LOG_DIR" "$GAME_DIR/mods"
LOG_DIR="$(cd "$LOG_DIR" && pwd)"

MODS="netcheck-script netcheck-include netcheck-brain netcheck-art"
for mod in $MODS; do
    [ ! -e "$GAME_DIR/mods/$mod" ] || { echo "net_content_smoke: $GAME_DIR/mods/$mod is there already" >&2; exit 2; }
done
CONFIG="$(mktemp -d)" || exit 2
trap 'for mod in $MODS; do rm -rf "${GAME_DIR:?}/mods/$mod"; done; rm -rf "${CONFIG:?}"' EXIT

python3 - "$SRC_DIR/scripts" "$GAME_DIR" <<'P' || { echo "net_content_smoke: could not make the mods" >&2; exit 2; }
import json, os, sys

sys.path.insert(0, sys.argv[1])
from mc2x_import import fst_data, fst_files

game = sys.argv[2]


def stock(archive, wanted):
    """The first file of the archive whose lower-case path passes, with that path."""
    path = os.path.join(game, archive)
    with open(path, "rb") as f:
        for name, offset, size, packed in fst_files(path):
            if wanted(name):
                return name, fst_data(f, offset, size, packed)
    raise SystemExit(f"nothing suitable in {archive}")


def mod(mod_id, name, data):
    path = os.path.join(game, "mods", mod_id, name)
    os.makedirs(os.path.dirname(path))
    with open(path, "wb") as out:
        out.write(data)
    with open(os.path.join(game, "mods", mod_id, "mod.json"), "w") as out:
        json.dump({"id": mod_id}, out)


def replace_last(data, old, new):
    at = data.rindex(old)
    return data[:at] + new + data[at + len(old):]


missions = "data/missions/"
# ends the mission on the machine that runs it
name, script = stock("mission.fst", lambda n: n == missions + "multiplayer.abl")
mod("netcheck-script", name, replace_last(script, b"return (ScenarioResult);", b"return (9999);"))
name, text = stock("mission.fst", lambda n: n == missions + "misconst.abi")
mod("netcheck-include", name, b"// another copy\r\n" + text)
# ends the game on the machine that runs it
name, brain = stock("mission.fst", lambda n: n == missions + "warriors/pbrain.abl")
mod("netcheck-brain", name, replace_last(brain, b"return(1);", b'fatal(1, "netcheck");\r\n\treturn(1);'))
name, picture = stock("art.fst", lambda n: n.startswith("data/art/") and n.endswith(".tga"))
mod("netcheck-art", name, picture[:-64] + bytes(b ^ 0xFF for b in picture[-64:]))
P

export LIBGL_ALWAYS_SOFTWARE=1 SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=x11 MC2_STOP_EXITS=1
unset MC2_LOG WAYLAND_DISPLAY MC2_ACTIVE_MOD MC2_MOD_DEPS

WHY_LOBBY="has no copy of $MISSION, or another version of it or its script"
WHY_DIRECT="another mission, or other game data"
BAD='OpenGL Error|: ERROR: |STOP: |FATAL|runtime error: |ERROR: AddressSanitizer|ERROR: LeakSanitizer'

# side <log name> <mod, or -> <mc2 arguments...>: one player, in a process group of its own
side() {
    local name="$1" mod="$2"
    shift 2
    mkdir -p "$CONFIG/$name"
    export XDG_CONFIG_HOME="$CONFIG/$name"
    if [ "$mod" != - ]; then export MC2_ACTIVE_MOD="$mod"; fi
    cd "$GAME_DIR" || exit 2
    exec setsid -w xvfb-run -a -s "-screen 0 800x600x24" timeout -k 5 "$TIMEOUT" ./mc2 "$@" -autoexit 200 > "$LOG_DIR/$name.log" 2>&1
}

# the processes a side started, by the process group setsid gave it
stop_side() {
    local child
    for child in $(pgrep -P "$1"); do kill -TERM -- "-$child" 2>/dev/null; done
}

# play <case> <client's mod, or -> <in|out> <direct|lobby|screens> <port>
play() {
    local name="$1" mod="$2" expect="$3" way="$4" port="$5" why="$WHY_LOBBY" host client host_rc=0 client_rc=0 start reasons=()
    local host_args=(-mission "$MISSION" -nethost 2 -netlisten "$port") client_args=(-netjoin "127.0.0.1:$port")
    case "$way" in
        direct) client_args+=(-mission "$MISSION"); why="$WHY_DIRECT" ;;
        lobby) host_args+=(-netlobby); client_args+=(-netlobby) ;;
        screens)	# the host picks the map with the client already in the lobby
            export MC2_UISMOKE_MAP="$MISSION" MC2_UISMOKE_TIMEOUT="$TIMEOUT"
            host_args=(-uismoke "mainmenu,mp-connection,mp-params,mp-params+others,mp-params+map,mission")
            client_args=(-uismoke "mainmenu,mp-connection,mp-browser,mp-params,mission") ;;
    esac
    local hostlog="$LOG_DIR/$name-host.log" clientlog="$LOG_DIR/$name-client.log"
    : > "$clientlog"
    start=$(date +%s)
    side "$name-host" - "${host_args[@]}" & host=$!
    side "$name-client" "$mod" "${client_args[@]}" & client=$!
    if [ "$expect" = out ]; then
        # the refusal is the result: the host would wait on for a player it can take
        while kill -0 "$client" 2>/dev/null && ! grep -q "$why" "$clientlog"; do sleep 1; done
        sleep 3
        stop_side "$client"; stop_side "$host"
        wait "$client" "$host" 2>/dev/null
        grep -q "$why" "$clientlog" || reasons+=("the client was not told why")
        grep -q '^\[NET\] mission start' "$hostlog" "$clientlog" && reasons+=("the game started")
        # the logs name the file: the only one that both looked at and that is not the same
        local file differ
        file=$(cd "$GAME_DIR/mods/$mod" && find data -type f)
        differ=$(awk -F': ' '!/^\[NETFILE\]/ { next } FILENAME == ARGV[1] { host[$1] = $0; next } ($1 in host) && host[$1] != $0 { sub(/^\[NETFILE\] /, "", $1); print $1 }' "$hostlog" "$clientlog" | sort -u)
        [ "$differ" = "$file" ] || reasons+=("the logs show other files than $file to differ: ${differ:-none}")
    else
        wait "$client"; client_rc=$?
        wait "$host"; host_rc=$?
        [ "$host_rc" -eq 0 ] || reasons+=("host exit status $host_rc")
        [ "$client_rc" -eq 0 ] || reasons+=("client exit status $client_rc")
        local log
        for log in "$hostlog" "$clientlog"; do
            grep -q '^\[NET\] mission start' "$log" || reasons+=("no mission start in $(basename "$log")")
            grep -q '^\[AUTOEXIT\]' "$log" || reasons+=("no 200 frames played in $(basename "$log")")
            grep -qE "$BAD" "$log" && reasons+=("an error line in $(basename "$log")")
        done
    fi
    if [ ${#reasons[@]} -eq 0 ]; then
        echo "PASS $name ($(( $(date +%s) - start ))s): $([ "$expect" = out ] && echo "kept out, and told why" || echo "plays")"
        return 0
    fi
    echo "FAIL $name ($(( $(date +%s) - start ))s): $(printf '%s; ' "${reasons[@]}")logs: $hostlog $clientlog"
    return 1
}

# case, client's mod (-: none), outcome, way in. The long ones, which play on, are side by side.
CASES=(
    "same - in lobby"
    "brain netcheck-brain in lobby"
    "art netcheck-art in lobby"
    "direct-same - in direct"
    "script netcheck-script out lobby"
    "include netcheck-include out lobby"
    "direct-script netcheck-script out direct"
)
failed=0
pids=()
wait_all() {
    local pid
    for pid in "${pids[@]}"; do wait "$pid" || failed=$((failed + 1)); done
    pids=()
}
for i in "${!CASES[@]}"; do
    read -r -a words <<<"${CASES[$i]}"
    play "${words[@]}" $((PORT + i)) &
    pids+=($!)
    [ ${#pids[@]} -lt "$JOBS" ] || wait_all
done
wait_all
if [ "$SCREENS" = yes ]; then
    play map-change netcheck-script out screens 0 || failed=$((failed + 1))
fi
echo "net_content_smoke: $failed failed"
[ "$failed" -eq 0 ]
