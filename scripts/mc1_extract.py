#!/usr/bin/env python3
"""Read a MechCommander 1 (Gold) mission out of the user's own copy of the
game, as JSON (planning/future-features/MC1-IMPORT.md).

usage: mc1_extract.py --game DIR --list
       mc1_extract.py --game DIR --mission mis0101 --out mis0101.json

  --game     the game folder (the one with SYSTEM.CFG and the .FST files)
  --list     the campaign's missions, in order, with map, size and parts
  --mission  a mission's name (its .fit in data\\missions)
  --out      where the extract goes (default: standard output)

The extract holds what a converter needs and nothing drawn: the mission's
units, pilots, objectives and drop zones; its map as a grid of vertices
(elevation level, ground class, overlay class, the movement cells MC1 lets
units enter), and the objects on it with world positions. MC1's grid is
MC2's (128 world units a vertex, origin at the map's centre, +x east, +y
north), so positions need no scaling.

Names of ground classes and objects come from the mission editor's tables
(teditor\\Tiles.csv, TedIds.csv) when the game folder has them; without
them the extract has the numbers only.

MC1's data is copyrighted: an extract holds its text (objective names) and
stays out of this repository, of CI and of any release.
"""
import argparse
import csv
import io
import json
import math
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mc1_formats import FormatError, Fst, normalize_name, read_packets  # noqa: E402

VERTEX = struct.Struct('<BBhhh')    # elevation, tile group, editor's, tile, overlay
OBJECT = struct.Struct('<hhhhhB')   # type, pixel x, pixel y, vertex, block, damage
DAT_HEADER = struct.Struct('<iii')  # height, width, unused
DAT_TILE_WORDS = 2                  # a .dat tile is two words; the first holds its cells
PASSABLE_SHIFT = 14                 # ... nine of them, from this bit up, every second bit
# ... the second its mines: two bits a side, 2 a laid mine field, 3 one that went off
MINE_SHIFTS = (('inner_sphere', 11), ('clan', 13))
MINE_LAID, MINE_SPENT = 2, 3
# how the scripts number a commander's units: FIRST_PART_ID + commander *
# PARTS_PER_COMMANDER + group * MATES_PER_GROUP + place in the group (the
# script library's VehicleID; 32 groups of 12 a commander)
FIRST_PART_ID, PARTS_PER_COMMANDER, MATES_PER_GROUP, MAX_COMMANDERS = 512, 384, 12, 8
NO_OVERLAY = 41                     # what the editor writes for "none"
SIXTY = math.radians(60.0)
CONTROL = {1: 'player', 2: 'ai', 3: 'net'}
KIND = {1: 'mech', 2: 'vehicle', 3: 'elemental'}
TEAM = {0: 'inner_sphere', 1: 'clan', 2: 'allied'}


class Game:
    """A game folder: loose files first, then every .fst in it."""

    def __init__(self, root):
        self.root = root
        self.index = {}
        self.unread = []        # another game's archives, or broken ones
        for entry in sorted(os.listdir(root)):     # not glob: a folder may be called "Game [Gold]"
            if not entry.lower().endswith('.fst'):
                continue
            try:
                fst = Fst(os.path.join(root, entry))
            except FormatError as e:
                self.unread.append(str(e))
                continue
            for name in fst.names():
                self.index.setdefault(name, fst)
        if not self.index and not os.path.isdir(os.path.join(root, 'data')):
            raise FormatError('%s: no MechCommander data here' % root)

    def has(self, name):
        name = normalize_name(name)
        return name in self.index or self._loose(name) is not None

    def _loose(self, name):
        """The loose file of that name, whatever its case on disk (the game
        is a Windows one: its folders mix TEDITOR, teditor and Tiles.csv)."""
        path = self.root
        for part in name.split('\\'):
            try:
                match = [e for e in os.listdir(path) if e.lower() == part]
            except OSError:
                return None
            if not match:
                return None
            path = os.path.join(path, match[0])
        return path if os.path.isfile(path) else None

    def read(self, name):
        name = normalize_name(name)
        loose = self._loose(name)
        if loose:
            with open(loose, 'rb') as f:
                return f.read()
        if name not in self.index:
            raise FormatError('%s is not in the game folder or its archives%s' % (
                name, ''.join('\n  not read: ' + why for why in self.unread)))
        return self.index[name].read(name)

    def text(self, name):
        return self.read(name).decode('latin-1')


