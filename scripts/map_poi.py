#!/usr/bin/env python3
"""Points of interest on each map, and how they connect (for varied starts).

A generated contract that drops the player at a random point needs to know
three things the catalogue alone does not say: where the places worth going
are, whether one can be walked to from another, and how far the walk is.

Step 1, from the catalogue (campaigns/maps.json, scripts/map_catalogue.py):
  site   buildings and turrets standing close together (walls left out; a
         lone ordinary building is not a point, a lone notable one is)
  start  the stock starts, grouped; off-map starts left out
  nav    the stock nav markers
  Every pair of points gets its straight-line distance.

Step 2, from the engine's area dump (MC2_DUMP_AREAS=1 prints the ground
level of the baked long-range path graph when a mission starts: every cell's
area, every area, every door between two areas; code/mission.cpp). With it
each point gets an anchor on passable ground, and each pair says whether it
can be walked ("open"), only through a closed gate or wall ("gated") or not
at all ("no"), with the length of the walk through the doors.

Writes <out>.json (per map: points, links) and <out>.md (a summary).

usage: scripts/map_poi.py --catalogue campaigns/maps.json --out campaigns/pois
           [--logs DIR] [--maps "a b"]
       scripts/map_poi.py --catalogue FILE --logs DIR starts MAP X Y MIN MAX
       scripts/map_poi.py --catalogue FILE --logs DIR --maps "a b" --starts-fit FILE
  --logs DIR   <map>.log files from scripts/map_catalogue.py (run with a game
               that has MC2_DUMP_AREAS); without it, step 1 only
  starts       passable points whose walk to (X, Y) is MIN to MAX long
"""

import argparse
import heapq
import json
import math
import os
import re
import sys

SITE_LINK = 350.0       # buildings this close belong to one site (world units)
START_LINK = 300.0      # starts this close are one group
NOT_A_POINT = ('wall', 'median', 'fence', 'barrier', 'hedge')
# worth a point even alone: what objectives name and what a contract can use
NOTABLE = ('headquarters', 'hq', 'control', 'generator', 'resource', 'depot', 'repair',
           'sensor', 'tower', 'airfield', 'hangar', 'factory', 'bunker', 'command',
           'communications', 'fuel', 'ammo', 'warehouse', 'dropship', 'landing')


def _dist(ax, ay, bx, by):
    return math.hypot(ax - bx, ay - by)


