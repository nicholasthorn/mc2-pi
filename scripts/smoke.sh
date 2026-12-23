#!/bin/bash
# Smoke test: launch missions, let each run a fixed number of frames, and fail
# on a crash, a hang, a non-zero exit, GL errors, shader errors or STOP lines.
# Then walk the front-end screens (main menu, options, campaign logistics)
# with -uismoke, under the same failure rules.
#
# Runs headless (Xvfb) even when a display is available: WSLg sets one, and
# a run there opens a window that takes the desktop's mouse and keyboard.
# Rendering is Mesa's software rasterizer (llvmpipe), which supports desktop
# GL 4.5 and GLES 3.2, so the same script covers MC2_GLES=OFF and =ON builds.
# Frame times from llvmpipe say nothing about the Pi: this checks "does it
# run", not "how fast".
#
# usage: scripts/smoke.sh --game-dir DIR [options]
#   --game-dir DIR    built game data (data/, assets/, *.fst, *.cfg); required
#   --build-dir DIR   copy mc2, libmc2res_64.so and shaders/ from this build
#                     into the game dir first (default: use what is there)
#   --missions "..."  missions to run (default: mc2_01 mc2_03); separate
#                     them with "|" instead when a name has spaces
#   --frames N        frames per mission before -autoexit (default: 600)
#   --ui "..."        front-end walks to run, space separated; each is a
#                     comma-separated list of screens for -uismoke, each
#                     optionally "<screen>+<action>" (names in
#                     code/uismokewalk.cpp; "campaign+pick" and, in MODS,
#                     "mods+campaign" pick the campaign named in
#                     MC2_UISMOKE_CAMPAIGN, see walk_campaigns.sh).
#                     "" skips them. Default: the walks below (with
#                     MechCommander Omnitech data, its own walk 1 and no
#                     walk 4)
#   --timeout S       seconds before a run counts as hung (default: 300)
#   --screen WxH      Xvfb screen size (default: 800x600); larger for a game
#                     dir whose options.cfg asks for more (wolfman-MC2X
#                     needs 1024x768 or more)
#   --log-dir DIR     where to keep per-run logs (default: ./smoke-logs)
#   --display         run on the current display instead of Xvfb (to watch)
#   --deterministic   run each mission with -deterministic (fixed game step
#                     and seed, sound off) twice, and fail when the two end
#                     in a different game state ([STATEHASH] lines differ).
#                     Off by default: it drops sound, which the plain runs
#                     cover.
#   --restore         also save and load each mission: in a run of its own,
#                     saved at turn 50 and loaded at turn 100, as the pause
#                     menu does, then sent to the background after the last
#                     frame and closed, as Android may. The next start must
#                     resume it, and one whose save is refused must show the
#                     main menu. Damaged copies of the save are then loaded
#                     into the battle, which must go on as if they were not.
#                     The saves go in a temporary config directory.
#   --play-on TICKS   also compare each battle with itself after a load: in one
#                     run, saved at turn 100, played on for TICKS, loaded and
#                     played on again. The game state (MC2_STATE_LOG) must be
#                     the same at the load and at every tick after it, but for
#                     scripts/restore_differences.txt. The log of the states
#                     is kept, before and after the load, as is the game's.
#   --frames 0        leaves out the plain run of each mission, for --restore
#                     or --play-on alone
#   --nethost N       run each mission with -nethost N (multiplayer host code
#                     for N players, no network, no clients); for the mc2_m*
#                     multiplayer maps.
#   --scenario FILE   play this scenario (bench/README.md) in each mission: an
#                     absolute path, for runs that need a battle.
#
# Exit status: 0 if every run passed, 1 otherwise.

set -u

