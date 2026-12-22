#!/usr/bin/env python3
"""Rewrites an in-mission save to name an AI brain library no build has, so
that Mission::saveRefused refuses it (scripts/smoke.sh --restore).

usage: unknown_brains.py SAVE.ims
"""

import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'scripts'))
import pakfile  # noqa: E402

LIBRARY = re.compile(rb'(\[MissionBrains\]\s*st Library *= *")[^"]*')


def main(path):
    with open(path, 'rb') as f:
        data = f.read()
    # the logistics data, near the end (code/game_rules_save.h)
    for i in reversed(range(pakfile.packet_count(data))):
        packet = pakfile.read_packet(data, i)
        if LIBRARY.search(packet):
            with open(path, 'wb') as f:
                f.write(pakfile.replace_packet(data, i, LIBRARY.sub(rb'\1none-such', packet)))
            return 0
    print('%s records no brain library' % path, file=sys.stderr)
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
