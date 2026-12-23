#!/usr/bin/env python3
"""restore_compare.py - does a mission go on after a save and a load as it
would have without them?

Reads the state log (MC2_STATE_LOG, code/statelog.h) of a run that saved, went
on, loaded that save and went on again; or, with a second log, compares with a
run of its own that loaded the save. Compares the state right after the load
with the state at the save, then every tick of the mission clock both have, up
to --ticks after the save. Prints each field that differs, with the first and
the last tick it does, and both values at the first.

    restore_compare.py state.log [restored.log] --ticks 100
        [--expect FILE] [--max N]

A field is "<what>:<name>" (mover.3:pos.x, script.12:state). Numbers of units
and scripts are dropped from the summary, so one cause shows as one line.
--expect names a file of patterns, one a line with a reason after "#", for
differences that are known and meant. A number after a pattern is the most
ticks a field may differ, none of them the load itself. Exit status 1 when any
other difference is found, or a tick is missing.
"""

import argparse
import fnmatch
import re
import sys

LOAD = -1       # the moment right after the load, before the ticks


def read_log(path):
    """The states up to the first load, and those from it on, each as
    {(point, tick): {what: its fields as logged}}."""
    before, after = {}, {}
    states = before
    with open(path, encoding="latin-1") as log:
        for line in log:
            words = line.split(None, 3)
            if len(words) < 3:
                continue
            point, tick, what = words[0], int(words[1]), words[2]
            if point == "loaded":
                states = after
            states.setdefault((point, tick), {})[what] = words[3] if len(words) > 3 else ""
    return before, after


def fields_of(state, what):
    """{field: value}: a log is large, and only what differs gets split up."""
    if what not in state:
        return {}
    pairs = [word.partition("=")[::2] for word in state[what].split()]
    return {what + ":": "present", **{"%s:%s" % (what, name): value for name, value in pairs}}


def alike(field, before, after):
    """The same, or two numbers that differ only by rounding: a save keeps the
    mission clock as text with six decimals. A script's variables are logged as
    their bits, where the next real number is the next integer."""
    if before == after:
        return True
    if before is None or after is None:
        return False
    a, b = before.split(","), after.split(",")
    if len(a) != len(b):
        return False
    bits = field.startswith(("eternals:", "script."))
    for x, y in zip(a, b):
        try:
            x, y = float(x), float(y)
        except ValueError:
            if x != y:
                return False
            continue
        if bits:
            slack = 8 if min(abs(x), abs(y)) >= 2 ** 24 else 0
        else:
            slack = 0 if x == int(x) and y == int(y) else 2e-6 * max(1.0, abs(x))
        if abs(x - y) > slack:
            return False
    return True


def differences(before, after):
    """[(field, value before, value after)], in the first state's order."""
    found = []
    for what in list(before) + [w for w in after if w not in before]:
        if before.get(what) == after.get(what):
            continue
        a, b = fields_of(before, what), fields_of(after, what)
        found += [(f, a.get(f, "(none)"), b.get(f, "(none)"))
                  for f in list(a) + [f for f in b if f not in a] if not alike(f, a.get(f), b.get(f))]
    return found


def kind(field):
    """The field without the number of the unit or script it is of."""
    return re.sub(r"\.\d+", ".*", field.split(":")[0]) + ":" + field.split(":")[1]


def first_differences(straight, restored, ticks):
    """{field: [first, last, before, after, times]}: when each field first and
    last differs (LOAD, or a tick), its values the first time, and how often."""
    save_tick = next((tick for point, tick in restored if point == "loaded"), None)
    if save_tick is None:
        raise SystemExit("restore_compare: nothing was loaded")
    wanted = range(save_tick, save_tick + ticks + 1)
    for states, when in ((straight, "before"), (restored, "after")):
        missing = [tick for tick in wanted if ("tick", tick) not in states]
        if missing:
            raise SystemExit("restore_compare: %d of ticks %d to %d are missing %s the load, the first is %d"
                             % (len(missing), wanted[0], wanted[-1], when, missing[0]))
    pairs = [(LOAD, straight["tick", save_tick], restored["loaded", save_tick])]
    pairs += [(tick, straight["tick", tick], restored["tick", tick]) for tick in wanted]
    found = {}
    for when, a, b in pairs:
        for field, before, after in differences(a, b):
            entry = found.setdefault(field, [when, when, before, after, 0])
            entry[1] = when
            entry[4] += 1
    return found


