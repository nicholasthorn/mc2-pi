#!/usr/bin/env python3
"""Look at a stock map in the catalogue before putting a mission on it.

  starts MAP            every start (unit, team, off-map), turrets, and the
                        positions of the buildings named
  near MAP X Y R        buildings, turrets and starts within R of (X, Y),
                        nearest first; walls only counted
  ascii MAP X0 Y0 X1 Y1 STEP
                        a character map of that box, one character a STEP
                        metres square: # wall, T turret, G gate control,
                        P turret generator, C turret control, H headquarters,
                        b other building, p player start, s other start,
                        x off-map start (units there cannot move)

Mission positions are world metres, y up (north). The catalogue is
campaigns/maps.json from scripts/map_catalogue.py.

usage: scripts/map_survey.py [--catalogue campaigns/maps.json] starts MAP [NAME,NAME...]
"""

import argparse
import json
import os
import sys

MARKS = {'Gate Control': 'G', 'Turret Generator': 'P', 'Turret Control': 'C', 'Headquarters': 'H'}


def _d2(a, x, y):
    return (a['x'] - x) ** 2 + (a['y'] - y) ** 2


def near(entry, x, y, r):
    lines, walls = [], 0
    for o in sorted(entry['objects'], key=lambda o: _d2(o, x, y)):
        if _d2(o, x, y) > r * r:
            continue
        name = o.get('name') or '(type %d)' % o['type']
        if 'Wall' in name or 'Median' in name:
            walls += 1
            continue
        lines.append('%-8s %-22s team %2s (%6.0f, %6.0f) %4.0f m%s' % (
            o['kind'], name, o['team'], o['x'], o['y'], _d2(o, x, y) ** 0.5,
            ' id %s' % o['id'] if o.get('id') is not None else ''))
    for i, s in enumerate(entry['starts']):
        if _d2(s, x, y) <= r * r:
            lines.append('start %d %s team %s (%.0f, %.0f)%s' % (i, s.get('unit', ''), s.get('team'), s['x'], s['y'],
                                                               ' OFF-MAP' if s.get('offmap') else ''))
    lines.append('walls: %d' % walls)
    return lines


def ascii_map(entry, x0, y0, x1, y1, step):
    cols, rows = int((x1 - x0) // step) + 1, int((y1 - y0) // step) + 1
    grid = [['.'] * cols for _ in range(rows)]

    def put(x, y, ch, over='.b#'):
        if x0 <= x <= x1 and y0 <= y <= y1:
            r, c = int((y1 - y) // step), int((x - x0) // step)
            if grid[r][c] in over:
                grid[r][c] = ch
    for o in entry['objects']:
        name = o.get('name') or ''
        put(o['x'], o['y'], MARKS.get(name) or ('T' if o['kind'] == 'turret' else '#' if 'Wall' in name else 'b'))
    for s in entry['starts']:
        put(s['x'], s['y'], 'x' if s.get('offmap') else ('p' if s.get('team') == 0 else 's'), over='.b#GPCHT')
    return [''.join(r) for r in grid]


def starts(entry, names):
    out = ['start %2d %s %-14s (%6.0f, %6.0f)%s' % (i, 'P' if s.get('team') == 0 else ' ', s.get('unit', ''),
                                                  s['x'], s['y'], ' OFF-MAP' if s.get('offmap') else '')
           for i, s in enumerate(entry['starts'])]
    out.append('turrets: ' + ' '.join('(%.0f,%.0f)' % (o['x'], o['y'])
                                      for o in entry['objects'] if o['kind'] == 'turret'))
    for o in entry['objects']:
        if o.get('name') in names:
            out.append('%-22s team %2s (%6.0f, %6.0f) id %s' % (o['name'], o['team'], o['x'], o['y'], o.get('id')))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--catalogue', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                                                        'campaigns', 'maps.json'))
    ap.add_argument('command', choices=('starts', 'near', 'ascii'))
    ap.add_argument('map')
    ap.add_argument('args', nargs='*')
    a = ap.parse_args(argv)
    if not os.path.isfile(a.catalogue):
        print('map_survey: no catalogue %s (scripts/map_catalogue.py makes it)' % a.catalogue, file=sys.stderr)
        return 2
    cat = {e['name'].lower(): e for e in json.load(open(a.catalogue))}
    entry = cat.get(a.map.lower())
    if not entry:
        print('map_survey: no map %s in the catalogue' % a.map, file=sys.stderr)
        return 2
    try:
        if a.command == 'starts':
            out = starts(entry, set(a.args[0].split(',')) if a.args else set())
        elif a.command == 'near':
            out = near(entry, *(float(v) for v in a.args[:3]))
        else:
            out = ascii_map(entry, *(float(v) for v in a.args[:5]))
    except TypeError:
        ap.error('wrong number of arguments for %s' % a.command)
    print('\n'.join(out))
    return 0


if __name__ == '__main__':
    sys.exit(main())