# 1: the four options tabs, with the windows they open, and the six
#    Mechlopedia tabs, then a new campaign (its first mission, mc2_01, skips
#    logistics and loads at once). The
#    mission's options (Ctrl+O, two tabs, Cancel), then the walk wins it
#    (the driver's win, not a fight): pilot review (mc2_01 skips salvage),
#    mission selection. The main menu from there: save the campaign (as
#    "UiSmoke 1", in the temporary config directory), back, main menu again,
#    load that save. Launch mc2_02 and win it too: salvage, a pilot
#    promotion (pick a skill), pilot review, back to mission selection. Delete
#    the save.
# 2: a single mission (mc2_02), which starts with no mechs: buy one, put it
#    in the force, open the mech lab (Cancel; then again, swap to another
#    variant and back, Accept), back to the briefing, give the mech a pilot
#    and launch.
# 3: the tutorial, from the new campaign dialog: its five missions launch
#    from mission selection (no logistics, no results); win the first four,
#    launch the fifth (winning it would end the campaign: the final video,
#    no results; the driver refuses that win).
UI_OPTIONS="mainmenu,options-graphics,moreoptions,options-graphics,options-audio,options-gameplay"
UI_OPTIONS="$UI_OPTIONS,gamerules+preset,gamerules+advanced,gamerules+ranges,options-gameplay"
UI_OPTIONS="$UI_OPTIONS,options-hotkeys,mainmenu"
UI_OPTIONS="$UI_OPTIONS,mechlopedia-mechs,mechlopedia-buildings,mechlopedia-vehicles"
UI_OPTIONS="$UI_OPTIONS,mechlopedia-weapons,mechlopedia-pilots,mechlopedia-history,mainmenu"
UI_OPTIONS_MCO="$UI_OPTIONS"
UI_SAVE_LOAD="mainmenu,save+name,missionselection,mainmenu,load+pick,missionselection"
UI_OPTIONS="$UI_OPTIONS,campaign,mission,options-graphics,moreoptions+defaults,options-graphics,options-hotkeys,mission"
UI_OPTIONS="$UI_OPTIONS,pilotreview,missionselection,$UI_SAVE_LOAD"
UI_OPTIONS="$UI_OPTIONS,briefing,mechbay,pilotready,mission"
UI_OPTIONS="$UI_OPTIONS,salvage,promotion+skill,pilotreview,missionselection,mainmenu,load+delete"
# MechCommander Omnitech's new campaign opens mission selection instead, with
# no mechs: save and load there, buy a mech, put it in the force, give it a
# pilot, launch, the mission's options, win: salvage, pilot review, mission
# selection.
UI_OPTIONS_MCO="$UI_OPTIONS_MCO,campaign,missionselection,$UI_SAVE_LOAD,briefing,mechbay"
UI_OPTIONS_MCO="$UI_OPTIONS_MCO,mechpurchase+buy,mechbay+add,pilotready+pilot,mission"
UI_OPTIONS_MCO="$UI_OPTIONS_MCO,options-graphics,options-hotkeys,mission"
UI_OPTIONS_MCO="$UI_OPTIONS_MCO,salvage,pilotreview,missionselection,mainmenu,load+delete"
UI_LOGISTICS="mainmenu,singlemission,briefing,mechbay,mechpurchase+buy,mechbay+add,mechlab"
UI_LOGISTICS="$UI_LOGISTICS,mechbay,mechlab+swap,mechlab+own,mechlab+accept,mechbay"
UI_LOGISTICS="$UI_LOGISTICS,briefing,mechbay,pilotready+mech,mechbay,pilotready+pilot,mission"
UI_TUTORIAL="mainmenu,campaign+tutorial,missionselection"
UI_TUTORIAL="$UI_TUTORIAL,mission,missionselection,mission,missionselection"
UI_TUTORIAL="$UI_TUTORIAL,mission,missionselection,mission,missionselection,mission"
# 4 (stock data): a new campaign's first mission won, and the game closed on the
#    screen after it. The win must be in the autosave already.
UI_CLOSED="mainmenu,campaign,mission,pilotreview"

