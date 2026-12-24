#!/bin/bash
# Trains (planning/future-features/TRAINS.md): build the testbed mission that
# has one (campaigns/testbed/tb_train.toml) and run it headless three ways
# with scripts/smoke.sh: plain, twice with a fixed step and seed (the end
# states must match), and saved and loaded mid-run. Then check the [TRAIN]
# lines: the train loaded and the mission script started it (plain run), it
# ran to the end of its line and stopped there (fixed step), and the loaded
# save brought it back.
#
# usage: scripts/train_smoke.sh --game-dir DIR --src-data DIR --catalogue FILE [options]
#   --game-dir DIR    built stock game data; not written to
#   --src-data DIR    an alariq/mc2srcdata checkout (scripts/build_mission.py)
#   --catalogue FILE  maps.json from scripts/map_catalogue.py
#   --build-dir DIR   the build whose mc2 to run (default: what the game dir has)
#   --work-dir DIR    scratch: a linked copy of the game dir, and the logs
#                     (default: a new temporary directory, removed on success)
#
# Exit status: 0 when every run passed and every line was found.
set -u

here="$(cd "$(dirname "$0")" && pwd)"
game="" src="" catalogue="" build="" work=""
while [ $# -gt 0 ]; do
    case "$1" in
        --game-dir) game="$2"; shift 2 ;;
        --src-data) src="$2"; shift 2 ;;
        --catalogue) catalogue="$2"; shift 2 ;;
        --build-dir) build="$2"; shift 2 ;;
        --work-dir) work="$2"; shift 2 ;;
        *) echo "train_smoke: unknown option $1" >&2; exit 2 ;;
    esac
done
if [ -z "$game" ] || [ -z "$src" ] || [ -z "$catalogue" ]; then
    sed -n '2,17p' "$0" >&2
    exit 2
fi

made=""
if [ -z "$work" ]; then
    work="$(mktemp -d)" || exit 1
    made="$work"
fi
mkdir -p "$work" || exit 1
game="$(cd "$game" && pwd -P)" || exit 2
work="$(cd "$work" && pwd -P)" || exit 1
# the copy is removed and made again each run: only one this script made,
# and never with the stock game dir inside or above it
play="$work/train-smoke-game"
case "$game/" in "$play"/*) echo "train_smoke: --game-dir is inside the work dir's copy" >&2; exit 2 ;; esac
case "$play/" in "$game"/*) echo "train_smoke: --work-dir is inside the game dir" >&2; exit 2 ;; esac
if [ -e "$play" ] && [ ! -e "$play/.train-smoke" ]; then
    echo "train_smoke: $play exists and is not this script's: remove it or pick another --work-dir" >&2
    exit 2
fi
rm -rf "${play:?}"
# files as links, so the stock game dir is neither copied nor changed; -L
# because a game dir may itself link its directories, and a linked directory
# kept as a link would put the mission into the stock data
cp -rsL "$game" "$play" || exit 1
touch "$play/.train-smoke"
# a stock dir that already has this mission would be written through its links
rm -f "$play"/data/missions/tb_train.* "$play"/data/missions/purchase_tb_train.fit \
    "$play"/data/missions/warriors/tb_train_*.abl
# smoke.sh writes these: they must be the copy's own
for f in options.cfg mc2 libmc2res_64.so; do
    if [ -L "$play/$f" ]; then cp --remove-destination "$(readlink -f "$play/$f")" "$play/$f"; fi
done
if [ -L "$play/shaders" ] || [ -d "$play/shaders" ]; then
    rm -rf "${play:?}/shaders" && cp -rL "$game/shaders" "$play/shaders"
fi

python3 "$here/build_mission.py" --spec "$here/../campaigns/testbed/tb_train.toml" \
    --src-data "$src" --catalogue "$catalogue" --out "$play" || { echo "train_smoke: FAIL (build)"; exit 1; }

failed=0
run() {     # run <name> <smoke.sh options...>
    local name="$1"; shift
    "$here/smoke.sh" --game-dir "$play" ${build:+--build-dir "$build"} --missions tb_train --ui "" \
        --frames 1200 --log-dir "$work/logs-$name" "$@" || { echo "train_smoke: FAIL ($name run)"; failed=1; }
}
want() {    # want <log dir> <text>
    if ! grep -rqF -- "$2" "$work/logs-$1"; then
        echo "train_smoke: FAIL ($1 run): no line \"$2\""
        failed=1
    fi
}

run plain
want plain "[TRAIN] 0 loaded: 3 cars"
want plain "[TRAIN] 0 speed set to 10.0"

# only here: a plain run's 1200 frames are as much game time as the machine
# is slow, a fixed step's are always 40 seconds, and the run takes 25
run deterministic --deterministic
want deterministic "[TRAIN] 1 car 0 rammed a unit"
want deterministic "[TRAIN] 0 stopped at the end of the line"

run restore --restore
want restore "[TRAIN] 0 restored: 3 cars"

if [ "$failed" -ne 0 ]; then
    echo "train_smoke: FAILED, logs in $work"
    exit 1
fi
echo "train_smoke: passed"
[ -n "$made" ] && rm -rf "${made:?}"
exit 0
