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
        [--ignore PATTERN ...] [--expect FILE] [--max N]

A field is "<what>:<name>" (mover.3:pos.x, script.12:state). Numbers of units
and scripts are dropped from the summary, so one cause shows as one line.
--expect names a file of patterns, one a line with a reason after "#", for
differences that are known and meant. A number after a pattern is the most
ticks a field may differ, none of them the load itself. Exit status 1 when any
other difference is found.
"""

import argparse
import fnmatch
import re
import sys


def read_log(path):
    """The states up to the first load, and those from it on, each as
    {(point, tick): {field: value}}."""
    before, after = {}, {}
    states = before
    with open(path, encoding="latin-1") as log:
        for line in log:
            words = line.split()
            if len(words) < 3:
                continue
            point, tick, what = words[0], int(words[1]), words[2]
            if point == "loaded":
                states = after
            state = states.setdefault((point, tick), {})
            state[what + ":"] = "present"
            for word in words[3:]:
                name, _, value = word.partition("=")
                state["%s:%s" % (what, name)] = value
    return before, after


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
    fields = list(before) + [f for f in after if f not in before]
    return [(f, before.get(f, "(none)"), after.get(f, "(none)"))
            for f in fields if not alike(f, before.get(f), after.get(f))]


def kind(field):
    """The field without the number of the unit or script it is of."""
    return re.sub(r"\.\d+", ".*", field.split(":")[0]) + ":" + field.split(":")[1]


def first_differences(straight, restored, ticks):
    """{field: [first, last, before, after, times]}: when each field first and
    last differs ("load", or a tick), its values the first time, and how often."""
    save_tick = next((tick for point, tick in restored if point == "loaded"), None)
    if save_tick is None:
        raise SystemExit("restore_compare: nothing was loaded")
    if ("tick", save_tick) not in straight:
        raise SystemExit("restore_compare: no state at tick %d before the load" % save_tick)
    pairs = [("load", straight["tick", save_tick], restored["loaded", save_tick])]
    pairs += [(str(tick), straight["tick", tick], restored["tick", tick])
              for tick in range(save_tick, save_tick + ticks + 1)
              if ("tick", tick) in straight and ("tick", tick) in restored]
    if len(pairs) - 1 < ticks:
        raise SystemExit("restore_compare: only %d of %d ticks are in both" % (len(pairs) - 1, ticks))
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


def is_known(field, first, times, known):
    return any(fnmatch.fnmatchcase(kind(field), pattern) and (most is None or (first != "load" and times <= most))
               for pattern, most in known)


def shorten(before, after, width=60):
    """Both values, a list cut down to the items that differ."""
    a, b = before.split(","), after.split(",")
    if len(a) == len(b) and len(a) > 1:
        parts = ["[%d] %s -> %s" % (i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y]
        text = "; ".join(parts)
    else:
        text = "%s -> %s" % (before, after)
    return text if len(text) <= 2 * width else text[:2 * width] + "..."


def moment(when):
    return -1 if when == "load" else int(when)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log")
    parser.add_argument("restored", nargs="?", help="the log of another run, that loaded the save")
    parser.add_argument("--ticks", type=int, default=100)
    parser.add_argument("--ignore", action="append", default=[], help="pattern of fields to leave out")
    parser.add_argument("--expect", help="file of patterns of known differences")
    parser.add_argument("--max", type=int, default=60, help="kinds of field to print")
    args = parser.parse_args()

    straight, restored = read_log(args.log)
    if args.restored:
        restored = read_log(args.restored)[1]
    found = first_differences(straight, restored, args.ticks)
    known = [(p, None) for p in args.ignore] + (read_expected(args.expect) if args.expect else [])
    kinds = {}
    for field, (first, last, before, after, times) in found.items():
        if not is_known(field, first, times, known):
            kinds.setdefault(kind(field), []).append((moment(first), moment(last), field, before, after))

    listed = sorted(kinds.items(), key=lambda item: min(item[1]))
    for name, all_of_it in listed[:args.max]:
        first, _, field, before, after = min(all_of_it)
        last = max(d[1] for d in all_of_it)
        when = "-".join("load" if m < 0 else str(m) for m in sorted({first, last}))
        print("%-9s %-34s x%-3d %s: %s" % (when, name, len(all_of_it), field.split(":")[0], shorten(before, after)))
    if len(listed) > args.max:
        print("... and %d more kinds of field" % (len(listed) - args.max))
    if not listed:
        print("no differences%s" % (" but the known ones" if found else ""))
    return 1 if listed else 0


if __name__ == "__main__":
    sys.exit(main())