GAME_DIR=""
BUILD_DIR=""
MISSIONS="mc2_01 mc2_03"
UI_WALKS=""
UI_SET=0
FRAMES=600
TIMEOUT=300
SCREEN=800x600
LOG_DIR="$PWD/smoke-logs"
USE_DISPLAY=0
DETERMINISTIC=0
RESTORE=0
PLAY_ON=0
SRC_DIR="$(cd "$(dirname "$0")/.." && pwd)"

while [ $# -gt 0 ]; do
    case "$1" in
        --game-dir)  GAME_DIR="$2"; shift 2 ;;
        --build-dir) BUILD_DIR="$2"; shift 2 ;;
        --missions)  MISSIONS="$2"; shift 2 ;;
        --frames)    FRAMES="$2"; shift 2 ;;
        --ui)        UI_WALKS="$2"; UI_SET=1; shift 2 ;;
        --timeout)   TIMEOUT="$2"; shift 2 ;;
        --screen)    SCREEN="$2"; shift 2 ;;
        --log-dir)   LOG_DIR="$2"; shift 2 ;;
        --display)   USE_DISPLAY=1; shift ;;
        --deterministic) DETERMINISTIC=1; shift ;;
        --restore) RESTORE=1; shift ;;
        --play-on) PLAY_ON="$2"; shift 2 ;;
        --nethost) NETHOST="$2"; shift 2 ;;
        --scenario) SCENARIO="$2"; shift 2 ;;
        -h|--help)   sed -n '2,/^$/p' "$0"; exit 0 ;;
        *) echo "smoke: unknown option $1" >&2; exit 2 ;;
    esac
done

if [ -z "$GAME_DIR" ] || [ ! -d "$GAME_DIR/data" ]; then
    echo "smoke: --game-dir must point at built game data (no data/ in '$GAME_DIR')" >&2
    exit 2
fi

# Omnitech ships its front-end layouts as loose files, each with a
# [HiresOffsets] block that no stock layout has: in the game folder, or in the
# active mod's folder (MC2_ACTIVE_MOD, planning/future-features/MOD-FORMAT.md)
if [ "$UI_SET" = 0 ]; then
    if grep -qs HiresOffsets "$GAME_DIR/data/art/mcl_mm.fit" \
        || { [ -n "${MC2_ACTIVE_MOD:-}" ] && grep -qs HiresOffsets "$GAME_DIR/mods/$MC2_ACTIVE_MOD/data/art/mcl_mm.fit"; }; then
        UI_WALKS="$UI_OPTIONS_MCO $UI_LOGISTICS $UI_TUTORIAL"
    else
        UI_WALKS="$UI_OPTIONS $UI_LOGISTICS $UI_TUTORIAL $UI_CLOSED"
    fi
fi

if [ -n "$BUILD_DIR" ]; then
    cp "$BUILD_DIR/mc2" "$BUILD_DIR/out/res/libmc2res_64.so" "$GAME_DIR/" || exit 2
    rm -rf "$GAME_DIR/shaders" && cp -r "$SRC_DIR/shaders" "$GAME_DIR/" || exit 2
fi

# Without options.cfg the game's first launch only runs the hardware "sniffer"
# and exits (code/mechcmd2.cpp). Do what that launch does to the config
# (minprefs.cfg -> options.cfg / orgprefs.cfg) so every smoke run plays the
# mission, with fixed minimum graphics settings.
if [ ! -f "$GAME_DIR/options.cfg" ]; then
    cp "$GAME_DIR/minprefs.cfg" "$GAME_DIR/options.cfg" || exit 2
    [ -f "$GAME_DIR/orgprefs.cfg" ] || cp "$GAME_DIR/minprefs.cfg" "$GAME_DIR/orgprefs.cfg"
fi

mkdir -p "$LOG_DIR"
LOG_DIR="$(cd "$LOG_DIR" && pwd)"