def read_expected(path):
    """[(pattern, most ticks or None)]"""
    with open(path, encoding="utf-8") as lines:
        rows = [line.split("#")[0].split() for line in lines]
    return [(row[0], int(row[1]) if len(row) > 1 else None) for row in rows if row]


def limits(field, known):
    """The most ticks the field may differ by each pattern it matches (None: any)."""
    return [most for pattern, most in known if fnmatch.fnmatchcase(kind(field), pattern)]


def is_known(field, first, times, known):
    return any(most is None or (first != LOAD and times <= most) for most in limits(field, known))


def new_differences(straight, restored, ticks, known):
    """What first_differences finds and is not known."""
    return {field: entry for field, entry in first_differences(straight, restored, ticks).items()
            if not is_known(field, entry[0], entry[4], known)}


def self_check(straight, restored, ticks, known):
    """For states that passed: one unit moved at the last tick, then that tick
    gone, must be found. If not, the pass said nothing."""
    last = next(tick for point, tick in restored if point == "loaded") + ticks
    state = restored["tick", last]
    unit = next((what for what in state if re.fullmatch(r"mover\.\d+", what)), None)
    if unit is None:
        raise SystemExit("restore_compare: self-check: no unit in the states")
    moved = {**restored, ("tick", last): {**state, unit: re.sub(r"\bpos\.x=\S+", "pos.x=1e9", state[unit])}}
    if new_differences(straight, moved, ticks, known).get(unit + ":pos.x", [None])[0] != last:
        raise SystemExit("restore_compare: self-check: did not find %s moved at tick %d" % (unit, last))
    try:
        first_differences(straight, {at: what for at, what in restored.items() if at != ("tick", last)}, ticks)
    except SystemExit:
        return
    raise SystemExit("restore_compare: self-check: did not find that tick %d is missing" % last)


def shorten(before, after, width=60):
    """Both values, a list cut down to the items that differ."""
    a, b = before.split(","), after.split(",")
    if len(a) == len(b) and len(a) > 1:
        parts = ["[%d] %s -> %s" % (i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y]
        text = "; ".join(parts)
    else:
        text = "%s -> %s" % (before, after)
    return text if len(text) <= 2 * width else text[:2 * width] + "..."


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log")
    parser.add_argument("restored", nargs="?", help="the log of another run, that loaded the save")
    parser.add_argument("--ticks", type=int, default=100)
    parser.add_argument("--expect", help="file of patterns of known differences")
    parser.add_argument("--self-check", action="store_true",
                        help="after a pass, spoil the states and fail unless that is found")
    parser.add_argument("--max", type=int, default=60, help="kinds of field to print")
    args = parser.parse_args()

    straight, restored = read_log(args.log)
    if args.restored:
        restored = read_log(args.restored)[1]
    known = read_expected(args.expect) if args.expect else []
    kinds = {}
    for field, (first, last, before, after, times) in new_differences(straight, restored, args.ticks, known).items():
        kinds.setdefault(kind(field), []).append((first, last, field, before, after, times))

    listed = sorted(kinds.items(), key=lambda item: min(item[1]))
    if listed:
        first, _, field = min(listed[0][1])[:3]
        print("first difference: %s, %s" % ("at the load" if first == LOAD else "tick %d" % first, field))
    for name, all_of_it in listed[:args.max]:
        first, _, field, before, after, _ = min(all_of_it)
        last = max(d[1] for d in all_of_it)
        when = "-".join("load" if m == LOAD else str(m) for m in sorted({first, last}))
        most = max(limits(field, known), default=None)
        over = "" if most is None else " (may differ %d ticks and not at the load, did %d)" % (most, max(d[5] for d in all_of_it))
        print("%-9s %-34s x%-3d %s: %s%s" % (when, name, len(all_of_it), field.split(":")[0], shorten(before, after), over))
    if len(listed) > args.max:
        print("... and %d more kinds of field" % (len(listed) - args.max))
    if not listed:
        if args.self_check:
            self_check(straight, restored, args.ticks, known)
        print("no differences but the known ones")
    return 1 if listed else 0


if __name__ == "__main__":
    sys.exit(main())