def parse_fit(text):
    """{block: {key: value}} from FIT text. Values are int, float, bool,
    str or a list of those; a key's trailing comment is kept under
    (key, 'comment'), since MC1's mission files name their units there."""
    blocks = {}
    block = None
    for raw in text.splitlines():
        line, comment = raw, ''
        cut = _comment_start(raw)
        if cut >= 0:
            line, comment = raw[:cut], raw[cut + 2:].strip()
        line = line.strip()
        if line.startswith('[') and line.endswith(']'):
            block = blocks.setdefault(line[1:-1].strip(), {})
            continue
        m = re.match(r'(\w+)(\[\d+\])?\s+(\w+)\s*=\s*(.*)$', line)
        if not m or block is None:
            continue
        kind, array, key, value = m.group(1).lower(), m.group(2), m.group(3), m.group(4).strip()
        if array:
            block[key] = [_fit_value(kind, v.strip()) for v in value.split(',') if v.strip()]
        else:
            block[key] = _fit_value(kind, value)
        if comment:
            block[(key, 'comment')] = comment
    return blocks


def _comment_start(line):
    quoted = False
    for i, ch in enumerate(line):
        if ch == '"':
            quoted = not quoted
        elif ch == '/' and not quoted and line[i:i + 2] == '//':
            return i
    return -1


def _fit_value(kind, value):
    if kind == 'st':
        return value.strip('"')
    if kind == 'b':
        return value.lower() in ('true', '1')
    try:
        if kind == 'f':
            return float(value)
        return int(value, 16) if value.lower().startswith(('0x', '-0x')) else int(value)
    except ValueError:
        return value


def load_tiles(game):
    """{tile or overlay id: its class} from the editor's table. A tile may
    blend two classes: the first names the corner the vertex is on, which is
    all a per-vertex grid can hold."""
    if not game.has('teditor\\tiles.csv'):
        return {}
    out = {}
    for row in csv.reader(io.StringIO(game.text('teditor\\tiles.csv'))):
        if len(row) < 4 or not row[1].strip().isdigit() or row[0].lower() == 'null':
            continue
        out[int(row[1])] = row[2].strip().lower()
    return out


def load_object_names(game):
    """{object type: {name, category, facing, kind}} from the editor's table."""
    if not game.has('teditor\\tedids.csv'):
        return {}
    out = {}
    rows = list(csv.reader(io.StringIO(game.text('teditor\\tedids.csv'))))
    for row in rows[1:]:
        if len(row) < 10 or not row[1].strip().isdigit():
            continue
        out.setdefault(int(row[1]), {'name': row[3].strip(), 'category': row[4].strip(),
                                     'facing': row[5].strip(), 'kind': row[9].strip()})
    return out


def terrain_header(game, name):
    """A map's [TerrainData], and its vertices a block side and blocks a side."""
    head = parse_fit(game.text('data\\terrain\\%s.fit' % name)).get('TerrainData', {})
    try:
        return head, int(head['VerticesBlockSide']), int(head['BlocksMapSide'])
    except (KeyError, ValueError):
        raise FormatError('%s.fit: no map size in its [TerrainData]' % name) from None


