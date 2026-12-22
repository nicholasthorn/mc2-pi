#!/usr/bin/env python3
"""Damages a copy of an in-mission save in one way, for the loads that
scripts/smoke.sh --restore expects to be refused, or removes the brain record
as a save from before it has none, which must still load.

usage: damage_save.py KIND SAVE.ims

KIND:
  no-end         no closing "END" (Mission::save did not finish)
  logistics      a byte of the packed logistics data changed
  no-mission     no mission settings packet: what follows is one slot early
  no-warrior     one pilot's packet missing from the middle
  no-objects     the object list's packet emptied
  empty          a file of no bytes
  cut            the last tenth of the file missing
  other-map      the save names a mission this install does not have
  unknown-brains it names an AI brain library no build has
  old-brains     (valid) no brain library record
"""

import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'scripts'))
import pakfile  # noqa: E402

LIBRARY = re.compile(rb'(\[MissionBrains\]\s*st Library *= *")[^"]*')
MISSION_NAME = re.compile(rb'(st MissionName *= *")[^"]*')
MISSION = 2                 # after the version and the campaign's name (Mission::save)
OBJECT_MANAGER_DATA = 60    # code/ondisksizes.cpp


def last_packet(data):
    """The number of the closing "END" packet (code/game_rules_save.h)."""
    return max(i for i, size in enumerate(pakfile.packet_sizes(data)) if size)


def edit(data, i, pattern, to):
    packet, found = pattern.subn(to, pakfile.read_packet(data, i))
    if not found:
        raise pakfile.PakError('packet %d does not have what is to change' % i)
    return pakfile.replace_packet(data, i, packet)


def first_warrior(data):
    """The first pilot: a 40-byte header (StaticMechWarriorData), then pilots
    of one size, far larger than a pathing table's link lists."""
    sizes = pakfile.packet_sizes(data)
    for i in range(MISSION + 1, len(sizes) - 2):
        if sizes[i] == 40 and sizes[i + 1] > 10000 and sizes[i + 1] == sizes[i + 2]:
            return i + 1
    raise pakfile.PakError('no pilots found')


def object_list(data):
    sizes = pakfile.packet_sizes(data)
    if OBJECT_MANAGER_DATA not in sizes[MISSION + 1:]:
        raise pakfile.PakError('no object list found')
    # the last of that size: a pathing table may have it too
    return len(sizes) - 1 - sizes[::-1].index(OBJECT_MANAGER_DATA)


def damage(kind, data):
    if kind == 'empty':
        return b''
    if kind == 'cut':
        return data[:len(data) * 9 // 10]
    if kind == 'no-mission':
        return pakfile.remove_packet(data, MISSION)
    if kind == 'other-map':
        return edit(data, MISSION, MISSION_NAME, rb'\1none-such')
    end = last_packet(data)
    if kind == 'no-end':
        return pakfile.remove_packet(data, end)
    if kind == 'logistics':
        good = pakfile.read_packet(data, end - 2)
        out = bytearray(pakfile.replace_packet(data, end - 2, good))
        # the packet's last bytes, zlib's check of the rest: 4 of the mission
        # number and 4 of "END" follow
        out[-10] ^= 0xFF
        return bytes(out)
    if kind == 'no-warrior':
        return pakfile.remove_packet(data, first_warrior(data) + 1)
    if kind == 'no-objects':
        return pakfile.replace_packet(data, object_list(data), b'')
    if kind == 'unknown-brains':
        return edit(data, end - 2, LIBRARY, rb'\1none-such')
    if kind == 'old-brains':
        return edit(data, end - 2, re.compile(rb'\[MissionBrains\]\s*st Library *= *"[^"]*"'), b'')
    raise pakfile.PakError('no damage called %s' % kind)


def main(kind, path):
    with open(path, 'rb') as f:
        data = f.read()
    try:
        data = damage(kind, data)
    except pakfile.PakError as e:
        print('%s: %s' % (path, e), file=sys.stderr)
        return 1
    with open(path, 'wb') as f:
        f.write(data)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