export LIBGL_ALWAYS_SOFTWARE=1
export SDL_AUDIODRIVER=dummy
# a STOP (Fatal, Assert, ABL fatal) ends the run: the default, set here so
# an MC2_STOP_EXITS=0 left in the environment cannot keep a broken run going
export MC2_STOP_EXITS=1
# and an MC2_LOG that turns categories off cannot hide the [MISSION] and [BENCH] lines
unset MC2_LOG
# every tick is replayed at once and compared (draw_replay.h): a shape a
# frame with no tick would draw wrongly fails the run; =0 in the environment
# turns it off
export MC2_REPLAY_CHECK="${MC2_REPLAY_CHECK:-1}"

RUN=()
if [ "$USE_DISPLAY" = 1 ]; then
    if [ -z "${DISPLAY:-}" ] && [ -z "${WAYLAND_DISPLAY:-}" ]; then
        echo "smoke: --display given but there is no display" >&2
        exit 2
    fi
else
    if ! command -v xvfb-run >/dev/null; then
        echo "smoke: xvfb-run not installed (or pass --display to use the current display)" >&2
        exit 2
    fi
    # xvfb-run sets DISPLAY; drop a Wayland session (WSLg) so SDL cannot
    # pick it instead of the X server
    unset WAYLAND_DISPLAY
    export SDL_VIDEODRIVER=x11
    # The game's resolution (800x600, minprefs.cfg). -autoexit runs are
    # windowed at that size anyway (FullScreen is ignored), so the screen
    # size only has to be big enough.
    RUN=(xvfb-run -a -s "-screen 0 ${SCREEN}x24")
fi

# Log lines that mean something went wrong even if the game kept running.
# STOP is not anchored: stderr is unbuffered and stdout is not, so a STOP
# can land in the middle of a line of buffered stdout output.
BAD='OpenGL Error|: ERROR: |STOP: |FATAL|runtime error: |ERROR: AddressSanitizer|ERROR: LeakSanitizer|\[REPLAYCHECK\]|\[REPLAY\] '

# bad_lines LOG: the lines matching BAD, leaving out [OBJECTIVE] lines, which
# quote mission text ("STOP: hold fire" is a briefing, not an error). The game
# flushes each of them as it prints it, so a STOP cannot land inside one.
bad_lines() {
    grep -v '^\[OBJECTIVE\]' "$1" | grep -E "$BAD"
}

failed=0

# run_game LOG ARGS...: run ./mc2 ARGS in the game dir, output to LOG. Sets
# secs, and starts reasons (why the run failed) with the exit status.
run_game() {
    local log="$1"; shift
    local start
    start=$(date +%s)
    ( cd "$GAME_DIR" && "${RUN[@]}" timeout -s KILL "$TIMEOUT" ./mc2 "$@" ) > "$log" 2>&1
    local rc=$?
    secs=$(( $(date +%s) - start ))
    reasons=()
    [ $rc -eq 137 ] && reasons+=("hung (killed after ${TIMEOUT}s)")
    [ $rc -ne 0 ] && [ $rc -ne 137 ] && reasons+=("exit status $rc")
}