def read_terrain(game, name, tiles=None):
    """A map: its header numbers and, per vertex, rows north to south, the
    elevation level, tile and overlay (and their classes, given `tiles`)."""
    head, block_side, blocks = terrain_header(game, name)
    side = block_side * blocks
    packets = read_packets(game.read('data\\terrain\\%s.elv' % name))
    if blocks <= 0 or len(packets) < blocks * blocks:
        raise FormatError('%s.elv: %d blocks, the header says %d a side' % (name, len(packets), blocks))
    level = [[0] * side for _ in range(side)]
    tile = [[-1] * side for _ in range(side)]
    overlay = [[-1] * side for _ in range(side)]
    for b in range(blocks * blocks):
        p = packets[b]
        if p is None or len(p) < block_side * block_side * VERTEX.size:
            raise FormatError('%s.elv: block %d is short' % (name, b))
        r0, c0 = (b // blocks) * block_side, (b % blocks) * block_side
        for v in range(block_side * block_side):
            e, _, _, t, o = VERTEX.unpack_from(p, v * VERTEX.size)
            r, c = r0 + v // block_side, c0 + v % block_side
            level[r][c], tile[r][c] = e, t
            overlay[r][c] = -1 if o == NO_OVERLAY else o
    out = {
        'name': name, 'side': side, 'block_side': block_side, 'blocks': blocks,
        'units_per_vertex': float(head.get('MetersPerVertex', 128.0)),
        'units_per_level': float(head.get('MetersPerElevLevel', 22.0)),
        'level': level, 'tile': tile, 'overlay': overlay,
    }
    if game.has('data\\terrain\\%s.dat' % name):
        out['passable'] = read_passable(game.read('data\\terrain\\%s.dat' % name), side, name)
        out['mines'] = read_mines(game.read('data\\terrain\\%s.dat' % name), side, name)
    if tiles:
        out['ground'] = [[tiles.get(t, '') for t in row] for row in tile]
        out['cover'] = [[tiles.get(o, '') for o in row] for row in overlay]
    return out


def read_passable(data, side, name):
    """Per tile (the quad south-east of each vertex), which of its 3 x 3
    movement cells MC1 lets units enter: nine bits, cell 0 lowest. MC1's
    screen shows a diamond of the square map, and marks the corners outside
    it impassable."""
    if len(data) < DAT_HEADER.size:
        raise FormatError('%s.dat: too short' % name)
    height, width, _ = DAT_HEADER.unpack_from(data, 0)
    row = struct.Struct('<%dI' % (DAT_TILE_WORDS * side))
    if height != side or width != side or len(data) < DAT_HEADER.size + row.size * side:
        raise FormatError('%s.dat: %d x %d tiles, the map is %d a side' % (name, width, height, side))
    rows = []
    for r in range(side):
        cells = row.unpack_from(data, DAT_HEADER.size + row.size * r)[0::DAT_TILE_WORDS]
        rows.append([sum(((c >> (PASSABLE_SHIFT + 2 * k)) & 1) << k for k in range(9)) for c in cells])
    return rows


def read_mines(data, side, name):
    """The mined tiles of a map, by the side that laid them: [row, col] of
    each tile (the quad south-east of that vertex) with a mine field laid,
    and under 'spent' those whose mine went off. A side's mines hurt the
    other side's units: on five of the tile's nine cells, its corners and
    its middle. A map with none gives empty lists."""
    if len(data) < DAT_HEADER.size:
        raise FormatError('%s.dat: too short' % name)
    height, width, _ = DAT_HEADER.unpack_from(data, 0)
    row = struct.Struct('<%dI' % (DAT_TILE_WORDS * side))
    if height != side or width != side or len(data) < DAT_HEADER.size + row.size * side:
        raise FormatError('%s.dat: %d x %d tiles, the map is %d a side' % (name, width, height, side))
    out = {who: [] for who, _ in MINE_SHIFTS}
    out['spent'] = []
    for r in range(side):
        for c, word in enumerate(row.unpack_from(data, DAT_HEADER.size + row.size * r)[1::DAT_TILE_WORDS]):
            for who, shift in MINE_SHIFTS:
                state = (word >> shift) & 3
                if state == MINE_LAID:
                    out[who].append([r, c])
                elif state == MINE_SPENT and [r, c] not in out['spent']:
                    out['spent'].append([r, c])
    return out


def vertex_world(terrain, block, vertex):
    """World x, y of a block's vertex."""
    bs, n, wu = terrain['block_side'], terrain['blocks'], terrain['units_per_vertex']
    half = terrain['side'] * wu / 2.0
    col = (block % n) * bs + vertex % bs
    row = (block // n) * bs + vertex // bs
    return col * wu - half, half - row * wu


def place(terrain, block, vertex, px, py):
    """World x, y of an object stored as a vertex and a pixel offset on
    MC1's screen, which looks along the map's diagonal: across the screen
    is north-east on the ground, down it south-east."""
    x, y = vertex_world(terrain, block, vertex)
    dist = math.hypot(px, py)
    if dist == 0.0:
        return x, y
    angle = math.radians(90.0) if py == 0 else math.atan(px / py)
    axis = SIXTY - angle
    along = math.sin(axis) * dist / math.sin(SIXTY)
    return x + math.cos(SIXTY) * along + math.cos(axis) * dist, y - along


def read_objects(game, terrain, names=None):
    """The map's trees, buildings and props, with world positions."""
    data = game.read('data\\terrain\\%s.obj' % terrain['name'])
    out = []
    for packet in read_packets(data):
        if not packet:
            continue
        if len(packet) % OBJECT.size:
            raise FormatError('%s.obj: a block of %d bytes is not whole objects' % (terrain['name'], len(packet)))
        for i in range(0, len(packet), OBJECT.size):
            kind, px, py, vertex, block, damage = OBJECT.unpack_from(packet, i)
            if block < 0 or block >= terrain['blocks'] ** 2 or vertex < 0 or vertex >= terrain['block_side'] ** 2:
                raise FormatError('%s.obj: object at block %d vertex %d is off the map'
                                  % (terrain['name'], block, vertex))
            x, y = place(terrain, block, vertex, px, py)
            # block and vertex are how MC1's scripts name a map object
            # (getTerrainObjectPartId(block, vertex))
            rec = {'type': kind, 'x': round(x, 1), 'y': round(y, 1), 'block': block, 'vertex': vertex,
                   'destroyed': bool(damage & 0x0f), 'side': damage >> 4}
            if names and kind in names:
                rec.update(names[kind])
            out.append(rec)
    return out


def read_mission(game, name):
    """A mission's .fit as units, pilots, objectives and drop zones."""
    fit = parse_fit(game.text('data\\missions\\%s.fit' % name))
    warriors = {}
    for i in range(1, int(fit.get('Warriors', {}).get('NumWarriors', 0)) + 1):
        w = fit.get('Warrior%d' % i, {})
        warriors[i] = {'profile': w.get('Profile', ''), 'brain': w.get('Brain', '')}
    parts = []
    for i in range(1, int(fit.get('Parts', {}).get('NumParts', 0)) + 1):
        p = fit.get('Part%d' % i)
        if p is None:
            raise FormatError('%s.fit: no [Part%d], of the %d it counts' % (name, i, fit['Parts']['NumParts']))
        pilot = warriors.get(int(p.get('Pilot', 0)), {})

        def named(table, key, alt=None):
            value = p.get(key, p.get(alt))
            if value not in table:
                raise FormatError('%s.fit: [Part%d] has %s = %r, which this tool does not know' % (name, i, key, value))
            return table[value]
        parts.append({
            'part': i,
            'object': int(p.get('ObjectNumber', 0)),
            'profile': p.get('ObjectProfile', ''),
            'note': p.get(('ObjectProfile', 'comment'), ''),
            'control': named(CONTROL, 'ControlType'),
            'kind': named(KIND, 'ControlDataType'),
            'team': named(TEAM, 'TeamID', 'TeamId'),
            'commander': int(p.get('CommanderID', p.get('CommanderId', 0))),
            'x': float(p.get('PositionX', 0.0)), 'y': float(p.get('PositionY', 0.0)),
            'rotation': float(p.get('Rotation', 0.0)),
            'active': bool(p.get('Active', 1)), 'exists': bool(p.get('Exists', 1)),
            'pilot': pilot.get('profile', ''), 'brain': pilot.get('brain', ''),
        })
    # a commander's groups (the scripts' ClanStar(n), lances)
    by_part = {p['part']: p for p in parts}
    for commander in range(MAX_COMMANDERS):
        group = 0
        while 'Commander%dGroup:%d' % (commander, group) in fit:
            mates = fit['Commander%dGroup:%d' % (commander, group)].get('Mates', [])
            for place, mate in enumerate(mates if isinstance(mates, list) else [mates]):
                if mate in by_part:
                    by_part[mate].update(group=group, part_id=FIRST_PART_ID + commander * PARTS_PER_COMMANDER
                                         + group * MATES_PER_GROUP + place)
            group += 1
    objectives = []
    for i in range(int(fit.get('Objectives', {}).get('NumObjectives', 0))):
        o = fit.get('Objective%d' % i, {})
        objectives.append({'name': o.get('Name', ''), 'primary': int(o.get('Type', 0)) == 0,
                           'time': float(o.get('TimeLeft', -1.0)), 'points': int(o.get('Points', 0))})
    camp = fit.get('Campaign', {})
    drops = []
    for i in range(int(camp.get('NumDropZones', 0))):
        d = fit.get('DropZone%d' % i, {})
        x, y = float(d.get('PositionX', 0.0)), float(d.get('PositionY', 0.0))
        slots = [{'x': x + float(d.get('OffsetX%d' % s, 0.0)), 'y': y + float(d.get('OffsetY%d' % s, 0.0)),
                  'rotation': float(d.get('Rotation%d' % s, 0.0))}
                 for s in range(int(d.get('NumSlots', 4))) if 'OffsetX%d' % s in d]
        drops.append({'x': x, 'y': y, 'slots': slots})
    return {
        'name': name,
        'terrain': fit.get('TerrainSystem', {}).get('TerrainFileName', '').lower(),
        'script': fit.get('Script', {}).get('ScenarioScript', '').lower(),
        'briefing': camp.get('BriefingFile', '').lower(),
        'max_tonnage': camp.get('MaxTonnage'),
        'tune': fit.get('Music', {}).get('scenarioTuneNum'),
        'parts': parts, 'objectives': objectives, 'drop_zones': drops,
    }


def campaign_missions(game, master='mechcmdr1'):
    """The campaign's missions in order, up to its LastScenario."""
    fit = parse_fit(game.text('data\\missions\\%s.fit' % master)).get('Scenarios', {})
    last = int(fit.get('LastScenario', int(fit.get('numScenarios', 0)) - 1))
    return [fit['Scenario%d' % i].lower() for i in range(last + 1) if 'Scenario%d' % i in fit]


def briefing_text(text):
    """A briefing file as plain lines: its layout codes (%fm font, %fc4
    colour, %c centre, %t9 tab, %n end of line) taken out."""
    text = re.sub(r'%f[a-z]\d*|%t\d+|%c', '', text.replace('\r', ''))
    lines = [re.sub(r'[ \t]+', ' ', ln).strip() for ln in text.replace('%n', '').split('\n')]
    return '\n'.join(lines).strip()


def extract(game, name):
    mission = read_mission(game, name)
    terrain = read_terrain(game, mission['terrain'], load_tiles(game))
    mission['map'] = terrain
    mission['objects'] = read_objects(game, terrain, load_object_names(game))
    brief = 'data\\missions\\' + mission['briefing']
    mission['briefing_text'] = briefing_text(game.text(brief)) if mission['briefing'] and game.has(brief) else ''
    return mission


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--game', required=True)
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--mission')
    ap.add_argument('--out')
    args = ap.parse_args(argv)
    try:
        game = Game(args.game)
        for why in game.unread:     # what it held (the editor's tables, a briefing) is left out
            print('mc1_extract: not read: %s' % why, file=sys.stderr)
        if args.list:
            for master in ('mechcmdr1', 'xmechcmdr1'):
                if not game.has('data\\missions\\%s.fit' % master):
                    continue
                for name in campaign_missions(game, master):
                    m = read_mission(game, name)
                    _, block_side, blocks = terrain_header(game, m['terrain'])
                    print('%-10s %-8s map %-8s %3d vertices  %2d parts  %d objectives'
                          % (master, name, m['terrain'], block_side * blocks, len(m['parts']), len(m['objectives'])))
            return 0
        if not args.mission:
            ap.error('--mission or --list')
        text = json.dumps(extract(game, args.mission.lower()), separators=(',', ':'))
    except (ValueError, OSError, KeyError) as e:     # FormatError is a ValueError
        print('mc1_extract: %s' % e, file=sys.stderr)
        return 1
    if args.out:
        with open(args.out, 'w', encoding='utf-8') as f:
            f.write(text)
    else:
        print(text)
    return 0


if __name__ == '__main__':
    sys.exit(main())
