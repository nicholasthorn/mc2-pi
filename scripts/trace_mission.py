#!/usr/bin/env python3
"""Run a mission headless at the fixed game step and say what each unit did.

Runs the game (Xvfb, Mesa llvmpipe, as scripts/smoke.sh) with -deterministic
and MC2_BENCH_DUMP, which prints every mover's state every frame
(code/benchdirector.cpp), then prints the objective lines and, per unit, its
status changes (0 normal, 1 disabled, 2 destroyed) with the frame (30 a
second) and position, and where it ended with its order (2 move, 16 attack,
21 capture: code/tacordr.h). Build the mission with --autoplay first to
watch the test lance play it. Deterministic: the same build gives the same
run, so a change can be compared.

A unit that never leaves its start is usually in the off-map strip
(map_survey.py marks it) or walled in; a unit on a move order that never
moves has a goal it cannot reach (a closed gate, a building's footprint).

The binary given by --mc2 (and its build's libmc2res_64.so) is copied into
the game directory first.

usage: scripts/trace_mission.py --game-dir DIR --mc2 BUILD/mc2 MISSION [--frames 30000] [--log FILE]
       scripts/trace_mission.py --summarise LOG
"""

import argparse
import os
import shutil
import subprocess
import sys


def summarise(text):
    """{(index, name, team): {'start', 'changes': [(frame, status, x, y)], 'last': (frame, x, y, order)}}.
    A captured unit shows up again under its new team."""
    units, status = {}, {}
    for line in text.split('\n'):
        if not line.startswith('[STATE] '):
            continue
        head, _, tail = line.partition(' team ')
        h, t = head.split(), tail.split()
        try:
            frame, idx, name, team = int(h[1]), int(h[2]), ' '.join(h[3:]), int(t[0])
            x, y = round(float.fromhex(t[2])), round(float.fromhex(t[3]))
            st, order = int(t[8]), int(t[12])
        except (ValueError, IndexError):
            continue
        key = (idx, name, team)
        u = units.setdefault(key, {'start': (frame, x, y), 'changes': []})
        if status.get(key) != st:
            u['changes'].append((frame, st, x, y))
            status[key] = st
        u['last'] = (frame, x, y, order)
    return units


def report(text):
    out = [line for line in text.split('\n')
           if line.startswith(('[OBJECTIVE] ', '[MISSION] ')) and ' message: ' not in line or 'STOP' in line]
    for (idx, name, team), u in sorted(summarise(text).items()):
        out.append('%2d %-14s team %d from (%d,%d) %s; last f%d (%d,%d) order %d' % (
            idx, name, team, u['start'][1], u['start'][2],
            ' '.join('f%d:s%d@(%d,%d)' % c for c in u['changes']), *u['last']))
    return '\n'.join(out)


def run(game_dir, mc2, mission, frames, log):
    # the binary (and its resource library) are copied into the game
    # directory, as smoke.sh does; not when --mc2 is the game's own
    res = os.path.join(os.path.dirname(mc2), 'out', 'res', 'libmc2res_64.so')
    for src in (mc2, res):
        dst = os.path.join(game_dir, os.path.basename(src))
        if os.path.isfile(src) and not (os.path.exists(dst) and os.path.samefile(src, dst)):
            # beside it, then renamed: a running game keeps the file it loaded (install_build.sh)
            shutil.copy(src, dst + '.new')
            os.replace(dst + '.new', dst)
    opts = os.path.join(game_dir, 'options.cfg')
    if not os.path.isfile(opts):
        shutil.copy(os.path.join(game_dir, 'minprefs.cfg'), opts)
    env = dict(os.environ, SDL_VIDEODRIVER='x11', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1',
               MC2_STOP_EXITS='1', MC2_BENCH_DUMP='0,100000000')
    env.pop('WAYLAND_DISPLAY', None)
    with open(log, 'w') as f:
        subprocess.run(['timeout', '1800', 'xvfb-run', '-a', '-s', '-screen 0 1024x768x24', './mc2', '-mission',
                        mission, '-autoexit', str(frames), '-deterministic'],
                       cwd=game_dir, env=env, stdout=f, stderr=subprocess.STDOUT)
    with open(log, errors='replace') as f:
        return f.read()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('mission', nargs='?')
    ap.add_argument('--game-dir')
    ap.add_argument('--mc2', help='the game binary to copy in (its build dir also gives libmc2res_64.so)')
    ap.add_argument('--frames', type=int, default=30000)
    ap.add_argument('--log', help='where to keep the run log (default <mission>.trace.log here)')
    ap.add_argument('--summarise', metavar='LOG', help='only summarise an earlier log')
    a = ap.parse_args(argv)
    if a.summarise:
        with open(a.summarise, errors='replace') as f:
            print(report(f.read()))
        return 0
    if not (a.mission and a.game_dir and a.mc2):
        ap.error('give MISSION, --game-dir and --mc2 (or --summarise LOG)')
    text = run(a.game_dir, os.path.abspath(a.mc2), a.mission, a.frames,
               os.path.abspath(a.log or '%s.trace.log' % a.mission))
    print(report(text))
    return 0


if __name__ == '__main__':
    sys.exit(main())