# report NAME LOG SUMMARY: add error lines to reasons, print PASS or FAIL
report() {
    local name="$1" log="$2" summary="$3"
    local nbad
    nbad=$(bad_lines "$log" | wc -l)
    [ "$nbad" -gt 0 ] && reasons+=("$nbad error line(s)")

    if [ ${#reasons[@]} -eq 0 ]; then
        echo "PASS $name (${secs}s) $summary"
    else
        failed=1
        echo "FAIL $name (${secs}s): $(printf '%s; ' "${reasons[@]}")"
        bad_lines "$log" | sort | uniq -c | sort -rn | head -10 | sed 's/^/    /'
        echo "    log: $log"
    fi
}

EXTRA=()
[ "$DETERMINISTIC" = 1 ] && EXTRA=(-deterministic)
[ -n "${NETHOST:-}" ] && EXTRA+=(-nethost "$NETHOST")
[ -n "${SCENARIO:-}" ] && EXTRA+=(-bench "$LOG_DIR/frames.csv" -benchscenario "$SCENARIO")

# mission_checks LOG NAME: add to reasons when the run never reached
# [AUTOEXIT], spent its frames before the mission started, or started another
# mission. code/mission.cpp prints "[MISSION] <name> started" on the
# mission's first frame; it must come before [AUTOEXIT] or the frames were
# spent in menus / loading.
mission_checks() {
    local log="$1" name="$2" mline aline started
    # A mission won before the frames ran out (one played by a test brain,
    # campaigns/testbed --autoplay) ends the run with "[MISSION] ended: won".
    if ! grep -q '^\[AUTOEXIT\]' "$log" && ! grep -q '^\[MISSION\] ended: won' "$log"; then
        reasons+=("never reached $FRAMES frames")
    fi
    mline=$(grep -n -m1 '^\[MISSION\]' "$log" | cut -d: -f1)
    aline=$(grep -n -m1 '^\[AUTOEXIT\]' "$log" | cut -d: -f1)
    if [ -z "$mline" ] || { [ -n "$aline" ] && [ "$mline" -gt "$aline" ]; }; then
        reasons+=("mission never started")
    fi
    # a name the game cut short can load another mission ("regis city
    # battle" as "regis")
    started=$(grep -m1 '^\[MISSION\]' "$log" | sed 's/^\[MISSION\] //; s/ started$//')
    if [ -n "$started" ] && [ "${started,,}" != "${name,,}" ]; then
        reasons+=("started mission '$started'")
    fi
    # a scenario is there to stage a battle: fail if it did not
    if [ -n "${SCENARIO:-}" ]; then
        grep -q '^\[BENCH\] ERROR' "$log" && reasons+=("scenario error: $(grep -m1 '^\[BENCH\] ERROR' "$log")")
        grep -q '^\[BENCH\] gathered' "$log" || reasons+=("scenario gathered no units")
        if [ -n "${NETHOST:-}" ] && ! grep -q '^\[NETHOST\].* weapon hit [1-9]' "$log"; then
            reasons+=("no weapon hits: the battle did not happen")
        fi
    fi
}

# Mission names with spaces (some fan campaigns: "azure sea"): --missions
# separated by "|" instead of spaces. The game splits its command line at
# spaces and keeps a quoted name whole (ParseCommandLine, mechcmd2.cpp).
mission_arg() {
    case "$1" in *" "*) echo "\"$1\"" ;; *) echo "$1" ;; esac
}
if [[ "$MISSIONS" == *"|"* ]]; then
    IFS='|' read -ra MISSION_LIST <<< "$MISSIONS"
else
    read -ra MISSION_LIST <<< "$MISSIONS"
fi