def _groups(items, link):
    """Single-link clusters of items ({'x', 'y'}) no farther apart than link."""
    cell = {}
    for i, it in enumerate(items):
        cell.setdefault((int(it['x'] // link), int(it['y'] // link)), []).append(i)
    parent = list(range(len(items)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    for (cx, cy), members in cell.items():
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for j in cell.get((cx + dx, cy + dy), ()):
                    for i in members:
                        if i < j and _dist(items[i]['x'], items[i]['y'],
                                           items[j]['x'], items[j]['y']) <= link:
                            parent[find(i)] = find(j)
    out = {}
    for i in range(len(items)):
        out.setdefault(find(i), []).append(items[i])
    return [out[k] for k in sorted(out, key=lambda k: min(id_key(m) for m in out[k]))]


def id_key(item):
    return (round(item['x'], 1), round(item['y'], 1))


def _is_wall(name):
    low = (name or '').lower()
    return any(w in low for w in NOT_A_POINT)


def _is_notable(name):
    low = (name or '').lower()
    return any(w in low for w in NOTABLE)


def _majority(values):
    counts = {}
    for v in values:
        counts[v] = counts.get(v, 0) + 1
    return max(sorted(counts, key=str), key=lambda v: counts[v]) if counts else None


def find_pois(entry):
    """The points of one catalogue entry, in a stable order with stable ids."""
    pois = []
    starts = [s for s in entry.get('starts', [])
              if s.get('x') is not None and s.get('y') is not None and not s.get('offmap')]
    things = [o for o in entry.get('objects', []) if not _is_wall(o.get('name'))]
    for group in _groups(things, SITE_LINK):
        names = [o.get('name') or '(type %d)' % o['type'] for o in group]
        turrets = sum(1 for o in group if o['kind'] == 'turret')
        if len(group) < 3 and not turrets and not any(_is_notable(n) for n in names):
            continue
        x = sum(o['x'] for o in group) / len(group)
        y = sum(o['y'] for o in group) / len(group)
        radius = max(_dist(x, y, o['x'], o['y']) for o in group)
        counts = {}
        for n in names:
            counts[n] = counts.get(n, 0) + 1
        ranked = sorted(counts, key=lambda n: (not _is_notable(n), -counts[n], n))
        inside = [s for s in starts if _dist(x, y, s['x'], s['y']) <= radius + SITE_LINK]
        inside.sort(key=lambda s: _dist(x, y, s['x'], s['y']))
        pois.append({'kind': 'site', 'label': ranked[0], 'x': x, 'y': y, 'radius': radius,
                     'buildings': len(group) - turrets, 'turrets': turrets,
                     'team': _majority(o['team'] for o in group), 'names': ranked,
                     'anchor': [inside[0]['x'], inside[0]['y']] if inside else None})
    for group in _groups(starts, START_LINK):
        x = sum(s['x'] for s in group) / len(group)
        y = sum(s['y'] for s in group) / len(group)
        first = min(group, key=lambda s: _dist(x, y, s['x'], s['y']))
        pois.append({'kind': 'start', 'label': 'player start' if any(s.get('player') for s in group)
                     else 'start, team %s' % _majority(s.get('team') for s in group),
                     'x': x, 'y': y, 'radius': max(_dist(x, y, s['x'], s['y']) for s in group),
                     'units': len(group), 'player': any(s.get('player') for s in group),
                     'team': _majority(s.get('team') for s in group),
                     'anchor': [first['x'], first['y']]})
    for n in entry.get('nav', []):
        if n.get('x') is None or n.get('y') is None:
            continue
        pois.append({'kind': 'nav', 'label': 'nav marker', 'x': n['x'], 'y': n['y'],
                     'radius': 0.0, 'anchor': None})
    seen = {}
    for p in pois:
        seen[p['kind']] = seen.get(p['kind'], 0) + 1
        p['id'] = '%s%d' % (p['kind'], seen[p['kind']])
    return pois


def straight_links(pois):
    links = []
    for i, a in enumerate(pois):
        for b in pois[i + 1:]:
            links.append({'a': a['id'], 'b': b['id'],
                          'distance': _dist(a['x'], a['y'], b['x'], b['y']),
                          'reachable': None, 'path': None})
    return links


#-------------------------------------------------------------------- areas
AREAMAP_LINE = re.compile(r'^\[AREAMAP\] (\S+) level=(\d+) width=(\d+) height=(\d+) '
                          r'cell=([\d.]+) x0=(-?[\d.]+) y0=(-?[\d.]+) areas=(\d+) doors=(\d+)')
AREA_LINE = re.compile(r'^\[AREA\] (\d+) type=(-?\d+) open=(\d) offmap=(\d) team=(-?\d+)')
DOOR_LINE = re.compile(r'^\[DOOR\] (\d+) row=(-?\d+) col=(-?\d+) len=(-?\d+) dir=(-?\d+) '
                       r'a0=(-?\d+) a1=(-?\d+) open=(\d) team=(-?\d+)')
ROW_LINE = re.compile(r'^\[AREAROW\] (\d+) ((?:-?\d+\*\d+ ?)+)\s*$')
END_LINE = re.compile(r'^\[AREAMAP-END\] rows=(\d+)')


class Areas:
    """The ground level of a map's long-range path graph."""

    def __init__(self, width, height, cell, x0, y0):
        self.width, self.height, self.cell, self.x0, self.y0 = width, height, cell, x0, y0
        self.grid = [None] * height     # per row: list of area ids (-1, -2: blocked)
        self.areas = {}                 # id -> {'open', 'offmap', 'type', 'team'}
        self.doors = []                 # {'x', 'y', 'a0', 'a1', 'open'}
        self._by_area = None
        self._comp = {}

    # cells and world: row 0 is the north edge, world y runs up
    def cell_of(self, x, y):
        col = int(math.floor((x - self.x0) / self.cell + 0.5))
        row = int(math.floor((self.y0 - y) / self.cell + 0.5))
        if 0 <= row < self.height and 0 <= col < self.width:
            return row, col
        return None

    def centre(self, row, col):
        return (self.x0 + col * self.cell, self.y0 - row * self.cell)

    def area_at(self, x, y):
        rc = self.cell_of(x, y)
        return None if rc is None else self.grid[rc[0]][rc[1]]

    def usable(self, area):
        info = self.areas.get(area)
        return area is not None and area >= 0 and not (info and info['offmap'])

    def passable_near(self, x, y, reach=40):
        """The centre of the nearest cell units can stand on, or None."""
        rc = self.cell_of(x, y)
        if rc is None:
            return None
        best = None
        for ring in range(reach + 1):
            if best is not None and ring * self.cell > best[0]:
                break
            for r in range(rc[0] - ring, rc[0] + ring + 1):
                if not 0 <= r < self.height:
                    continue
                edge = r in (rc[0] - ring, rc[0] + ring)
                cols = range(rc[1] - ring, rc[1] + ring + 1) if edge else (rc[1] - ring, rc[1] + ring)
                for c in cols:
                    if 0 <= c < self.width and self.usable(self.grid[r][c]):
                        cx, cy = self.centre(r, c)
                        d = _dist(x, y, cx, cy)
                        if best is None or d < best[0]:
                            best = (d, cx, cy)
        return None if best is None else (best[1], best[2])

    def _door_open(self, door):
        def area_open(a):
            return self.areas.get(a, {'open': True})['open']
        return door['open'] and area_open(door['a0']) and area_open(door['a1'])

    def _components(self, gated):
        if gated in self._comp:
            return self._comp[gated]
        parent = {}

        def find(i):
            parent.setdefault(i, i)
            while parent[i] != i:
                parent[i] = parent[parent[i]]
                i = parent[i]
            return i

        for d in self.doors:
            if gated or self._door_open(d):
                parent[find(d['a0'])] = find(d['a1'])
        self._comp[gated] = find
        return find

    def reach(self, a, b):
        """'open', 'gated' (only through a closed door) or 'no'."""
        if not self.usable(a) or not self.usable(b):
            return 'no'
        if a == b or self._components(False)(a) == self._components(False)(b):
            return 'open'
        if self._components(True)(a) == self._components(True)(b):
            return 'gated'
        return 'no'

    def _doors_of(self, area):
        if self._by_area is None:
            self._by_area = {}
            for i, d in enumerate(self.doors):
                self._by_area.setdefault(d['a0'], []).append(i)
                self._by_area.setdefault(d['a1'], []).append(i)
        return self._by_area.get(area, ())

    def walk_from(self, p, gated=False):
        """Dijkstra over the doors from point p: (cost to each door, p's area)."""
        start = self.area_at(*p)
        cost = {}
        if not self.usable(start):
            return cost, start
        heap = []
        for i in self._doors_of(start):
            d = self.doors[i]
            if gated or self._door_open(d):
                heapq.heappush(heap, (_dist(p[0], p[1], d['x'], d['y']), i))
        while heap:
            c, i = heapq.heappop(heap)
            if i in cost:
                continue
            cost[i] = c
            d = self.doors[i]
            for area in (d['a0'], d['a1']):
                for j in self._doors_of(area):
                    e = self.doors[j]
                    if j not in cost and (gated or self._door_open(e)):
                        heapq.heappush(heap, (c + _dist(d['x'], d['y'], e['x'], e['y']), j))
        return cost, start

    def length_to(self, walk, q):
        """The walk's length to point q in another area (walk: from walk_from),
        or None."""
        cost, start = walk
        goal = self.area_at(*q)
        if not self.usable(start) or not self.usable(goal):
            return None
        best = None
        for i in self._doors_of(goal):
            if i in cost:
                d = self.doors[i]
                total = cost[i] + _dist(d['x'], d['y'], q[0], q[1])
                if best is None or total < best:
                    best = total
        return best

    def path_length(self, p, q, gated=False):
        """Length of the walk from p to q through the doors, or None."""
        return _length(self, p, self.walk_from(p, gated), q)


def parse_areas(text):
    """The area dump in a mission's log, or None when absent or cut short."""
    areas, rows, end = None, 0, None
    for line in text.replace('\r', '').split('\n'):
        if not line.startswith('[A') and not line.startswith('[D'):
            continue
        m = AREAMAP_LINE.match(line)
        if m:
            areas = Areas(int(m.group(3)), int(m.group(4)), float(m.group(5)),
                          float(m.group(6)), float(m.group(7)))
            expected = (int(m.group(8)), int(m.group(9)))
            continue
        if areas is None:
            continue
        m = AREA_LINE.match(line)
        if m:
            areas.areas[int(m.group(1))] = {'type': int(m.group(2)), 'open': m.group(3) == '1',
                                            'offmap': m.group(4) == '1', 'team': int(m.group(5))}
            continue
        m = DOOR_LINE.match(line)
        if m:
            row, col, length = int(m.group(2)), int(m.group(3)), int(m.group(4))
            if int(m.group(5)) == 1:
                row += length // 2
            else:
                col += length // 2
            x, y = areas.centre(row, col)
            areas.doors.append({'x': x, 'y': y, 'a0': int(m.group(6)), 'a1': int(m.group(7)),
                                'open': m.group(8) == '1'})
            continue
        m = ROW_LINE.match(line)
        if m:
            r = int(m.group(1))
            cells = []
            for run in m.group(2).split():
                a, n = run.split('*')
                cells += [int(a)] * int(n)
            if r < areas.height and len(cells) == areas.width and areas.grid[r] is None:
                areas.grid[r] = cells
                rows += 1
            continue
        m = END_LINE.match(line)
        if m:
            end = int(m.group(1))
    if areas is None or end != areas.height or rows != areas.height:
        return None
    if (len(areas.areas), len(areas.doors)) != expected:
        return None
    return areas


def anchor_pois(pois, areas):
    """Give every point an anchor on passable ground (its own when it has one
    that the area map agrees with)."""
    for p in pois:
        a = p.get('anchor')
        if a and areas.usable(areas.area_at(a[0], a[1])):
            continue
        near = areas.passable_near(p['x'], p['y'])
        p['anchor'] = [near[0], near[1]] if near else None


def area_links(pois, areas):
    links = []
    walks = {}
    for p in pois:
        if p.get('anchor'):
            pt = (p['anchor'][0], p['anchor'][1])
            walks[p['id']] = (pt, areas.walk_from(pt, False), areas.walk_from(pt, True))
    for i, a in enumerate(pois):
        for b in pois[i + 1:]:
            link = {'a': a['id'], 'b': b['id'], 'distance': _dist(a['x'], a['y'], b['x'], b['y']),
                    'reachable': 'no', 'path': None}
            if a['id'] in walks and b['id'] in walks:
                pa, open_walk, gated_walk = walks[a['id']]
                pb = walks[b['id']][0]
                link['reachable'] = areas.reach(areas.area_at(*pa), areas.area_at(*pb))
                if link['reachable'] != 'no':
                    walk = open_walk if link['reachable'] == 'open' else gated_walk
                    link['path'] = _length(areas, pa, walk, pb)
            links.append(link)
    return links


def _length(areas, p, walk, q):
    a, b = areas.area_at(*p), areas.area_at(*q)
    if not areas.usable(a) or not areas.usable(b):
        return None
    if a == b:
        return _dist(p[0], p[1], q[0], q[1])
    d = areas.length_to(walk, q)
    return None if d is None else max(d, _dist(p[0], p[1], q[0], q[1]))


def start_candidates(areas, target, lo, hi, step=4):
    """Passable cell centres whose walk to target is lo to hi long:
    [(x, y, length)], every step-th cell, nearest first."""
    goal = areas.passable_near(target[0], target[1])
    if goal is None:
        return []
    walk = areas.walk_from(goal, False)
    goal_area = areas.area_at(*goal)
    out = []
    for r in range(0, areas.height, step):
        for c in range(0, areas.width, step):
            a = areas.grid[r][c]
            if not areas.usable(a) or areas.reach(a, goal_area) != 'open':
                continue
            pt = areas.centre(r, c)
            d = _length(areas, goal, walk, pt)
            if d is not None and lo <= d <= hi:
                out.append((pt[0], pt[1], d))
    return sorted(out, key=lambda t: (t[2], t[0], t[1]))


#------------------------------------------------------------- start pairs
PLAYER_CLEAR = 6        # cells of open ground each way round a player start
ENEMY_CLEAR = 4         # and round where the enemy lance stands
EDGE_CELLS = 8          # nothing this close to the map's edge
NPC_GAP = 1800.0        # bystanders (a garrison, civilians) stand this far from the
                        # enemy in a straight line: the enemy's brain goes for anything
                        # within 150 m, which is 750 here (a brain's radius is in
                        # metres, 5 units each), and both groups spread 128 each way.
                        # 1100 was safe but read as "right next to the enemy" in play.
NPC_NEAR = 2000.0       # and a walk of
NPC_FAR = 3200.0        # this much from it,
NPC_FROM_PLAYER = 800.0  # and not on top of the player's start


def clear_ground(areas, x, y, cells):
    """Every cell within `cells` of (x, y) is ground of one area group, away
    from the map's edge: room for a lance to stand."""
    rc = areas.cell_of(x, y)
    if rc is None:
        return False
    row, col = rc
    if not (EDGE_CELLS <= row < areas.height - EDGE_CELLS and EDGE_CELLS <= col < areas.width - EDGE_CELLS):
        return False
    home = areas.grid[row][col]
    if not areas.usable(home):
        return False
    for r in range(row - cells, row + cells + 1):
        for c in range(col - cells, col + cells + 1):
            a = areas.grid[r][c]
            if not areas.usable(a) or (a != home and areas.reach(a, home) != 'open'):
                return False
    return True


def _clear_near(areas, x, y, cells, reach=12):
    """(x, y) if it is clear ground, else the nearest clear cell centre."""
    if clear_ground(areas, x, y, cells):
        return (x, y)
    rc = areas.cell_of(x, y)
    if rc is None:
        return None
    best = None
    for r in range(rc[0] - reach, rc[0] + reach + 1):
        for c in range(rc[1] - reach, rc[1] + reach + 1):
            if not (0 <= r < areas.height and 0 <= c < areas.width):
                continue
            cx, cy = areas.centre(r, c)
            d = _dist(x, y, cx, cy)
            if (best is None or d < best[0]) and clear_ground(areas, cx, cy, cells):
                best = (d, cx, cy)
    return None if best is None else (best[1], best[2])


def _spread(sides):
    """The eighths of the compass that have candidates, the fullest first and
    then each time the one farthest round from those already taken."""
    left = sorted(sides, key=lambda k: (-len(sides[k]), k))
    order = [left.pop(0)] if left else []
    while left:
        nxt = max(left, key=lambda k: (min(min((k - o) % 8, (o - k) % 8) for o in order),
                                       len(sides[k]), -k))
        left.remove(nxt)
        order.append(nxt)
    return order


def start_pairs(entry, pois, areas, lo=1500.0, hi=3500.0, turret_gap=900.0,
                per_target=3, limit=16):
    """Where a contract can put the two sides: [{'player': [x, y], 'enemy':
    [x, y], 'walk': length, 'target': point id}]. The enemy stands at a site
    or a stock enemy start; the player on clear ground a walk of lo to hi
    away, out of reach of the map's turrets, from a different side each time."""
    turrets = [(o['x'], o['y']) for o in entry.get('objects', []) if o['kind'] == 'turret']
    targets = [p for p in pois if p.get('anchor') and (
        p['kind'] == 'site' or (p['kind'] == 'start' and not p.get('player')))]
    # the bigger places first: they are what a contract is about
    targets.sort(key=lambda p: (-(p.get('buildings', 0) + p.get('turrets', 0) + p.get('units', 0)), p['id']))
    per_map = []
    for t in targets:
        enemy = _clear_near(areas, t['anchor'][0], t['anchor'][1], ENEMY_CLEAR)
        if enemy is None:
            continue
        found = []
        for x, y, walk in start_candidates(areas, enemy, lo, hi):
            if any(_dist(x, y, tx, ty) < turret_gap for tx, ty in turrets):
                continue
            if not clear_ground(areas, x, y, PLAYER_CLEAR):
                continue
            found.append((x, y, walk))
        # one from each side of the target, then a second round, and so on
        sides = {}
        for x, y, walk in found:
            angle = math.atan2(y - enemy[1], x - enemy[0])
            sides.setdefault(int((angle + math.pi) / (math.pi / 4)) % 8, []).append((x, y, walk))
        picked = []
        for rank in range(per_target):
            for side in _spread(sides):
                if rank < len(sides[side]) and len(picked) < per_target:
                    mid = sorted(sides[side], key=lambda c: (c[2], c[0], c[1]))
                    picked.append(mid[(len(mid) // 2 + rank) % len(mid)])
        near = [(x, y, walk) for x, y, walk in start_candidates(areas, enemy, NPC_NEAR, NPC_FAR, step=2)
                if clear_ground(areas, x, y, ENEMY_CLEAR)
                and _dist(x, y, enemy[0], enemy[1]) >= NPC_GAP
                and not any(_dist(x, y, tx, ty) < turret_gap for tx, ty in turrets)]
        middle = (NPC_NEAR + NPC_FAR) / 2
        near.sort(key=lambda c: (abs(c[2] - middle), c[0], c[1]))
        group = []
        for x, y, walk in picked:
            # where bystanders stand: near the enemy, clear of the player
            npc = next(([nx, ny] for nx, ny, _w in near
                        if _dist(nx, ny, x, y) >= NPC_FROM_PLAYER), None)
            group.append({'player': [x, y], 'enemy': [enemy[0], enemy[1]], 'npc': npc,
                          'walk': walk, 'target': t['id']})
        per_map.append(group)
    # round robin over the targets, so a short list still covers several places
    out = []
    for rank in range(per_target):
        for group in per_map:
            if rank < len(group) and len(out) < limit:
                out.append(group[rank])
    return out


SPOT_CLEAR = 8          # cells of open ground each way round a civilian spot (341 units):
                        # they stand up to 128 from it and drive up to 200 from there
                        # (code/merccontract.cpp, the brains of merc/make_content.py)
SPOT_GAP = 600.0        # and spots are this far from each other


def civilian_spots(pois, areas, limit=10, turrets=(), turret_gap=900.0):
    """Quiet places for civilians: open ground beside the map's sites and nav
    markers, the bigger sites first, as [[x, y]]. Out of reach of the map's
    turrets ([(x, y)]), as the player's starts are: the lance walks up to
    these, and a turret does not ask who is unarmed."""
    places = [p for p in pois if p.get('anchor') and p['kind'] in ('site', 'nav')]
    places.sort(key=lambda p: (-(p.get('buildings', 0) + p.get('turrets', 0)), p['id']))
    out = []
    for p in places:
        spot = _clear_near(areas, p['anchor'][0], p['anchor'][1], SPOT_CLEAR)
        if spot is None or any(_dist(spot[0], spot[1], x, y) < SPOT_GAP for x, y in out):
            continue
        if any(_dist(spot[0], spot[1], tx, ty) < turret_gap for tx, ty in turrets):
            continue
        out.append([spot[0], spot[1]])
        if len(out) == limit:
            break
    return out


# Buildings a demolition job can name: kinds the stock missions themselves have
# the player destroy, so they are known to take damage and to be worth a
# marker. Pipes, dropships and turrets are left out: one is a detail, one too
# much to ask of a lance, one shoots back.
DEMOLITION_NAMES = (
    'Ammo Dump', 'Large Fuel Tank', 'Power Generator', 'Industrial Complex', 'Chemical Plant',
    'Medium Factory', 'Sensor Tower', 'Sensor Control', 'Headquarters', 'Bandit Headquarters',
    'HPG Station', 'Hangar', 'Air Traffic Control')


def demolition_targets(entry, limit=40):
    """The map's buildings a demolition job can name, as [[x, y, row, col,
    team, name]] in the catalogue's order. The contract picks one near the
    enemy of its start pair (code/merccontract.cpp, mercSettleJob)."""
    out = []
    for o in entry.get('objects', []):
        if o.get('kind') == 'building' and o.get('name') in DEMOLITION_NAMES:
            out.append([o['x'], o['y'], o['row'], o['col'], o.get('team', -1), o['name']])
            if len(out) == limit:
                break
    return out


def render_starts_fit(maps):
    """The file the mercenary mode reads (code/mercmode.cpp): per map, pairs
    of player start and enemy position, then where bystanders stand when the
    map has room for them; then the map's civilian spots and its demolition
    targets. maps: [(name, pairs, spots)] or [(name, pairs, spots, targets)]."""
    out = ['FITini', '',
           '// Where a mercenary contract can start the two sides on each map: player x, y,',
           '// enemy x, y, then (when there is room) x, y for a garrison or civilians.',
           '// Spots are quiet places beside the map\'s sites where civilians can be.',
           '// Targets are buildings a demolition job can name: x, y, row, col, team, name.',
           '// Generated by scripts/map_poi.py from the map survey; do not edit.', '']
    for name, pairs, spots, *rest in maps:
        if not pairs:
            continue
        targets = rest[0] if rest else []
        out += ['[%s]' % name, 'l NumStarts = %d' % len(pairs)]
        for i, p in enumerate(pairs):
            numbers = p['player'] + p['enemy'] + (p.get('npc') or [])
            out.append('st Start%d = "%s"' % (i, ','.join('%.1f' % v for v in numbers)))
        out.append('l NumSpots = %d' % len(spots))
        for i, (x, y) in enumerate(spots):
            out.append('st Spot%d = "%.1f,%.1f"' % (i, x, y))
        out.append('l NumTargets = %d' % len(targets))
        for i, (x, y, row, col, team, kind) in enumerate(targets):
            # to the engine's own precision: it finds the building by its position
            out.append('st Target%d = "%.6f,%.6f,%d,%d,%d,%s"' % (i, x, y, row, col, team, kind))
        out.append('')
    out += ['FITend', '']
    return '\n'.join(out)


#------------------------------------------------------------------- output
def survey(entry, log_text=None):
    pois = find_pois(entry)
    areas = parse_areas(log_text) if log_text else None
    if areas:
        anchor_pois(pois, areas)
        links = area_links(pois, areas)
    else:
        links = straight_links(pois)
    return {'name': entry['name'], 'side': entry.get('side'), 'areas': areas is not None,
            'pois': pois, 'links': links}


def render_markdown(results):
    out = ['# Points of interest', '',
           'Generated by `scripts/map_poi.py` from the map catalogue. A site is a group of',
           'buildings and turrets; "walkable" counts pairs of points joined on the ground',
           'without opening a gate (needs the area dump, `MC2_DUMP_AREAS`).', '',
           '| Map | Sites | Starts | Nav | Walkable pairs | Gated | Cut off |',
           '|---|---|---|---|---|---|---|']
    for r in results:
        kinds = {}
        for p in r['pois']:
            kinds[p['kind']] = kinds.get(p['kind'], 0) + 1
        reach = {}
        for k in r['links']:
            reach[k['reachable']] = reach.get(k['reachable'], 0) + 1
        cols = [str(reach.get(v, 0)) for v in ('open', 'gated', 'no')] if r['areas'] else ['?'] * 3
        out.append('| %s | %d | %d | %d | %s |' % (r['name'], kinds.get('site', 0), kinds.get('start', 0),
                                                 kinds.get('nav', 0), ' | '.join(cols)))
    for r in results:
        sites = [p for p in r['pois'] if p['kind'] == 'site']
        if not sites:
            continue
        out += ['', '## %s' % r['name'], '']
        for p in sorted(sites, key=lambda p: -(p['buildings'] + p['turrets']))[:12]:
            out.append('- %s: %s at (%.0f, %.0f), %d buildings, %d turrets, team %s' % (
                p['id'], p['label'], p['x'], p['y'], p['buildings'], p['turrets'], p['team']))
    out.append('')
    return '\n'.join(out)


def _read_log(logs, name):
    if not logs:
        return None
    path = os.path.join(logs, '%s.log' % name)
    if not os.path.exists(path):
        return None
    with open(path, encoding='latin-1') as f:
        return f.read()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--catalogue', required=True)
    ap.add_argument('--out')
    ap.add_argument('--logs')
    ap.add_argument('--maps', default='')
    ap.add_argument('--starts-fit', help='also write the start pairs of --maps (in that order) '
                    'for the mercenary mode, e.g. merc/data/campaign/mercstarts.txt')
    ap.add_argument('query', nargs='*', help='starts MAP X Y MIN MAX')
    args = ap.parse_args(argv)
    with open(args.catalogue) as f:
        entries = json.load(f)
    if args.query:
        if len(args.query) != 6 or args.query[0] != 'starts' or not args.logs:
            ap.error('query: --logs DIR starts MAP X Y MIN MAX')
        name = args.query[1]
        x, y, lo, hi = (float(v) for v in args.query[2:])
        areas = parse_areas(_read_log(args.logs, name) or '')
        if areas is None:
            print('map_poi: no area dump for %s in %s' % (name, args.logs), file=sys.stderr)
            return 1
        picks = start_candidates(areas, (x, y), lo, hi)
        for px, py, d in picks:
            print('%.0f %.0f  walk %.0f' % (px, py, d))
        print('%d candidates' % len(picks))
        return 0
    if args.starts_fit:
        if not args.logs or not args.maps:
            ap.error('--starts-fit needs --logs and --maps')
        by_name = {e['name'].lower(): e for e in entries}
        maps = []
        for name in args.maps.split():
            entry = by_name.get(name.lower())
            areas = parse_areas(_read_log(args.logs, name) or '')
            if entry is None or areas is None:
                print('map_poi: %s is not in the catalogue or has no area dump' % name, file=sys.stderr)
                return 1
            pois = find_pois(entry)
            anchor_pois(pois, areas)
            pairs = start_pairs(entry, pois, areas)
            spots = civilian_spots(pois, areas, turrets=[
                (o['x'], o['y']) for o in entry.get('objects', []) if o['kind'] == 'turret'])
            targets = demolition_targets(entry)
            print('%s: %d start pairs, %d civilian spots, %d demolition targets'
                  % (name, len(pairs), len(spots), len(targets)))
            maps.append((name.lower(), pairs, spots, targets))
        with open(args.starts_fit, 'w', newline='') as f:
            f.write(render_starts_fit(maps))
        return 0
    if not args.out:
        ap.error('--out is required')
    wanted = {m.lower() for m in args.maps.split()}
    results = [survey(e, _read_log(args.logs, e['name'])) for e in entries
               if not wanted or e['name'].lower() in wanted]
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out + '.json', 'w') as f:
        json.dump(results, f, indent=1)
    with open(args.out + '.md', 'w') as f:
        f.write(render_markdown(results))
    with_areas = sum(1 for r in results if r['areas'])
    print('map_poi: %d maps, %d points, %d maps with walkable areas' % (
        len(results), sum(len(r['pois']) for r in results), with_areas))
    return 0


if __name__ == '__main__':
    sys.exit(main())