for m in "${MISSION_LIST[@]}"; do
    [ "$FRAMES" -gt 0 ] || break
    log="$LOG_DIR/$m.log"
    arg="$(mission_arg "$m")"
    run_game "$log" -mission "$arg" -autoexit "$FRAMES" "${EXTRA[@]}"
    mission_checks "$log" "$m"
    summary="$(grep -m1 -e '^\[AUTOEXIT\]' -e '^\[MISSION\] ended:' "$log")"
    if [ "$DETERMINISTIC" = 1 ]; then
        # A second run must end in the same game state: [STATEHASH] is the
        # game-state checksum after the last frame (GameOS, fixed step only).
        # MC2_BENCH_DUMP=<frame> prints every unit's state from that frame
        # on, to find where two runs part (code/benchdirector.cpp).
        first=("${reasons[@]}"); first_secs=$secs
        log2="$LOG_DIR/$m.again.log"
        run_game "$log2" -mission "$arg" -autoexit "$FRAMES" "${EXTRA[@]}"
        mission_checks "$log2" "$m"
        nbad2=$(bad_lines "$log2" | wc -l)
        [ "$nbad2" -gt 0 ] && reasons+=("$nbad2 error line(s) ($log2)")
        second=("${reasons[@]}")
        reasons=("${first[@]}")
        for r in "${second[@]}"; do reasons+=("second run: $r"); done
        secs=$((first_secs + secs))
        h1=$(grep -m1 '^\[STATEHASH\]' "$log" | cut -d' ' -f2)
        h2=$(grep -m1 '^\[STATEHASH\]' "$log2" | cut -d' ' -f2)
        if [ ${#reasons[@]} -gt 0 ]; then
            :   # a run failed on its own; its reasons say why
        elif [ -z "$h1" ] || [ -z "$h2" ]; then
            reasons+=("no [STATEHASH] line")
        elif [ "$h1" != "$h2" ]; then
            reasons+=("game state differs between two runs ($h1, $h2; second log $log2)")
        fi
        summary="$summary state $h1 (twice)"
    fi
    report "$m" "$log" "$summary"
done

CFG_BASE="${TMPDIR:-/tmp}"

# new_config NAME: a fresh config directory with an empty savegame folder, for
# runs that save. Its name has capitals, as a player's home folder may. Sets
# cfg and saves; fails when it cannot be made.
new_config() {
    cfg="$CFG_BASE/MC2-UiSmoke-$$-$1"
    saves="$cfg/.mechcommander2/savegame"
    [ -n "${MC2_ACTIVE_MOD:-}" ] && saves="$cfg/.mechcommander2/mods/$MC2_ACTIVE_MOD/savegame"
    rm -rf "$cfg"
    mkdir -p "$saves"
}

# restored LOG: add to reasons unless the run loaded an in-mission save
# (Mission::load prints "[RESTORE] <mission> loaded")
restored() {
    grep -q '^\[RESTORE\] .* loaded$' "$1" || reasons+=("no in-mission save loaded")
    ! grep '^\[RESTORE\] .* but checked to ' "$1" || reasons+=("the save was not read as it was checked")
}

# walk_checks LOG: add to reasons why a -uismoke walk failed, if it did
walk_checks() {
    local why
    why=$(grep -m1 '^\[UISMOKE\] FAIL' "$1" | sed 's/^\[UISMOKE\] FAIL: //')
    [ -n "$why" ] && reasons+=("$why")
    grep -q '^\[UISMOKE\] done' "$1" || [ -n "$why" ] || reasons+=("walk never finished")
}

if [ "$RESTORE" = 1 ]; then
    n=0
    for m in "${MISSION_LIST[@]}"; do
        n=$((n + 1))
        if ! new_config "restore$n"; then
            failed=1
            echo "FAIL $m restore: cannot set up a config directory in $CFG_BASE"
            continue
        fi
        # fixed step: the turns to save and load at come after the same battle
        log="$LOG_DIR/$m.restore.log"
        XDG_CONFIG_HOME="$cfg" MC2_SAVE_AT=50 MC2_LOAD_AT=100 run_game "$log" \
            -mission "$(mission_arg "$m")" -deterministic -suspendexit "$FRAMES" -autoexit "$FRAMES"
        mission_checks "$log" "$m"
        restored "$log"
        # the ground bake goes with the mission the load replaces
        [ "$(grep -c '^\[GROUNDBAKE\]' "$log")" != 1 ] || reasons+=("the ground was not baked again after the load")
        cp "$saves/resume.ims" "$saves/resume.txt" "$cfg/" 2>/dev/null || reasons+=("no resume save written")
        report "$m restore" "$log" "$(grep -m1 '^\[AUTOEXIT\]' "$log")"

        # (a resumed mission is paused, but its frames count)
        log="$LOG_DIR/$m.resume.log"
        XDG_CONFIG_HOME="$cfg" run_game "$log" -deterministic -autoexit 60
        mission_checks "$log" "$m"
        restored "$log"
        report "$m resume" "$log" "$(grep -m1 '^\[RESUME\]' "$log")"

        # the same save, damaged (tests/smoke/damage_save.py): the main menu
        # shows, and the save is gone, so the next start does not try it again
        # (other-name: the mission's name beside it is cut short)
        for damage in unknown-brains other-name; do
            log="$LOG_DIR/$m.refused.$damage.log"
            cp "$cfg/resume.ims" "$cfg/resume.txt" "$saves/"
            if [ "$damage" = other-name ]; then
                printf 'mc2' > "$saves/resume.txt"
            else
                python3 "$SRC_DIR/tests/smoke/damage_save.py" "$damage" "$saves/resume.ims" || failed=1
            fi
            XDG_CONFIG_HOME="$cfg" run_game "$log" -uismoke "mainmenu"
            grep -q '^\[RESUME\] .* not loaded: ' "$log" || reasons+=("the save was not refused")
            ! ls "$saves"/resume.* >/dev/null 2>&1 || reasons+=("the refused save was left for the next start")
            walk_checks "$log"
            report "$m refused resume $damage" "$log" "$(grep -m1 '^\[RESUME\]' "$log")"
        done

        # The quick save, loaded into the battle from its start. Damaged, it is
        # refused and the battle ends as one nothing was loaded into does. One
        # from before the brain record loads, and ends as the whole one does.
        quick="$saves/testgame.ims"
        mv "$quick" "$cfg/whole.ims" 2>/dev/null || reasons+=("no quick save written")
        for damage in none whole old-brains no-end logistics no-warrior empty; do
            log="$LOG_DIR/$m.load.$damage.log"
            cp "$cfg/whole.ims" "$quick"
            case "$damage" in
                none|whole) ;;
                *) python3 "$SRC_DIR/tests/smoke/damage_save.py" "$damage" "$quick" || failed=1 ;;
            esac
            load_at=25; [ "$damage" = none ] && load_at=0
            XDG_CONFIG_HOME="$cfg" MC2_LOAD_AT=$load_at run_game "$log" \
                -mission "$(mission_arg "$m")" -deterministic -autoexit 60
            hash=$(grep -m1 '^\[STATEHASH\]' "$log" | cut -d' ' -f2)
            case "$damage" in
                none)  undisturbed=$hash; want=$hash ;;
                whole) loaded=$hash; want=$hash; restored "$log" ;;
                old-brains) want=$loaded; restored "$log" ;;
                *) want=$undisturbed
                   grep -q '^\[RESTORE\] .* not loaded: ' "$log" || reasons+=("the save was not refused") ;;
            esac
            [ -n "$hash" ] || reasons+=("no [STATEHASH] line")
            [ "$hash" = "$want" ] || reasons+=("the battle ended as $hash, not $want")
            report "$m load $damage" "$log" "$(grep -m1 '^\[RESTORE\]' "$log")"
        done
        rm -rf "$cfg"
    done
fi

# compare_states STATES OUT: the comparison of --play-on, its report to OUT
compare_states() {
    python3 "$SRC_DIR/scripts/restore_compare.py" "$1" --ticks "$PLAY_ON" \
        --expect "$SRC_DIR/scripts/restore_differences.txt" > "$2" 2>&1
}

if [ "$PLAY_ON" -gt 0 ]; then
    n=0
    for m in "${MISSION_LIST[@]}"; do
        n=$((n + 1))
        if ! new_config "playon$n"; then
            failed=1
            echo "FAIL $m play on: cannot set up a config directory in $CFG_BASE"
            continue
        fi
        log="$LOG_DIR/$m.playon.log"
        states="$LOG_DIR/$m.playon.states"
        result="$LOG_DIR/$m.playon.compared"
        rm -f "$states"
        # a tick or two more than is compared: the clock is a tick behind the turns
        XDG_CONFIG_HOME="$cfg" MC2_SAVE_AT=100 MC2_LOAD_AT=$((PLAY_ON + 102)) MC2_STATE_LOG="$states" \
            run_game "$log" -mission "$(mission_arg "$m")" -deterministic -autoexit $((2 * PLAY_ON + 110))
        mission_checks "$log" "$m"
        restored "$log"
        compare_states "$states" "$result" || reasons+=("after the load, $(head -1 "$result") ($result)")

        # The same states with one unit moved at the last tick after the load,
        # and with that tick gone: a comparison that lets these pass finds nothing.
        # The unit is one the log has, so this needs a battle that passed.
        if [ ${#reasons[@]} -eq 0 ]; then
            last=$(( $(awk '$1 == "loaded" { print $2; exit }' "$states") + PLAY_ON ))
            for spoil in moved missing; do
                awk -v last="$last" -v spoil="$spoil" '$1 == "loaded" { after = 1 }
                    after && $1 == "tick" && $2 == last && spoil == "missing" { next }
                    after && $1 == "tick" && $2 == last && $3 == "mover.0" { sub(/ pos\.x=[^ ]*/, " pos.x=1e9") }
                    { print }' "$states" > "$states.$spoil"
                want="first difference: tick $last, mover.0:pos.x"
                [ "$spoil" = missing ] && want="missing after the load, the first is $last"
                if compare_states "$states.$spoil" "$result.$spoil" || ! grep -qF "$want" "$result.$spoil"; then
                    reasons+=("the comparison did not find what was $spoil ($result.$spoil)")
                fi
                rm -f "$states.$spoil"
            done
        fi
        report "$m play on" "$log" "$PLAY_ON ticks after a load as without it"
        [ -f "$states" ] && gzip -f "$states"
        rm -rf "$cfg"
    done
fi

# Front-end walks: code/uismokedriver.cpp prints "[SCREEN] <name> shown" as
# each screen settles, then "[UISMOKE] done" (or "[UISMOKE] FAIL: <why>")
# and quits. Each walk gets a fresh config directory (XDG_CONFIG_HOME) holding
# only tests/smoke/campaign-save.fit, so the "Single Mission" list has a
# mission in it, and nothing the walk saves reaches the real one. The name has
# capitals, as a save a player names may. With MC2_ACTIVE_MOD the game keeps saves in mods/<id>/savegame there
# (planning/future-features/QUEST-ONE-APP.md), so the save goes there.
# MC2_UISMOKE_SAVES tells the driver it may save there: without it, a walk
# that saves fails rather than write into a player's config.
n=0
for w in $UI_WALKS; do
    n=$((n + 1))
    log="$LOG_DIR/ui$n.log"
    if ! new_config "$n" || ! cp "$SRC_DIR/tests/smoke/campaign-save.fit" "$saves/Campaign Save.fit"; then
        failed=1
        echo "FAIL ui$n: cannot set up a config directory in $CFG_BASE"
        continue
    fi
    XDG_CONFIG_HOME="$cfg" MC2_UISMOKE_SAVES=1 run_game "$log" -uismoke "$w"
    if [ "$w" = "$UI_CLOSED" ]; then
        grep -qs 'MissionFileName = "mc2_02"' "$saves/after_mission_mc2_01.fit" || reasons+=("the win was not saved")
    fi
    rm -rf "$cfg"
    walk_checks "$log"
    # every screen of the walk, in order
    # ("<screen>+<action>" steps show as "<screen>"; the driver fails the walk
    # itself if an action's button cannot be pressed)
    shown=$(sed -n 's/^\[SCREEN\] \(.*\) shown$/\1/p' "$log" | paste -sd, -)
    [ "$shown" = "$(printf '%s' "$w" | sed 's/+[a-z]*//g')" ] \
        || reasons+=("screens shown: ${shown:-none}")
    report "ui$n" "$log" "$(grep -m1 '^\[UISMOKE\] done' "$log")"
done

exit $failed
