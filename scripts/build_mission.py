#!/usr/bin/env python3
"""Build a playable mission from a spec (stage 5 of the campaign pipeline).

A spec is a TOML file (campaigns/<campaign>/<mission>.toml; example
campaigns/testbed/tb_01.toml):

  [mission]   id, name, map (the stock mission whose map is reused),
              briefing, summary, drop_weight, resource_points, lighting
              (optional: a stock mission whose light, sky and weather the
              map takes, e.g. "mc2_19" for night), neutral
              ([{building, near}, ...]: those buildings start on no side,
              so a reused map's own Turret Control leaves its turrets
              silent until someone captures it)
  [[unit]]    side ("player" | "enemy"), unit (a stock unit, e.g.
              "Hunchback"), at (a start of the map in the catalogue, or
              [x, y]), pilot (player) or skill ("green" | "regular" |
              "veteran" | "elite"), group, brain ("guard" | "wave" |
              "convoy" | "idle" (no orders: a train's car); players: their
              own orders), release + target (wave:
              the objective that releases it and the objective whose area
              it marches on), route (convoy: [[x, y], ...], driven once,
              ignoring contacts; release optional), withdraw + exit (any
              enemy: when that objective succeeds, it walks to exit and
              withdraws, counting as fled once out of the player's view),
              duds (guard, wave: from when that objective succeeds its
              ammunition is sabotaged and it never fires), rotation, variant
              (VariantNumber), paint ("player" | "enemy" | [base,
              highlight1, highlight2]); a group's units share one brain,
              so the same route, exit, release, withdraw and duds
  [[objective]] id, title, description, kind ("reach" | "destroy_building"
              | "capture_building" | "destroy_units" | "capture_units" |
              "drive_off" | "protect"), area + radius (reach), building +
              near (destroy_building, capture_building, protect: the
              building of that name nearest the point; a captured Gate
              Control opens its gates for the player), approach (a
              passable point to walk to first; default the nearest start), units (destroy_units, capture_units, drive_off
              (destroyed or fled), protect: a group), until (protect: it
              succeeds when that objective does, and fails if what it
              protects is destroyed first; for a group, only when all of
              it is), deadline (seconds: the objective fails once the
              mission has run that long), after (shown once that objective
              succeeds), secondary, marker, reward, message, radio (a movie
              for the comms window), defect ([{building, near}, ...]: on
              success those buildings change to the player's side; a Gate
              Control's gates then open for the player)
  [[cutscene]] when ("start": as the mission begins; "win" | "lose": as
              it is won or lost (the engine's ending is held until the cut
              is over; a loss of every player unit or a time limit cannot be
              held); "contact": as the lance first sees an enemy near, with
              units (an enemy group, default any) and within (metres,
              default 250); or an objective id: when that objective
              succeeds), voice (optional: a wav in data/sound, played as it
              starts), and one shot: fly_in ({over, seconds, orbit, altitude, tilt}: the
              camera starts over an objective or [x, y], that far out (the
              engine caps it for the tilt), at that tilt (default the view's)
              and turned orbit degrees round, and glides to the view the cut
              started from) or look ({at, seconds, orbit, altitude, tilt}:
              the camera circles the objective or [x, y] by orbit degrees) or
              staged ({keys = [{t, at, h, tilt, yaw, dist, fov}, ...],
              seconds}: a staged shot, as direct.py's boards film them, on
              the cinematic camera, which may sit near the ground and look
              up (tilt below 0): straight lines between keys at t seconds
              (the first at 0), each looking at an objective or [x, y], h
              metres above the ground, from dist away; fov default the
              view's; seconds default the last key's t). Or shots = [{look
              = ...}, {staged = ...}, ...]: several shots back to back, a
              hard cut between them (a fly-in only last); vr_join ("cut",
              the default, or "fade"): how the headset joins them.
              A staged shot may follow a subject:
              on = a unit's or placed [[building]]'s id, "lance" (the
              living player unit nearest front) or, in a contact cut,
              "contact" (the enemy seen); front = the same, an objective or
              [x, y]: the keys are then in the subject's own frame: at is
              [right, forward] of it (default its middle) with forward
              towards front, and yaw 0 the camera on that side. ease = true: one eased move from the first key
              to the last. Beside a shot's kind: voice (its own line), lift
              ({building, from, to, effect}: a placed building rises over
              the shot, off the ground and gathering speed, effect
              (effects.csv, default the VTOL dust, -1 none) at its foot)
              and aboard = true (the player's units not drawn to the cut's
              end). action = "held": the battle stands still for the cut
              (the default of a contact cut, which would otherwise take the
              player's hands off a fight), or "live" (every other cut's
              default). vr_fade: the headset's fades to and from black, in
              seconds (0.2 in a held cut, 1 otherwise). after: a wav played
              as the player gets the battle back. end = "black" on a win or lose cut: it fades out and
              the mission ends there, the view not given back.
              One cut plays at a time; the view is given back exactly after
              it; Escape skips it; in VR each shot is a held pose, faded in
              from black and out to it
              (planning/future-features/INGAME-CUTSCENES.md)
  [[train]]   cars (an enemy group of ground vehicles: its units, in the
              spec's order, are the train, the engine first; give them
              brain = "idle"), track ([[x, y], ...]: the line it runs
              along, towards the last point), spacing (between cars, world
              units, default 60), speed (metres a second, default 0),
              acceleration (metres a second squared, default 0: at once),
              start (optional: the engine's distance along the track;
              default the place nearest its own position), depart
              (optional, seconds: it stands until the mission has run that
              long, and the mission script then sets its speed),
              ram_damage (optional: what a mech or vehicle of 20 tons or
              more takes when the moving train runs into it, the train
              stopping dead and starting again; default 0: the train
              passes through units; a ramming train with no acceleration
              gets 5)
              (planning/future-features/TRAINS.md)
  [purchase]  mechs, pilots

Positions come from the map catalogue (campaigns/maps.json,
scripts/map_catalogue.py), so units stand on known-passable ground and
objectives name buildings and units by the exact positions the engine
matches. Unit object numbers and profiles are looked up from how the stock
missions use each unit. Brains come from templates; an autoplay brain
(<id>_autoplay) that plays the primary objectives is written too, and
--autoplay puts it on the player's units for a headless test run.

A [[building]] adds a building the map does not have (a DropShip at a
landing zone) to the mission's copy of the map.

Writes, laid out as a game directory: data/missions/<id>.fit, <id>.pak (the
map's, with any [[building]] added), <id>.abl, purchase_<id>.fit, warriors/<id>_*.abl. Then runs
scripts/validate_campaign.py on the result: the exit status is its.

usage: scripts/build_mission.py --spec FILE --src-data DIR --catalogue maps.json
           --out DIR [--autoplay]
"""

import argparse
import json
import math
import os
import re
import shutil
import sys

try:
    import tomllib
except ImportError:          # Python < 3.11
    tomllib = None

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pakfile  # noqa: E402
import validate_campaign as vc  # noqa: E402

SKILLS = {'green': 'PMWGreen', 'regular': 'PMWRegular', 'veteran': 'PMWVeteran', 'elite': 'PMWElite'}
# ObjectProfile by side and control data type (1 mech, 2 vehicle), as every
# stock mission sets it
PROFILES = {('player', 1): 'PM207300', ('enemy', 1): 'PM101100',
            ('player', 2): 'pv20600', ('enemy', 2): 'pv20500'}
COLORS = {'player': (-16711936, -16760832, -16760832),
          ('enemy', 1): (-16760704, -79310, -79310),
          ('enemy', 2): (-1944008, -2968202, -10342144)}
MAP_BLOCKS = ('Cameras', 'Water', 'Terrain', 'Weather', 'TheSky', 'ColorMap')
KINDS = ('reach', 'destroy_building', 'capture_building', 'destroy_units', 'capture_units', 'drive_off',
         'protect')
# kinds that name one building, and its condition (condition_species_type)
BUILDING_KINDS = {'destroy_building': (4, 'DestroySpecificStructure'),
                  'capture_building': (15, 'CaptureSpecificStructure')}
# kinds that name a group of enemy units, and the condition each unit gets
# (condition_species_type in code/objective.h)
GROUP_KINDS = {'destroy_units': (3, 'DestroySpecificEnemyUnit'),
               'capture_units': (14, 'CaptureSpecificUnit'),
               'drive_off': (13, 'DeadOrFledSpecificEnemyUnit')}
# part ids of movers (GameObjectManager::calcPartId, code/unitdesg.h)
BRAINS = ('guard', 'wave', 'convoy', 'idle')
MAX_TRAINS, MAX_TRAIN_CARS, MAX_TRACK_POINTS = 16, 32, 1024     # code/train_fit.h
MAX_RAM_DAMAGE = 10000                                          # code/train_track.h
VEHICLE_CONTROL = 2      # a part's ControlDataType: a ground vehicle
# states one fsm may have: MAX_STATE_HANDLES_PER_MODULE is 10 and handle 0 is
# never used (mclib/ablenv.h, ablrtn.cpp; its error message says 19)
MAX_FSM_STATES = 9
AUTOPLAY_FIXED_STATES = 3     # noWeapons, attack, done
MAX_PATROL_POINTS = 60      # corebrain.abx
MIN_MOVER_PART_ID, MAX_MOVERGROUPS, MAX_MOVERGROUP_COUNT_START = 512, 16, 12
# ids become ABL module, fsm and file names
IDENT = re.compile(r'^[A-Za-z_][A-Za-z0-9_]*$')
# stock pilots for player units that name none, so no two share one
PLAYER_PILOTS = ('pmwflash', 'pmwhacksaw', 'pmwchopper', 'pmwdagger', 'pmwcreep', 'pmwhammer',
                 'pmwjinx', 'pmwlongshot', 'pmwpsycho', 'pmwshadow', 'pmwcobra', 'pmwpalerider',
                 'pmwtwitch', 'pmwworm', 'pmwmeat')
# how far from a building its approach point may be before the spec must
# name one: an attack order does not close in (MechWarrior::coreAttack)
MAX_APPROACH = 400.0


class SpecError(Exception):
    pass


#---------------------------------------------------------------- inputs
def load_spec(text):
    if tomllib is None:
        raise SpecError('needs Python 3.11 or later (tomllib)')
    try:
        return tomllib.loads(text)
    except tomllib.TOMLDecodeError as e:
        raise SpecError('spec is not valid TOML: %s' % e)


def unit_table(data):
    """Every unit the stock missions use: CSV name (lower case) ->
    (name, object number, control data type)."""
    table = {}
    for name in vc.all_missions(data):
        fit = vc.parse_fit(data.read('missions/%s.fit' % name), name)
        p = 1
        while fit.has_block('Part%d' % p):
            b = 'Part%d' % p
            unit = fit.get(b, 'CSVFile')
            obj, ctl = vc._int(fit.get(b, 'ObjectNumber')), vc._int(fit.get(b, 'ControlDataType'))
            if unit and obj is not None and ctl in (1, 2):
                table.setdefault(unit.lower(), (unit, obj, ctl))
            p += 1
    return table


VEHICLE_CLASS = 3    # GROUNDVEHICLE_TYPE (code/dobjtype.h)


def addon_units(text):
    """The vehicle types of a mod's data/objects/movobj_add.fit (code/movobj.h),
    as unit_table's entries: the type's file name is the unit's name."""
    table = {}
    fit = vc.parse_fit(text, 'movobj_add.fit')
    for block in fit.blocks:
        name = fit.get(block, 'CSVname')
        if block.isdigit() and name and vc._int(fit.get(block, 'ObjectTypeNum')) == VEHICLE_CLASS:
            table[name.lower()] = (name, int(block), VEHICLE_CONTROL)
    return table


MOD_HELP = ("a mod folder (mods/trains) whose data/objects/movobj_add.fit lists vehicle types the "
            "missions' units may name; the game must run with that mod (-mod or MC2_MOD_DEPS)")


def all_units(data, mods=()):
    """unit_table and, over it, the add-on tables of these mod folders
    (--mod): the units a spec may name."""
    units = unit_table(data)
    for mod in mods:
        table = os.path.join(mod, 'data', 'objects', 'movobj_add.fit')
        try:
            with open(table, encoding='latin-1') as f:
                units.update(addon_units(f.read()))
        except OSError as e:
            raise SpecError('--mod %s: %s' % (mod, e))
    return units


def _blocks(text):
    """[(name, [lines])] of a FIT text, in order; lines before the first
    block under the name None; the file's FITini and FITend left out (stock
    has "FitEnd" too)."""
    out, name, lines = [], None, []
    for line in text.replace('\r', '').split('\n'):
        if line.strip().lower() in ('fitini', 'fitend'):
            continue
        if line.startswith('['):
            out.append((name, lines))
            name, lines = line.strip()[1:-1], []
        else:
            lines.append(line)
    out.append((name, lines))
    return out


def map_blocks(text):
    """The map's own blocks of a stock mission file, as written."""
    out = []
    for name, lines in _blocks(text):
        if name in MAP_BLOCKS or (name and name.startswith('Forest') and name[6:].isdigit()):
            out += ['[%s]' % name] + lines
    return '\n'.join(out).strip() + '\n'


# [Cameras] keys that are the light, not the camera: taken whole from the
# mission a spec's `lighting` names (night is a low sun: LightDirPitch)
LIGHT_KEY = re.compile(r'^(light(red|green|blue|dirpitch|diryaw)|ambient|terrainshadow|daylight|dayambient|'
                       r'sunset|night|daytonighttime|fog)')


def _key(line):
    """A FIT line's key, lower case (the engine ignores case), or None."""
    m = vc.LINE.match(line)
    return m.group(3).lower() if m else None


def relight(map_text, light_text):
    """The map's blocks with another mission's light: its [Cameras] light
    and fog keys, its [TheSky] and its [Weather]; the map keeps its camera
    start, zoom limits and terrain."""
    light = dict(_blocks(light_text))
    lkeys = {_key(l): l for l in light.get('Cameras', []) if LIGHT_KEY.match(_key(l) or '')}
    out, seen = [], set()
    for name, lines in _blocks(map_text):
        seen.add(name)
        if name in ('TheSky', 'Weather') and name in light:
            lines = light[name]
        elif name == 'Cameras':
            have = {_key(l) for l in lines}
            lines = [lkeys.get(_key(l), l) for l in lines]
            # light keys the map has none of (four stock maps lack the
            # terrain shadow colour), after its last key
            end = max([i + 1 for i, l in enumerate(lines) if l.strip()] or [0])
            lines[end:end] = [v for k, v in lkeys.items() if k not in have]
        if name is not None:
            out.append('[%s]' % name)
        out.extend(lines)
    for name in ('TheSky', 'Weather'):
        if name in light and name not in seen:
            out += ['[%s]' % name] + light[name]
    return '\n'.join(out).rstrip('\n') + '\n'


def stock_components(data, mechs):
    """The component list of the first stock purchase file that sells all
    of mechs: a mech is only on sale when every component of its loadout
    is listed (finding 6 in campaigns/testbed/README.md)."""
    want = {m.lower() for m in mechs}
    for name in data.names('missions', '.fit'):
        if not name.startswith('purchase'):
            continue
        fit = vc.parse_fit(data.read('missions/%s.fit' % name), name)
        sold = {v.lower() for k, v in fit.blocks.get('Mechs', {}).items() if k.startswith('mech')}
        if want <= sold:
            comps = fit.blocks.get('Components', {})
            return name, [comps[k] for k in sorted((k for k in comps if k.startswith('component')),
                                                   key=lambda k: int(k[9:]))]
    raise SpecError('no stock purchase file sells all of %s' % ', '.join(sorted(want)))


def _csv_rows(text):
    return [line.split(',') for line in text.replace('\r', '').split('\n')]


def mechlab_components(data):
    """Ids of the components the store and MechLab know: compbas.csv rows
    with an icon (column 24); the engine, actuators and ammo have none and
    LogisticsComponent::init drops them."""
    text = data.read('objects/compbas.csv')
    ids = set()
    for row in _csv_rows(text or '')[1:]:
        if len(row) > 23 and row[0].strip().isdigit():
            icon = row[23].strip().strip('"')
            if icon and icon[0] != '0':
                ids.add(int(row[0]))
    return ids


def loadout_components(data, mech, known):
    """The MechLab components of a mech's first variant (rows 26 to 96 of
    objects/<mech>.csv, column 5, as LogisticsVariant reads them)."""
    text = data.read('objects/%s.csv' % mech.lower())
    if text is None:
        if known:     # a tree with compbas.csv has every mech's CSV
            raise SpecError('no objects/%s.csv: the store could not sell it' % mech.lower())
        return []
    out = []
    for row in _csv_rows(text)[25:96]:
        try:
            cid = int(row[4].strip())
        except (IndexError, ValueError):
            continue
        if cid in known and cid not in out:
            out.append(cid)
    return out


#---------------------------------------------------------------- resolving
def _ident(value, what):
    if not isinstance(value, str) or not IDENT.match(value):
        raise SpecError('%s %r: use letters, digits and _ only (it names ABL scripts)' % (what, value))
    return value


def _number(table, key, default, what):
    value = table.get(key, default)
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise SpecError('%s: %s must be a number' % (what, key))
    return value


def _point(value, what):
    if not (isinstance(value, list) and len(value) == 2 and all(isinstance(v, (int, float)) for v in value)):
        raise SpecError('%s must be [x, y]' % what)
    return float(value[0]), float(value[1])


def _building(entry, o, where, mapname):
    """The building of that name nearest o's near point, as objectives name it."""
    nx, ny = _point(o.get('near'), '%s: near' % where)
    named = [b for b in entry['objects'] if b['kind'] == 'building'
             and b['name'].lower() == str(o.get('building', '')).lower()]
    if not named:
        raise SpecError('%s: map %s has no building named %s' % (where, mapname, o.get('building')))
    b = min(named, key=lambda b: (b['x'] - nx) ** 2 + (b['y'] - ny) ** 2)
    return {'x': b['x'], 'y': b['y'], 'row': b['row'], 'col': b['col'], 'part_id': b.get('id'),
            'team': b['team'] if b['team'] >= 0 else 1, 'building': b['name']}


def _owned_buildings(entry, items, where, mapname):
    """[{building, near}, ...] (defect, neutral) as buildings with part ids,
    which the mission script changes sides with objectChangeSides."""
    out = []
    for k, item in enumerate(items or []):
        if not isinstance(item, dict):
            raise SpecError('%s = [{building = "...", near = [x, y]}, ...]' % where)
        b = _building(entry, item, '%s %d' % (where, k + 1), mapname)
        if b['part_id'] is None:
            raise SpecError('%s %d: the catalogue has no part id for the %s (rebuild it)'
                            % (where, k + 1, b['building']))
        out.append(b)
    return out


def _group(parts, o, where):
    group = [p for p in parts if p['group'] == o.get('units') and p['side'] == 'enemy']
    if not group:
        raise SpecError('%s: no enemy units in group %s' % (where, o.get('units')))
    return group


def _centre(group):
    return (sum(p['x'] for p in group) / len(group), sum(p['y'] for p in group) / len(group))


def team_groups(parts):
    """The [CommanderNGroup:G] blocks: (commander, group, [part numbers from
    1]), the player's units first, then each enemy group, 12 to a block."""
    blocks = []
    player = [n for n, p in enumerate(parts, 1) if p['side'] == 'player']
    for g in range(0, len(player), MAX_MOVERGROUP_COUNT_START):
        blocks.append((0, g // MAX_MOVERGROUP_COUNT_START, player[g:g + MAX_MOVERGROUP_COUNT_START]))
    groups = []
    for n, p in enumerate(parts, 1):
        if p['side'] == 'enemy':
            for grp in groups:
                if grp[0] == p['group'] and len(grp[1]) < MAX_MOVERGROUP_COUNT_START:
                    grp[1].append(n)
                    break
            else:
                groups.append((p['group'], [n]))
    blocks += [(1, g, numbers) for g, (_name, numbers) in enumerate(groups)]
    if len(groups) > MAX_MOVERGROUPS or len(player) > MAX_MOVERGROUPS * MAX_MOVERGROUP_COUNT_START:
        # part ids hold 16 group blocks per commander (calcPartId)
        raise SpecError('%d enemy group blocks (12 units each): the engine holds %d per side'
                        % (len(groups), MAX_MOVERGROUPS))
    return blocks


def part_ids(parts):
    """Each part's ABL object id, in part order (GameObjectManager::calcPartId)."""
    ids = [0] * len(parts)
    for commander, group, numbers in team_groups(parts):
        for mate, n in enumerate(numbers):
            ids[n - 1] = (MIN_MOVER_PART_ID + commander * MAX_MOVERGROUPS * MAX_MOVERGROUP_COUNT_START
                          + group * MAX_MOVERGROUP_COUNT_START + mate)
    return ids


def resolve(spec, catalogue, units):
    """The spec with every reference made concrete, or SpecError."""
    m = spec.get('mission') or {}
    for key in ('id', 'name', 'map'):
        if not m.get(key):
            raise SpecError('[mission] needs %s' % key)
    _ident(m['id'], '[mission] id')
    for key in ('drop_weight', 'resource_points'):
        _number(m, key, 0, '[mission]')
    entry = catalogue.get(m['map'].lower())
    if not entry:
        raise SpecError('map %s is not in the catalogue' % m['map'])
    if not entry.get('dumped'):
        raise SpecError('map %s has no building dump in the catalogue' % m['map'])

    parts = []
    for i, u in enumerate(spec.get('unit') or []):
        where = 'unit %d (%s)' % (i + 1, u.get('unit'))
        side = u.get('side')
        if side not in ('player', 'enemy'):
            raise SpecError('%s: side must be "player" or "enemy"' % where)
        info = units.get(str(u.get('unit', '')).lower())
        if not info:
            raise SpecError('%s: no stock mission uses that unit' % where)
        at = u.get('at')
        if isinstance(at, float) or isinstance(at, bool) or at is None or isinstance(at, str):
            raise SpecError('%s: at must be a start number or [x, y]' % where)
        if isinstance(at, int):
            if not 0 <= at < len(entry['starts']):
                raise SpecError('%s: map %s has starts 0 to %d' % (where, m['map'], len(entry['starts']) - 1))
            if entry['starts'][at].get('offmap'):
                raise SpecError('%s: start %d of map %s is in the off-map strip along the edge, '
                                'where units cannot move: pick another' % (where, at, m['map']))
            x, y = entry['starts'][at]['x'], entry['starts'][at]['y']
        else:
            x, y = _point(at, '%s: at' % where)
        if side == 'player':
            brain, pilot = 'PBrain', u.get('pilot')
        else:
            brain = u.get('brain', 'guard')
            if brain not in BRAINS:
                raise SpecError('%s: brain must be one of %s' % (where, ', '.join(BRAINS)))
            skill = u.get('skill', 'regular')
            if skill not in SKILLS:
                raise SpecError('%s: skill must be one of %s' % (where, ', '.join(SKILLS)))
            pilot = SKILLS[skill]
        variant = _number(u, 'variant', 0, where)
        if not isinstance(variant, int) or variant < 0:
            raise SpecError('%s: variant must be a whole number from 0' % where)
        paint = u.get('paint', side)
        if paint in ('player', 'enemy'):
            colors = COLORS['player'] if paint == 'player' else COLORS[('enemy', info[2])]
        elif (isinstance(paint, list) and len(paint) == 3
              and all(isinstance(c, int) and not isinstance(c, bool) for c in paint)):
            colors = tuple(paint)
        else:
            raise SpecError('%s: paint must be "player", "enemy" or [base, highlight1, highlight2]' % where)
        route = None
        if brain == 'convoy':
            route = u.get('route')
            if not isinstance(route, list) or not 1 <= len(route) <= MAX_PATROL_POINTS:
                raise SpecError('%s: a convoy needs route = [[x, y], ...], 1 to %d points'
                                % (where, MAX_PATROL_POINTS))
            route = [_point(r, '%s: route' % where) for r in route]
        if u.get('duds') is not None and brain == 'convoy':
            raise SpecError('%s: duds is for guard and wave units; a convoy never engages' % where)
        exit_at = None
        if u.get('withdraw') is not None:
            if u.get('exit') is None:
                raise SpecError('%s: withdraw needs exit = [x, y], where it leaves the map' % where)
            exit_at = _point(u['exit'], '%s: exit' % where)
        parts.append({'id': u.get('id') and _ident(u['id'], '%s: id' % where), 'side': side, 'unit': info[0], 'object': info[1], 'control': info[2],
                      'x': x, 'y': y, 'pilot': pilot, 'brain': brain,
                      'group': _ident(u.get('group', side), '%s: group' % where),
                      'release': u.get('release'), 'target': u.get('target'),
                      'route': route, 'withdraw': u.get('withdraw'), 'exit': exit_at,
                      'duds': u.get('duds'),
                      'variant': variant, 'colors': colors,
                      'rotation': float(_number(u, 'rotation', 180 if side == 'player' else 0, where))})
    if not any(p['side'] == 'player' for p in parts):
        raise SpecError('no player units')
    # player units that name no pilot get stock pilots nobody else flies
    taken = {p['pilot'].lower() for p in parts if p['side'] == 'player' and p['pilot']}
    spare = [n for n in PLAYER_PILOTS if n not in taken]
    for p in parts:
        if p['side'] == 'player' and not p['pilot']:
            if not spare:
                raise SpecError('more player units than stock pilots: name each unit\'s pilot')
            p['pilot'] = spare.pop(0)

    neutral = _owned_buildings(entry, m.get('neutral'), '[mission] neutral', m['map'])

    objectives, ids = [], {}
    for i, o in enumerate(spec.get('objective') or []):
        oid = _ident(o.get('id') or 'objective%d' % i, 'objective id')
        where = 'objective %s' % oid
        if oid in ids:
            raise SpecError('%s: id used twice' % where)
        if oid in CUT_WHENS:
            raise SpecError('%s: start, win and lose name a cutscene\'s moment, not an objective' % where)
        kind = o.get('kind')
        if kind not in KINDS:
            raise SpecError('%s: kind must be one of %s' % (where, ', '.join(KINDS)))
        ob = {'id': oid, 'index': i, 'kind': kind, 'title': o.get('title', oid),
              'description': o.get('description', o.get('title', oid)),
              'secondary': bool(o.get('secondary', False)), 'marker': bool(o.get('marker', True)),
              'reward': int(_number(o, 'reward', 0, where)), 'message': o.get('message'), 'radio': o.get('radio'),
              'after': o.get('after'), 'until': o.get('until'), 'deadline': None, 'defect': []}
        # buildings handed to the player when this objective succeeds
        ob['defect'] = _owned_buildings(entry, o.get('defect'), '%s: defect' % where, m['map'])
        if o.get('deadline') is not None:
            ob['deadline'] = float(_number(o, 'deadline', 0, where))
            if ob['deadline'] <= 0:
                raise SpecError('%s: deadline must be seconds after the mission starts, above 0' % where)
            if kind == 'protect':
                # the engine fails an objective only when all its failure
                # conditions succeed: the deadline would need the loss too
                raise SpecError('%s: a protect objective cannot have a deadline' % where)
        if kind == 'reach':
            ob['x'], ob['y'] = _point(o.get('area'), '%s: area' % where)
            ob['radius'] = float(_number(o, 'radius', 256, where))
        elif kind == 'protect':
            # succeeds when another objective does (through its flag), fails if
            # what it protects is destroyed first
            if not o.get('until'):
                raise SpecError('%s: protect needs until = "<objective id>", the objective it lasts until' % where)
            if o.get('building'):
                ob.update(_building(entry, o, where, m['map']))
            else:
                ob['targets'] = _group(parts, o, where)
                ob['x'], ob['y'] = _centre(ob['targets'])
        elif kind in BUILDING_KINDS:
            b = _building(entry, o, where, m['map'])
            ob.update(b)
            # where to stand to attack it: the spec's approach point, or the
            # nearest start of the map, known passable (the building's own
            # centre is inside its footprint), if it is near enough
            if o.get('approach') is not None:
                ob['approach'] = _point(o['approach'], '%s: approach' % where)
            else:
                onmap = [s for s in entry['starts'] if not s.get('offmap')]
                if not onmap:
                    raise SpecError('%s: map %s has no on-map start to approach the %s from; give approach = '
                                    '[x, y], a passable point within %.0f m' % (where, m['map'], b['building'],
                                                                              MAX_APPROACH))
                near = min(onmap, key=lambda s: (s['x'] - b['x']) ** 2 + (s['y'] - b['y']) ** 2)
                dist = ((near['x'] - b['x']) ** 2 + (near['y'] - b['y']) ** 2) ** 0.5
                if dist > MAX_APPROACH:
                    raise SpecError('%s: the nearest known-passable start is %.0f m from the %s; '
                                    'give approach = [x, y], a passable point within %.0f m'
                                    % (where, dist, b['building'], MAX_APPROACH))
                ob['approach'] = (near['x'], near['y'])
        else:
            ob['targets'] = _group(parts, o, where)
            ob['x'], ob['y'] = _centre(ob['targets'])
        ids[oid] = ob
        objectives.append(ob)
    if not any(not ob['secondary'] for ob in objectives):
        raise SpecError('no primary objective: the mission could never be won')
    for p, pid in zip(parts, part_ids(parts)):
        p['part_id'] = pid
    for ob in objectives:
        for key in ('after', 'until'):
            if ob[key] and ob[key] not in ids:
                raise SpecError('objective %s: %s %s, which is not an objective' % (ob['id'], key, ob[key]))
    shared = {}
    for p in parts:
        keys = {'wave': ('release', 'target'), 'convoy': ('release',) if p['release'] else ()}.get(p['brain'], ())
        for key in keys + tuple(k for k in ('withdraw', 'duds') if p[k]):
            if p[key] not in ids:
                raise SpecError('%s %s: %s %s is not an objective' % (p['unit'], p['group'], key, p[key]))
        # a group's brain is one script: its units share its route and exit
        if p['side'] == 'enemy':
            mine = (p['route'], p['exit'], p['release'], p['withdraw'], p['duds'])
            if shared.setdefault(brain_name(p), mine) != mine:
                raise SpecError('units of group %s share one brain: give them the same route, exit, release, '
                                'withdraw and duds' % p['group'])
    buildings = _placed_buildings(spec.get('building') or [], entry)
    return {'mission': m, 'map': entry, 'parts': parts, 'objectives': objectives, 'neutral': neutral,
            'buildings': buildings, 'trains': _trains(spec.get('train') or [], parts),
            'cutscenes': _cutscenes(spec.get('cutscene') or [], ids, _actors(parts, buildings, ids)),
            'purchase': spec.get('purchase') or {}}


def _trains(specs, parts):
    """[[train]]: each a group of ground vehicles and the line they run along
    (code/train_fit.h reads what render_fit writes)."""
    if len(specs) > MAX_TRAINS:
        raise SpecError('%d trains: the engine holds %d' % (len(specs), MAX_TRAINS))
    trains, taken = [], set()
    for i, t in enumerate(specs):
        where = 'train %d' % i
        cars = [n for n, p in enumerate(parts, 1) if p['side'] == 'enemy' and p['group'] == t.get('cars')]
        if not 1 <= len(cars) <= MAX_TRAIN_CARS:
            raise SpecError('%s: cars must name an enemy group of 1 to %d units' % (where, MAX_TRAIN_CARS))
        for n in cars:
            if parts[n - 1]['control'] != VEHICLE_CONTROL:
                raise SpecError('%s: %s is not a ground vehicle' % (where, parts[n - 1]['unit']))
        if taken & set(cars):
            raise SpecError('%s: group %s is already a train' % (where, t.get('cars')))
        taken |= set(cars)
        track = t.get('track')
        if not isinstance(track, list) or not 2 <= len(track) <= MAX_TRACK_POINTS:
            raise SpecError('%s: track = [[x, y], ...], 2 to %d points' % (where, MAX_TRACK_POINTS))
        track = [_point(q, '%s: track' % where) for q in track]
        if all(q == track[0] for q in track):
            raise SpecError('%s: its track has no length' % where)
        spacing = _number(t, 'spacing', 60, where)
        acceleration = _number(t, 'acceleration', 0, where)
        if spacing <= 0 or acceleration < 0:
            raise SpecError('%s: spacing must be above 0 and acceleration not below it' % where)
        length = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(track, track[1:]))
        if (len(cars) - 1) * spacing > length:
            raise SpecError('%s: %d cars %g apart take more room than its track has (%g)'
                            % (where, len(cars), spacing, length))
        depart = t.get('depart')
        if depart is not None and _number(t, 'depart', 0, where) < 0:
            raise SpecError('%s: depart is seconds from the start of the mission' % where)
        start = t.get('start')
        if start is not None and _number(t, 'start', 0, where) < 0:
            raise SpecError('%s: start is a distance along the track' % where)
        ram = _number(t, 'ram_damage', 0, where)
        if not 0 <= ram <= MAX_RAM_DAMAGE:
            raise SpecError('%s: ram_damage is 0 to %d' % (where, MAX_RAM_DAMAGE))
        trains.append({'index': i, 'cars': cars, 'track': track, 'spacing': float(spacing), 'ram': float(ram),
                       'speed': float(_number(t, 'speed', 0, where)), 'acceleration': float(acceleration),
                       'start': start, 'depart': depart})
    return trains


BUILDING_SIDES = {'neutral': -1, 'player': 0, 'enemy': 1}    # the object's team


def _placed_buildings(specs, entry):
    """[[building]]: a building the map does not have, added to the mission's
    copy of the map (pakfile.add_objects). type is a building type's number
    or its name in object2.pak (spaces and case ignored); build() makes it a
    number. It stands where it is put, but the map's move data does not know
    it: units walk through it, so it goes beside where they go. Not yet: a
    placed building as an objective's target, or one of Omnitech's own
    types (numbered from 1200, in movobj.fit)."""
    half = (entry.get('side') or 0.0) / 2.0     # the catalogue's map side, when it has it
    out = []
    for i, b in enumerate(specs):
        where = 'building %d' % (i + 1)
        unknown = set(b) - {'id', 'type', 'at', 'facing', 'side'}
        if unknown:
            raise SpecError('%s: unknown key %s' % (where, ', '.join(sorted(unknown))))
        kind = b.get('type')
        if isinstance(kind, bool) or not isinstance(kind, (int, str)) or kind == '':
            raise SpecError('%s: type must be a building type number or name' % where)
        x, y = _point(b.get('at'), '%s: at' % where)
        if half and not (-half < x < half and -half < y < half):
            raise SpecError('%s: [%g, %g] is off map %s (%g to %g)' % (where, x, y, entry['name'], -half, half))
        side = b.get('side', 'neutral')
        if side not in BUILDING_SIDES:
            raise SpecError('%s: side must be "neutral", "player" or "enemy"' % where)
        out.append({'type': kind, 'x': x, 'y': y, 'rotation': float(_number(b, 'facing', 0.0, where)),
                    'team': BUILDING_SIDES[side], 'id': b.get('id') and _ident(b['id'], '%s: id' % where),
                    'part_id': _terrain_part_id(x, y, half) if half else None})
    return out


MIN_TERRAIN_PART_ID, MAX_MAP_CELL_WIDTH = 4096, 720     # code/unitdesg.h, mclib
CELL = 128.0 / 3.0


def _terrain_part_id(x, y, half):
    """The ABL object id of a building at (x, y): its cell's
    (GameObjectManager::countTerrainObjects, Terrain::worldToCell)."""
    return MIN_TERRAIN_PART_ID + int((half - y) / CELL) * MAX_MAP_CELL_WIDTH + int((x + half) / CELL)


def _actors(parts, buildings, objectives):
    """What a cut's shots can be on: the units and placed buildings with an
    id of their own, and every unit by side."""
    named = {}
    for what, things in (('unit', parts), ('building', buildings)):
        for t in things:
            if t['id'] is None:
                continue
            if t['id'] in named or t['id'] in objectives or t['id'] in ('contact', 'lance'):
                raise SpecError('%s id %s is taken' % (what, t['id']))
            if t['part_id'] is None:
                raise SpecError('%s %s: an id needs the map side in the catalogue' % (what, t['id']))
            named[t['id']] = dict(t, what=what)
    return {'named': named, 'player': [p for p in parts if p['side'] == 'player'],
            'enemy': [p for p in parts if p['side'] == 'enemy']}


def _norm_type(name):
    return name.replace(' ', '').lower()


def name_building_types(buildings, types):
    """Each placed building's type as a number: types is {number: name}
    of the building types (pakfile.building_types). A name two types share
    is refused: the spec gives the number."""
    by_name = {}
    for n, name in sorted(types.items()):
        by_name.setdefault(_norm_type(name), []).append(n)
    for i, b in enumerate(buildings):
        kind = b['type']
        if isinstance(kind, str):
            numbers = by_name.get(_norm_type(kind), [])
            if len(numbers) > 1:
                raise SpecError('building %d: %s names types %s: give the number'
                                % (i + 1, kind, ', '.join(map(str, numbers))))
            n = numbers[0] if numbers else None
        else:
            n = kind
        if n not in types:
            raise SpecError('building %d: %s is not a building type in objects/object2.pak' % (i + 1, kind))
        b['type'] = n


PLAYER_TEAM = 500           # OBJ_ID_FIRST_TEAM: the player's units, to ABL
ENDINGS = {'win': 1, 'lose': 2}     # getObjectivesStatus: CObjectives::Status
CUT_WHENS = ('start', 'contact') + tuple(ENDINGS)
CONTACT_WITHIN = 250.0       # metres: a contact cut waits for an enemy this near
MAX_CONTACTS = 48            # enemies one contact cut watches (one is tested a frame)
LIFT_EFFECT = 56             # effects.csv: the VTOL dust cloud
# a cut's shots: the key that names its point, and the defaults
SHOTS = {'fly_in': ('over', {'seconds': 8.0, 'orbit': 90.0, 'altitude': 1500.0}),
         'look': ('at', {'seconds': 6.0, 'orbit': 45.0, 'altitude': 900.0})}
CUT_KINDS = tuple(SHOTS) + ('staged',)
# how a cut's shots are joined in the headset: a hard cut between held
# poses, or a fade to black and back (render_vr_cut)
VR_JOINS = ('cut', 'fade')


def _place(value, ids, where, key):
    """An objective's place, or a point: (x, y)."""
    if isinstance(value, str):
        if value not in ids or 'x' not in ids[value]:
            raise SpecError('%s: %s %s is not an objective with a place' % (where, key, value))
        return ids[value]['x'], ids[value]['y']
    return _point(value, '%s: %s' % (where, key))


STAGED_KEY = {'h': 10.0, 'tilt': 5.0, 'yaw': 0.0, 'dist': 120.0}


def _actor(value, ids, actors, where, key, when):
    """What a shot's on or front names: ('contact', None), ('lance', None),
    ('object', its ABL id) or ('point', (x, y))."""
    if value == 'contact' and when != 'contact':
        raise SpecError('%s: %s "contact" is the enemy a contact cut saw: not in this cut' % (where, key))
    if value in ('contact', 'lance'):
        return value, None
    if isinstance(value, str) and value in actors['named']:
        return 'object', actors['named'][value]['part_id']
    return 'point', _place(value, ids, where, key)


def _staged(shot, ids, where, actors, when):
    """A staged shot: its keys in time order (t, x, y, h, tilt, yaw, dist,
    fov (None: the view's)), its seconds, whether it eases, and its subject
    and front (None: the keys give their own points)."""
    on = front = None
    if 'on' in shot or 'front' in shot:
        if 'on' not in shot or 'front' not in shot:
            raise SpecError('%s: on and front go together' % where)
        on = _actor(shot['on'], ids, actors, where, 'on', when)
        front = _actor(shot['front'], ids, actors, where, 'front', when)
        if on == front:
            raise SpecError('%s: on and front are the same' % where)
    keys = shot.get('keys')
    if not isinstance(keys, list) or not keys or not all(isinstance(k, dict) for k in keys):
        raise SpecError('%s: staged needs keys = [{t, at, ...}, ...]' % where)
    out = []
    for i, k in enumerate(keys):
        kw = '%s key %d' % (where, i + 1)
        x, y = _point(k.get('at', [0, 0]), '%s: at' % kw) if on else _place(k.get('at'), ids, kw, 'at')
        key = {n: float(_number(k, n, v, kw)) for n, v in STAGED_KEY.items()}
        key.update(t=float(_number(k, 't', 0.0, kw)), x=float(x), y=float(y),
                   fov=None if k.get('fov') is None else float(_number(k, 'fov', 0, kw)))
        if key['dist'] <= 0:
            raise SpecError('%s: dist must be above 0' % kw)
        if out and key['t'] <= out[-1]['t']:
            raise SpecError('%s: t must come after the last key\'s' % kw)
        out.append(key)
    if out[0]['t'] != 0.0:
        raise SpecError('%s: the first key is at t = 0' % where)
    if len({k['fov'] is None for k in out}) > 1:
        raise SpecError('%s: give fov on every key or on none' % where)
    seconds = float(_number(shot, 'seconds', out[-1]['t'], where))
    if seconds <= 0 or seconds < out[-1]['t']:
        raise SpecError('%s: seconds must be above 0 and reach the last key' % where)
    ease = shot.get('ease', False)
    if not isinstance(ease, bool) or (ease and len(out) != 2):
        raise SpecError('%s: ease = true is for a shot of two keys' % where)
    return dict(keys=out, seconds=seconds, ease=ease, on=on, front=front)


SHOT_EXTRAS = ('voice', 'lift', 'aboard')


def _wav(voice, where):
    # not _ident: a wav's name may start with a digit
    if voice is not None and not (isinstance(voice, str) and re.match(r'^[A-Za-z0-9_]+$', voice)):
        raise SpecError('%s: voice is a wav name in data/sound, letters, digits and _ only' % where)
    return voice


def _lift(lift, actors, where):
    """A shot's lift: the building's ABL id, heights from and to, effect."""
    if lift is None:
        return None
    if not isinstance(lift, dict) or set(lift) - {'building', 'from', 'to', 'effect'}:
        raise SpecError('%s: lift = {building, from, to, effect}' % where)
    b = actors['named'].get(lift.get('building'))
    if not b or b['what'] != 'building':
        raise SpecError('%s: lift: no placed building has the id %s' % (where, lift.get('building')))
    out = dict(part_id=b['part_id'], start=float(_number(lift, 'from', 0.0, where)),
               to=float(_number(lift, 'to', 0.0, where)), effect=int(_number(lift, 'effect', LIFT_EFFECT, where)))
    if out['start'] < 0 or out['to'] <= 0:
        raise SpecError('%s: lift: from is 0 or more, to above 0' % where)
    return out


def _cutscenes(cuts, ids, actors):
    """[[cutscene]] made concrete: when (start, win, lose or an objective's
    index), voice and the shot's numbers."""
    out = []
    for i, c in enumerate(cuts):
        where = 'cutscene %d' % (i + 1)
        when = c.get('when')
        if not isinstance(when, str) or (when not in CUT_WHENS and when not in ids):
            raise SpecError('%s: when must be "start", "contact", "win", "lose" or an objective id' % where)
        if any(o['when'] == when for o in out):
            raise SpecError('%s: a mission has one cutscene for each when' % where)
        voice = _wav(c.get('voice'), where)
        if 'shots' in c:
            listed = c['shots']
            if any(k in c for k in CUT_KINDS + SHOT_EXTRAS[1:]) or not isinstance(listed, list) or not listed:
                raise SpecError('%s: shots = [{look = ...}, {staged = ...}, ...] takes the place of one shot'
                                % where)
            for j, entry in enumerate(listed):
                if isinstance(entry, dict) and set(entry) - set(CUT_KINDS + SHOT_EXTRAS):
                    raise SpecError('%s shot %d: a shot is one of fly_in, look or staged, not %s'
                                    % (where, j + 1, ', '.join(sorted(set(entry) - set(CUT_KINDS + SHOT_EXTRAS)))))
            shots = [_shot(s, ids, '%s shot %d' % (where, j + 1), actors, when) for j, s in enumerate(listed)]
            # a fly-in lands on the view the cut started from, so it ends the cut
            if any(s['kind'] == 'fly_in' for s in shots[:-1]):
                raise SpecError('%s: a fly-in ends on the player\'s view: only the last shot can be one' % where)
        else:
            # the one shot's voice is the cut's
            shots = [dict(_shot(c, ids, where, actors, when), voice=None)]
        join = c.get('vr_join', 'cut')
        if join not in VR_JOINS:
            raise SpecError('%s: vr_join is "cut" or "fade"' % where)
        end = c.get('end', 'view')
        if end not in ('view', 'black') or (end == 'black' and when not in ENDINGS):
            raise SpecError('%s: end is "view", or "black" on a win or lose cut' % where)
        action = c.get('action', 'held' if when == 'contact' else 'live')
        if action not in ('live', 'held'):
            raise SpecError('%s: action is "live" or "held"' % where)
        vr_fade = float(_number(c, 'vr_fade', 0.2 if action == 'held' else VR_FADE, where))
        if not 0.1 <= vr_fade <= 5.0:
            raise SpecError('%s: vr_fade is 0.1 to 5 seconds' % where)
        after = _wav(c.get('after'), where)
        if after and end == 'black':
            raise SpecError('%s: after is for a cut that gives the view back' % where)
        if action == 'held' and any(s['lift'] for s in shots):
            raise SpecError('%s: nothing lifts off while the action is held' % where)
        if set(c) & {'units', 'within'} and when != 'contact':
            raise SpecError('%s: units and within are for a contact cut' % where)
        foes = None
        if when == 'contact':
            foes = [p['part_id'] for p in (_group(actors['enemy'], c, where) if 'units' in c else actors['enemy'])]
            if not 0 < len(foes) <= MAX_CONTACTS:
                raise SpecError('%s: a contact cut watches 1 to %d enemies, not %d' % (where, MAX_CONTACTS, len(foes)))
        out.append(dict(when=when, index=ids[when]['index'] if when in ids else None, voice=voice, end=end,
                        held=action == 'held', vr_fade=vr_fade, after=after,
                        foes=foes, within=float(_number(c, 'within', CONTACT_WITHIN, where)),
                        lance=[p['part_id'] for p in actors['player']],
                        vr_join=join, shots=shots, seconds=sum(s['seconds'] for s in shots)))
    # the endings first: on a frame where an ending and an objective's cut
    # both fire, the ending starts and cancels the other (render_cutscenes)
    return sorted(out, key=lambda c: c['when'] not in ENDINGS)


def _shot(c, ids, where, actors, when):
    """One shot of a cut, from a table with one of fly_in, look or staged:
    its kind, seconds and numbers."""
    kinds = [k for k in CUT_KINDS if k in c] if isinstance(c, dict) else []
    if len(kinds) != 1 or not isinstance(c[kinds[0]], dict):
        raise SpecError('%s: needs one of fly_in = {over = ...}, look = {at = ...} or staged = {keys = ...}'
                        % where)
    kind = kinds[0]
    aboard = c.get('aboard', False)
    if not isinstance(aboard, bool):
        raise SpecError('%s: aboard is true or false' % where)
    extras = dict(voice=_wav(c.get('voice'), where), lift=_lift(c.get('lift'), actors, where), aboard=aboard)
    if kind == 'staged':
        return dict(_staged(c[kind], ids, where, actors, when), kind=kind, **extras)
    shot, (place_key, defaults) = c[kind], SHOTS[kind]
    x, y = _place(shot.get(place_key), ids, where, place_key)
    out = {k: float(_number(shot, k, v, where)) for k, v in defaults.items()}
    if out['seconds'] <= 0:
        raise SpecError('%s: seconds must be above 0' % where)
    tilt = shot.get('tilt')
    out.update(extras, kind=kind, x=float(x), y=float(y),
               tilt=None if tilt is None else float(_number(shot, 'tilt', 0, where)))
    return out


#---------------------------------------------------------------- mission file
def _f(v):
    return '%.6f' % v


def _str(v):
    return '"%s"' % str(v).replace('"', "'")


def render_fit(model, map_text):
    m, parts, objectives = model['mission'], model['parts'], model['objectives']
    out = ['FITini', '', map_text.strip(), '']
    if '[ColorMap]' not in map_text:
        out += ['[ColorMap]', 'st ColorMapName = %s' % _str(m['map']), '']
    out += ['[Warriors]', 'ul NumWarriors = %d' % len(parts), '', '[Parts]', 'ul NumParts = %d' % len(parts), '']
    for n, p in enumerate(parts, 1):
        enemy = p['side'] == 'enemy'
        out += ['[Warrior%d]' % n, 'st Profile = %s' % _str(p['pilot']),
                'st Brain = %s' % _str(p['brain'] if not enemy else '%s_%s' % (m['id'], brain_name(p))),
                'l NumCells = %d' % (3 if enemy else 0), 'l NumStaticVars = 0', '']
        if enemy:
            for c, (cell, mem, value) in enumerate(((2, 1, 150.0), (9, 0, 0.0), (28, 0, 0.0))):
                out += ['[Warrior%dCell%d]' % (n, c), 'l Cell = %d' % cell, 'l MemType = %d' % mem,
                        'f Value = %s' % _f(value), '']
        colors = p['colors']
        out += ['[Part%d]' % n, 'ul ObjectNumber = %d' % p['object'], 'ul ControlType = 2',
                'b PlayerPart = %s' % ('FALSE' if enemy else 'TRUE'), 'c MyIcon = 0',
                'c TeamID = %d' % (1 if enemy else 0), 'c CommanderID = %d' % (1 if enemy else 0),
                'ul Pilot = %d' % n, 'f PositionX = %s' % _f(p['x']), 'f PositionY = %s' % _f(p['y']),
                'f Rotation = %s' % _f(p['rotation']), 'l Active = 1', 'l Exists = 1', 'f Damage = 0.000000',
                'ul BaseColor = %d' % colors[0], 'ul HighlightColor1 = %d' % colors[1],
                'ul HighlightColor2 = %d' % colors[2], 'ul SelfRepairBehavior = 1',
                'ul ControlDataType = %d' % p['control'],
                'st ObjectProfile = %s' % _str(PROFILES[(p['side'], p['control'])]),
                'st CSVFile = %s' % _str(p['unit']), 'ul VariantNumber = %d' % p['variant'],
                'ul SquadNum = %d' % (n + 1),
                'ul NumAlternatives = 0', 'ul AlternativeStartIndex = %d' % n,
                'l[15] IndicesOfAlternatives = ' + '-1,' * 15, '']

    # teams: the player's units, then each enemy group, 12 to a group block
    out += ['[Teams]', '']
    for commander, group, numbers in team_groups(parts):
        out += ['[Commander%dGroup:%d]' % (commander, group),
                'l[12] Mates = ' + ''.join('%d,' % n for n in (numbers + [0] * 12)[:12]), '']

    nav = [o for o in objectives if o['kind'] == 'reach' and o['marker']]
    for k, o in enumerate(nav):
        out += ['[NavMarker%d]' % k, 'f xPos = %s' % _f(o['x']), 'f yPos = %s' % _f(o['y']),
                'f radius = %s' % _f(o['radius']), '']
    out += ['[NavMarkers]', 'ul NumNavMarkers = %d' % len(nav), '',
            '[Artillery]', 'l NumLargeStrikes = 0', 'l NumSmallStrikes = 0', 'l NumSensorStrikes = 0',
            'l NumCameraStrikes = 0', '']
    out += ['[MissionSettings]', 'st MissionName = %s' % _str(m['name']), 'b MissionNameUseResourceString = FALSE',
            'st Author = %s' % _str(m.get('author', 'build_mission.py')),
            'st Blurb = %s' % _str(m.get('briefing', '')), 'b BlurbUseResourceString = FALSE',
            'st Blurb2 = %s' % _str(m.get('summary', '')), 'b Blurb2UseResourceString = FALSE',
            'f TimeLimit = -1.000000', 'f DropWeightLimit = %s' % _f(m.get('drop_weight', 190)),
            'l ResourcePoints = %d' % m.get('resource_points', 20000), 'ul IsSinglePlayer = 1',
            'ul MaximumNumberOfTeams = 2', 'ul MaximumNumberOfPlayers = 2', 'uc scenarioTuneNum = 0',
            'st AVIFilename = ""', 'l AdditionalCBills = 0', 'ul NumRandomRPbuildings = 0',
            'st DownloadURL = ""', 'ul MissionType = 0']
    for key in ('AirStrikes', 'MineLayers', 'ScoutCopters', 'SensorProbes', 'UnlimitedAmmo', 'AllTech',
                'RepairVehicle', 'SalvageCraft', 'ResourceBuildings', 'NoVariants', 'ArtilleryPiece', 'RPsForMechs'):
        out.append('b %sEnabledDefault = TRUE' % key)
    out += ['', '[Objectives Version]', 'ul Version = 3', '',
            '[Team0Objectives]', 'ul NumObjectives = %d' % len(objectives), '']
    released = {o[key] for o in objectives for key in ('after', 'until') if o[key]}
    for o in objectives:
        out += render_objective(o, released)
    for team in range(1, 8):
        out += ['[Team%dObjectives]' % team, 'ul NumObjectives = 0', '']
    for player in range(8):
        out += ['[Player%d]' % player, 'ul DefaultTeam = %d' % (1 if player == 1 else 0), '']
    trains = model.get('trains') or []
    if trains:
        out += ['[Trains]', 'l NumTrains = %d' % len(trains), '']
    for t in trains:
        out += ['[Train%d]' % t['index'], 'l NumCars = %d' % len(t['cars'])]
        out += ['l Car%d = %d' % (c, n) for c, n in enumerate(t['cars'])]
        # a train with a departure time stands until the script starts it
        out += ['f Spacing = %s' % _f(t['spacing']), 'f Speed = %s' % _f(0 if t['depart'] is not None else t['speed']),
                'f Acceleration = %s' % _f(t['acceleration'])]
        if t['start'] is not None:
            out.append('f Start = %s' % _f(t['start']))
        if t['ram']:
            out.append('f RamDamage = %s' % _f(t['ram']))
        out.append('l NumPoints = %d' % len(t['track']))
        for k, (x, y) in enumerate(t['track']):
            out += ['f Point%dX = %s' % (k, _f(x)), 'f Point%dY = %s' % (k, _f(y))]
        out.append('')
    out += ['[Music]', 'uc scenarioTuneNum = 0', '', '[Script]', 'st ScenarioScript = %s' % _str(m['id']), 'FITend', '']
    return '\n'.join(out)


def _structure(o):
    return ['f PositionX = %s' % _f(o['x']), 'f PositionY = %s' % _f(o['y']),
            'ul CellX = %d' % o['row'], 'ul CellY = %d' % o['col'], 'ul Commander = %d' % o['team']]


def _unit(p):
    return ['f PositionX = %s' % _f(p['x']), 'f PositionY = %s' % _f(p['y']), 'ul Commander = 1']


def _species(number, name, failure=False):
    key = 'FailureConditionSpecies' if failure else 'ConditionSpecies'
    return ['ul %s = %d' % (key, number), 'st %sString = "%s"' % (key, name)]


def render_objective(o, released):
    b = 'Team0Objective%d' % o['index']
    conditions, actions, failures = [], [], []
    if o['kind'] == 'reach':
        conditions.append(_species(18, 'MoveAnyUnitToArea') +
                          ['f TargetCenterX = %s' % _f(o['x']), 'f TargetCenterY = %s' % _f(o['y']),
                           'f TargetRadius = %s' % _f(o['radius'])])
    elif o['kind'] in BUILDING_KINDS:
        conditions.append(_species(*BUILDING_KINDS[o['kind']]) + _structure(o))
    elif o['kind'] == 'protect':
        # the engine fails an objective when all its failure conditions
        # succeed, so a group is lost only when every unit in it is
        conditions.append(_species(22, 'BooleanFlagIsSet') + ['st FlagID = %s' % _str(o['until']), 'b Value = TRUE'])
        if 'targets' in o:
            failures += [_species(3, 'DestroySpecificEnemyUnit', True) + _unit(p) for p in o['targets']]
        else:
            failures.append(_species(4, 'DestroySpecificStructure', True) + _structure(o))
    else:
        number, name = GROUP_KINDS[o['kind']]
        conditions += [_species(number, name) + _unit(p) for p in o['targets']]
    if o['deadline'] is not None:
        failures.append(_species(23, 'ElapsedMissionTime', True) + ['f Time = %s' % _f(o['deadline'])])
    if o['id'] in released:
        actions.append(['ul ActionSpecies = 4', 'st ActionSpeciesString = "SetBooleanFlag"',
                        'st FlagID = %s' % _str(o['id']), 'b Value = TRUE'])
    if o['message']:
        actions.append(['ul ActionSpecies = 2', 'st ActionSpeciesString = "DisplayTextMessage"',
                        'st Message = %s' % _str(o['message'])])
    if o['radio']:
        actions.append(['ul ActionSpecies = 0', 'st ActionSpeciesString = "PlayBIK"',
                        'st AVIFileName = %s' % _str('data\\movies\\%s.bik' % o['radio'])])
    out = [('[%s]' % b), 'st Title = %s' % _str(o['title']), 'b TitleUseResourceString = FALSE',
           'st Description = %s' % _str(o['description']), 'b DescriptionUseResourceString = FALSE',
           'ul Priority = %d' % (2 if o['secondary'] else 1), 'ul ResourcePoints = %d' % o['reward'],
           'b PreviousPrimaryObjectiveMustBeComplete = FALSE', 'b AllPreviousPrimaryObjectivesMustBeComplete = FALSE',
           'b DisplayMarker = %s' % ('TRUE' if o['marker'] else 'FALSE'),
           'f MarkerX = %s' % _f(o['x']), 'f MarkerY = %s' % _f(o['y']), 'b HiddenTrigger = FALSE',
           'b ActivateOnFlag = %s' % ('TRUE' if o['after'] else 'FALSE'),
           'st ActivateFlagID = %s' % _str(o['after'] or '0'), 'b ResetStatusOnFlag = FALSE', 'st ResetStatusFlagID = ""',
           'ul NumConditions = %d' % len(conditions), 'ul NumActions = %d' % len(actions),
           'ul NumFailureConditions = %d' % len(failures), 'ul NumFailureActions = 0',
           'st ObjectiveModel = ""', 'l ModelType = 0',
           'l BaseColor = -1', 'l HighlightColor = -1', 'l HighlightColor2 = -1', 'ul ModelID Version = 2',
           'l ModelID = -1', 'f ModelScale = 1.000000', '']
    for k, c in enumerate(conditions):
        out += ['[%sCondition%d]' % (b, k)] + c + ['']
    for k, a in enumerate(actions):
        out += ['[%sAction%d]' % (b, k)] + a + ['']
    for k, c in enumerate(failures):
        out += ['[%sFailureCondition%d]' % (b, k)] + c + ['']
    return out


#---------------------------------------------------------------- scripts
def brain_name(p):
    if p['brain'] == 'guard':
        name = 'guard'
    elif p['brain'] == 'convoy':
        name = 'convoy_%s' % p['group']
    elif p['brain'] == 'idle':
        name = 'idle'
    else:
        name = 'wave_%s_%s' % (p['release'], p['target'])
    if p.get('withdraw'):
        name += '_withdraw' if p['brain'] == 'convoy' else '_%s_withdraw' % p['group']
    if p.get('duds'):
        name += '_duds' if (p['brain'] == 'convoy' or p.get('withdraw')) else '_%s_duds' % p['group']
    return name


PILOT_EVENTS = """		processingPilotEvents = TRUE;
		while (processingPilotEvents) do
			pilotEventID = getNextPilotEvent(pilotEventParams);
			if (pilotEventID == PILOT_EVENT_NONE) then
				processingPilotEvents = FALSE;
			else
				switch (pilotEventID)
					case PILOT_EVENT_TARGETED:
						curTarget = getTarget(-1);
						if (curStateHandle <> AttackStateHandle) then
							if ((numFunctionalWeapons > 0) and (curTarget == 0)) then
								coreAttack(pilotEventParams[0], TACORDER_PARAM_PURSUE);
								setState(AttackStateHandle);
							endif;
						endif;
						endcase;
					case PILOT_EVENT_ATTACK_ORDER:
						curTarget = getTarget(-1);
						if (curStateHandle <> AttackStateHandle) then
							if ((numFunctionalWeapons > 0) and (curTarget == 0)) then
								coreAttack(pilotEventParams[0], TACORDER_PARAM_PURSUE);
								setState(AttackStateHandle);
							endif;
						endif;
						endcase;
				endswitch;
			endif;
		endwhile;
"""

COMMON = """state noWeapons;
	code
		if (objectClass(-1) == 2) then
			coreEject;
		else
			corePower(false);
		endif;
endstate;

state attack;
	code
		update;
		coreAttack(0, TACORDER_PARAM_PURSUE);
		resetOrders(1);
		transBack;
endstate;
"""

UPDATE_VARS = """	var
		boolean		processingPilotEvents;
		integer		pilotEventID;
		integer[20]		pilotEventParams;
		integer		curTarget;
		integer		curStateHandle;
	code
		curStateHandle = getCurrentStateHandle;
		numFunctionalWeapons = getWeapons(weaponList, 1);
		if (numFunctionalWeapons == 0) then
			trans noWeapons;
		endif;
"""

def _withdraw(w):
    """The withdraw pieces of a brain: (vars, init, update check, states).
    w = (objective index, objective id, (x, y)) or None. On the objective's
    success the unit walks to the exit ignoring contacts, then withdraws:
    the engine removes it once it is out of the player's view, and it
    counts as fled (DeadOrFledSpecificEnemyUnit). With USE_TEAMS off the
    withdraw goal is where it stands (MechWarrior::calcWithdrawGoal), so a
    unit the player keeps watching waits at the exit and is not fled yet:
    put exits where the fight does not look, or make drive_off secondary."""
    if not w:
        return '', '', '', ''
    index, _, (x, y) = w
    return ('''		static boolean			withdrawn;
		static PatrolState		exitState;
		static PatrolPath			exitPath;
''', '''		withdrawn = false;
%s		exitPath[0, 0] = %.1f;
		exitPath[0, 1] = %.1f;
''' % (_patrol('exitState', 1), x, y), '''		if ((not withdrawn) and (checkObjectiveStatus(%d) == 1)) then
			withdrawn = true;
			trans withdraw;
		endif;
''' % index, '''state withdraw;
	code
		corePatrol(exitState, exitPath, -1);
		orderWithdraw;
		trans gone;
endstate;

state gone;
	code
		withdrawn = true;
endstate;

''')


def _duds(d):
    """The duds pieces of a brain: (vars, init, update check, after the
    pilot events). d = (objective index, objective id) or None. From the
    objective's success the unit's ammunition is sabotaged: it has no
    target priorities and its target is cleared every update (after the
    pilot events, which could pick one), so it moves but never fires."""
    if not d:
        return '', '', '', ''
    return ('		static boolean			duds;\n', '		duds = false;\n',
            '''		if ((not duds) and (checkObjectiveStatus(%d) == 1)) then
			duds = true;
			setTargetPriority(0, TARGET_PRIORITY_NONE, 0, 0, 0);
			setTargetPriority(1, TARGET_PRIORITY_NONE, 0, 0, 0);
		endif;
''' % d[0], '''		if (duds) then
			setTarget(-1, 0);
		endif;
''')


def _dnote(d):
    return '' if not d else '\n// From objective %d (%s) its ammunition is sabotaged: it never fires.' % d


def _wnote(w):
    return '' if not w else '\n// When objective %d (%s) succeeds it leaves by (%.0f, %.0f) and withdraws.' % (
        w[0], w[1], w[2][0], w[2][1])


def _patrol(state, points):
    """Init lines for a one-pass PatrolState from the first point (corebrain.abx)."""
    return ''.join('		%s[%d] = %s;\n' % (state, k, v) for k, v in enumerate(
        ('PATROL_TYPE_LINEAR', points, 1, 'PATROL_DIRECTION_FORWARD', 0, -1, CRITERIA)))


CRITERIA = 'CONTACT_CRITERIA_ENEMY + CONTACT_CRITERIA_VISUAL_OR_SENSOR + CONTACT_CRITERIA_NOT_DISABLED'


def render_guard(name, radius=400, withdraw=None, duds=None):
    wv, wi, wu, ws = _withdraw(withdraw)
    dv, di, du, da = _duds(duds)
    return """// %(name)s: generated by scripts/build_mission.py. Holds its start
// position and engages any enemy mover within %(radius)d m.%(wnote)s%(dnote)s
fsm %(name)s;
	var
		static WorldPosition		startPosition;
		static integer			AttackStateHandle;
		static integer			numFunctionalWeapons;
		static integer[20]		weaponList;
%(wv)s%(dv)s
function init;
	code
		getObjectPosition(-1, startPosition);
		setTargetPriority(0, TARGET_PRIORITY_CURTARGET, -1, %(engage)d, %(crit)s);
		setTargetPriority(1, TARGET_PRIORITY_MOVER, 0, %(radius)d, %(crit)s);
		setTargetPriority(2, TARGET_PRIORITY_NONE, 0, 0, 0);
		AttackStateHandle = getStateHandle("attack");
%(wi)s%(di)sendfunction;

function update : integer;
%(vars)s%(wu)s%(du)s%(events)s%(da)s		return(0);
endfunction;

%(common)s
%(ws)sstate start;
	code
		update;
		coreGuard(startPosition, -1, AttackStateHandle);
		resetOrders(1);
endstate;

endfsm.
""" % {'name': name, 'radius': radius, 'engage': int(radius * 1.5), 'crit': CRITERIA,
       'vars': UPDATE_VARS, 'events': PILOT_EVENTS, 'common': COMMON,
       'wv': wv, 'wi': wi, 'wu': wu, 'ws': ws, 'wnote': _wnote(withdraw),
       'dv': dv, 'di': di, 'du': du, 'da': da, 'dnote': _dnote(duds)}


def render_idle(name):
    return """// %(name)s: generated by scripts/build_mission.py. Gives no orders: for a
// train's car, which the train moves (planning/future-features/TRAINS.md).
fsm %(name)s;
	var
		static WorldPosition		startPosition;

function init;
	code
		getObjectPosition(-1, startPosition);
endfunction;

state start;
	code
		getObjectPosition(-1, startPosition);
endstate;

endfsm.
""" % {'name': name}


def render_wave(name, release_index, release_id, tx, ty, withdraw=None, duds=None):
    wv, wi, wu, ws = _withdraw(withdraw)
    dv, di, du, da = _duds(duds)
    return """// %(name)s: generated by scripts/build_mission.py. Holds its start
// position (fighting back if attacked) until objective %(index)d (%(rid)s)
// succeeds, then marches on (%(tx).0f, %(ty).0f), engaging movers within 800 m.%(wnote)s%(dnote)s
fsm %(name)s;
	var
		static WorldPosition		startPosition;
		static PatrolState		attackPatrolState;
		static PatrolPath			attackPatrolPath;
		static boolean			released;
		static integer			AttackStateHandle;
		static integer			numFunctionalWeapons;
		static integer[20]		weaponList;
%(wv)s%(dv)s
function init;
	code
		getObjectPosition(-1, startPosition);
		setTargetPriority(0, TARGET_PRIORITY_CURTARGET, -1, 300, %(crit)s);
		setTargetPriority(1, TARGET_PRIORITY_MOVER, 0, 0, %(crit)s);
		setTargetPriority(2, TARGET_PRIORITY_NONE, 0, 0, 0);
		AttackStateHandle = getStateHandle("attack");
		released = false;
		attackPatrolState[0] = PATROL_TYPE_LINEAR;
		attackPatrolState[1] = 1;
		attackPatrolState[2] = 1;
		attackPatrolState[3] = PATROL_DIRECTION_FORWARD;
		attackPatrolState[4] = -1;
		attackPatrolState[5] = -1;
		attackPatrolState[6] = %(crit)s;
		attackPatrolPath[0, 0] = %(tx).1f;
		attackPatrolPath[0, 1] = %(ty).1f;
%(wi)s%(di)sendfunction;

function update : integer;
%(vars)s%(wu)s		if ((not released) and (checkObjectiveStatus(%(index)d) == 1)) then
			released = true;
			setTargetPriority(1, TARGET_PRIORITY_MOVER, 0, 800, %(crit)s);
			trans moveIn;
		endif;
%(du)s%(events)s%(da)s		return(0);
endfunction;

%(common)s
%(ws)sstate moveIn;
	code
		update;
		corePatrol(attackPatrolState, attackPatrolPath, AttackStateHandle);
		resetOrders(1);
		trans holdTarget;
endstate;

state holdTarget;
	var
		worldPosition		target;
	code
		target[0] = %(tx).1f;
		target[1] = %(ty).1f;
		target[2] = 0;
		update;
		coreGuard(target, -1, AttackStateHandle);
		resetOrders(1);
endstate;

state start;
	code
		update;
		coreGuard(startPosition, -1, AttackStateHandle);
		resetOrders(1);
endstate;

endfsm.
""" % {'name': name, 'index': release_index, 'rid': release_id, 'tx': tx, 'ty': ty, 'crit': CRITERIA,
       'vars': UPDATE_VARS, 'events': PILOT_EVENTS, 'common': COMMON,
       'wv': wv, 'wi': wi, 'wu': wu, 'ws': ws, 'wnote': _wnote(withdraw),
       'dv': dv, 'di': di, 'du': du, 'da': da, 'dnote': _dnote(duds)}


def render_convoy(name, route, release=None, withdraw=None, duds=None):
    """Drives its route once, from the first point, ignoring contacts, then
    stops at the end. Unarmed units (trucks) are fine: no weapons check.
    release = (objective index, id) or None (drives at once)."""
    wv, wi, wu, ws = _withdraw(withdraw)
    dv, di, du, da = _duds(duds)
    points = ''.join('		convoyPath[%d, 0] = %.1f;\n		convoyPath[%d, 1] = %.1f;\n' % (k, x, k, y)
                     for k, (x, y) in enumerate(route))
    if release:
        when = 'objective %d (%s) succeeds' % release
        start = '		released = false;\n'
        check = '''		if ((not released) and (checkObjectiveStatus(%d) == 1)) then
			released = true;
		endif;
''' % release[0]
    else:
        when, start, check = 'the mission starts', '		released = true;\n', ''
    return """// %(name)s: generated by scripts/build_mission.py. Waits until %(when)s,
// then drives its route of %(n)d points once, ignoring contacts, and stops
// at the end.%(wnote)s
fsm %(name)s;
	var
		static boolean			released;
		static PatrolState		convoyState;
		static PatrolPath			convoyPath;
%(wv)s%(dv)s
function init;
	code
%(start)s%(patrol)s%(points)s%(wi)s%(di)sendfunction;

function update : integer;
	code
%(wu)s%(check)s		return(0);
endfunction;

%(ws)sstate drive;
	code
		update;
		corePatrol(convoyState, convoyPath, -1);
		trans arrived;
endstate;

state arrived;
	code
		update;
endstate;

state start;
	code
		update;
		if (released) then
			trans drive;
		endif;
endstate;

endfsm.
""" % {'name': name, 'when': when, 'n': len(route), 'start': start, 'check': check,
       'patrol': _patrol('convoyState', len(route)), 'points': points,
       'wv': wv, 'wi': wi, 'wu': wu, 'ws': ws, 'wnote': _wnote(withdraw),
       'dv': dv, 'di': di, 'du': du, 'da': da, 'dnote': _dnote(duds)}


def render_autoplay(name, objectives):
    """Plays the primary objectives in order: moves to an area, attacks a
    building (by its map cell), guards where a group of units is until it
    is destroyed. Test only."""
    # the primaries, and any secondary a primary waits on (through after)
    by_id = {o['id']: o for o in objectives}
    needed = set()
    for o in objectives:
        if not o['secondary']:
            a = o['after']
            while a and a not in needed:
                needed.add(a)
                a = by_id[a]['after']
    # a protect objective succeeds when the one it waits on does: nothing to play
    steps = [o for o in objectives if (not o['secondary'] or o['id'] in needed) and o['kind'] != 'protect']
    if not steps:
        raise SpecError('autoplay has nothing to play: every primary objective is protect')
    if len(steps) + AUTOPLAY_FIXED_STATES > MAX_FSM_STATES:
        raise SpecError('autoplay plays at most %d objectives (one ABL state each, %d states per script); '
                        'this mission has %d to play' % (MAX_FSM_STATES - AUTOPLAY_FIXED_STATES,
                                                         MAX_FSM_STATES, len(steps)))
    # one state per objective, the first named start: an order that has
    # finished is skipped when its state runs again (ablxstmt.cpp), so a
    # state can chain orders (walk, then attack; capture one unit, then the
    # next), and coming back from the attack state resumes where it was
    name_of = lambda k: 'start' if k == 0 else 's%d' % k  # noqa: E731
    states, checks, inits = [], [], []
    for k, o in enumerate(steps):
        nxt = name_of(k + 1) if k + 1 < len(steps) else 'done'
        px, py = o['x'], o['y']
        if o['kind'] == 'destroy_units':
            # a wave that marches on one objective's area comes to the
            # player there: wait for it at that area, rather than walking to
            # where it started and maybe passing it on the way
            marches = {p['target'] for p in o['targets']}
            if all(p['brain'] == 'wave' for p in o['targets']) and len(marches) == 1:
                area = by_id.get(marches.pop())
                if area:
                    px, py = area['x'], area['y']
        inits.append('		point%d[0] = %.1f;\n		point%d[1] = %.1f;\n		point%d[2] = 0;' % (k, px, k, py, k))
        if o['kind'] == 'reach':
            # a one-point patrol with the attack state, as the wave brain
            # marches: a plain move ignores enemies, and a lance walking
            # home under fire without shooting back can be lost
            inits.append('		patrolState%d[0] = PATROL_TYPE_LINEAR;\n		patrolState%d[1] = 1;\n'
                         '		patrolState%d[2] = 1;\n		patrolState%d[3] = PATROL_DIRECTION_FORWARD;\n'
                         '		patrolState%d[4] = -1;\n		patrolState%d[5] = -1;\n		patrolState%d[6] = %s;\n'
                         '		patrolPath%d[0, 0] = %.1f;\n		patrolPath%d[0, 1] = %.1f;'
                         % (k, k, k, k, k, k, k, CRITERIA, k, o['x'], k, o['y']))
            order = ('		corePatrol(patrolState%d, patrolPath%d, AttackStateHandle);\n'
                     '		resetOrders(1);\n		trans %s;' % (k, k, nxt))
            checks.append('		if ((stage == %d) and (checkObjectiveStatus(%d) == 1)) then\n'
                          '			stage = %d;\n			trans %s;\n		endif;' % (k, o['index'], k + 1, nxt))
        elif o['kind'] in BUILDING_KINDS:
            # the building's part id from the catalogue's dump; the cell
            # formula (older catalogues) names nothing for some buildings
            target = (str(o['part_id']) if o.get('part_id') is not None
                      else 'getTerrainObjectPartID(%d, %d)' % (o['row'], o['col']))
            # walk to a known-passable point near it first: an attack order
            # turns to the target but does not close in on one out of range
            # (MechWarrior::coreAttack), and a move to the building's own
            # centre ends at once (it is inside its footprint).
            # Obliterate: an attack on a disabled object (a neutral building
            # can be) otherwise counts as done at once (TacticalOrder::status)
            ax, ay = o.get('approach') or (o['x'], o['y'])
            inits.append('		approach%d[0] = %.1f;\n		approach%d[1] = %.1f;\n		approach%d[2] = 0;'
                         % (k, ax, k, ay, k))
            act = ('coreCapture(%s, 0)' % target if o['kind'] == 'capture_building'
                   else 'coreAttack(%s, TACORDER_PARAM_PURSUE + TACORDER_PARAM_OBLITERATE)' % target)
            order = ('		coreMoveTo(approach%d, 0);\n		%s;\n'
                     '		resetOrders(1);\n		trans %s;' % (k, act, nxt))
            # move on as soon as the objective succeeds: a destroyed building
            # no longer exists, so the attack order would find nothing and
            # fall back to fighting whatever enemy is near
            checks.append('		if ((stage == %d) and (checkObjectiveStatus(%d) == 1)) then\n'
                          '			stage = %d;\n			trans %s;\n		endif;' % (k, o['index'], k + 1, nxt))
        elif o['kind'] == 'capture_units':
            # one capture order per unit, by part id, in turn
            order = ''.join('		coreCapture(%d, 0);\n' % p['part_id'] for p in o['targets'])
            order += '		resetOrders(1);\n		trans %s;' % nxt
            checks.append('		if ((stage == %d) and (checkObjectiveStatus(%d) == 1)) then\n'
                          '			stage = %d;\n			trans %s;\n		endif;' % (k, o['index'], k + 1, nxt))
        else:
            # destroy_units, drive_off: hold where they are, or come
            order = '		coreGuard(point%d, -1, AttackStateHandle);\n		resetOrders(1);' % k
            checks.append('		if ((stage == %d) and (checkObjectiveStatus(%d) == 1)) then\n'
                          '			stage = %d;\n			trans %s;\n		endif;' % (k, o['index'], k + 1, nxt))
        states.append('state %s;\n	code\n		stage = %d;\n		update;\n%s\nendstate;\n' % (name_of(k), k, order))
    last = len(steps) - 1
    decls = ''.join('		static WorldPosition		point%d;\n' % k for k in range(len(steps)))
    decls += ''.join('		static WorldPosition		approach%d;\n' % k
                     for k, o in enumerate(steps) if o['kind'] in BUILDING_KINDS)
    decls += ''.join('		static PatrolState		patrolState%d;\n		static PatrolPath		patrolPath%d;\n' % (k, k)
                     for k, o in enumerate(steps) if o['kind'] == 'reach')
    return """// %(name)s: generated by scripts/build_mission.py, test only (build
// with --autoplay): the player's units play the primary objectives.
fsm %(name)s;
	var
%(decls)s		static integer			stage;
		static integer			AttackStateHandle;
		static integer			numFunctionalWeapons;
		static integer[20]		weaponList;

function init;
	code
%(inits)s
		stage = 0;
		setTargetPriority(0, TARGET_PRIORITY_CURTARGET, -1, 1000, %(crit)s);
		setTargetPriority(1, TARGET_PRIORITY_MOVER, 0, 1500, %(crit)s);
		setTargetPriority(2, TARGET_PRIORITY_NONE, 0, 0, 0);
		AttackStateHandle = getStateHandle("attack");
endfunction;

function update : integer;
	code
		numFunctionalWeapons = getWeapons(weaponList, 1);
		if (numFunctionalWeapons == 0) then
			trans noWeapons;
		endif;
%(checks)s
		return(0);
endfunction;

state noWeapons;
	code
		corePower(false);
endstate;

state attack;
	code
		update;
		coreAttack(0, TACORDER_PARAM_PURSUE);
		resetOrders(1);
		transBack;
endstate;

%(states)s
state done;
	code
		update;
		coreGuard(point%(last)d, -1, AttackStateHandle);
		resetOrders(1);
endstate;

endfsm.
""" % {'name': name, 'decls': decls, 'inits': '\n'.join(inits), 'crit': CRITERIA,
       'checks': '\n'.join(checks), 'states': '\n'.join(states), 'last': max(last, 0)}


def _lerp(start, end):
    # ABL reads no "- -": the sign goes with the number
    return '%.3f + (%s %s %.3f) * u' % (start, end, '-' if start >= 0 else '+', abs(start))


def _toward(a, b, f0, k):
    # a + (b - a) * (u - f0) * k, the sign with the number (ABL reads no "- -")
    return '%.3f %s %.4f * (u - %.4f)' % (a, '-' if b < a else '+', abs(b - a) * k, f0)


def _staged_frame(vals, fov):
    """A staged shot's camera from its six values (ABL expressions) and fov."""
    return (['cutPos[0] = %s;' % vals[0], 'cutPos[1] = %s;' % vals[1], 'cutPos[2] = %s;' % vals[2],
             'cutCam[0] = %s;' % vals[3], 'cutCam[1] = %s;' % vals[4], 'cutCam[2] = %s;' % vals[5]] +
            (['setCameraZoom(%s);' % fov] if fov is not None else []))


STAGED_VALUES = ('x', 'y', 'h', 'tilt', 'yaw', 'dist')


def render_staged(c):
    """A staged shot's frame at u (0 to 1, not eased): straight lines
    between its keys, as direct.py's paths are; the last key held."""
    keys, secs = c['keys'], c['seconds']
    # u past 1 (a shot held on under the last fade) stays on the last key
    lines = _if('u > 1.0', ['u = 1.0;']) + ['u = u * u * (3.0 - 2.0 * u);'] if c['ease'] else []
    for i, (a, b) in enumerate(zip(keys, keys[1:])):
        f0, f1 = a['t'] / secs, b['t'] / secs
        k = 1.0 / (f1 - f0)
        vals = [_toward(a[n], b[n], f0, k) for n in STAGED_VALUES]
        fov = _toward(a['fov'], b['fov'], f0, k) if a['fov'] is not None else None
        cond = 'u < %.4f' % f1 if i == 0 else '(u >= %.4f) and (u < %.4f)' % (f0, f1)
        lines += _if(cond, _staged_frame(vals, fov))
    last = keys[-1]
    hold = _staged_frame(['%.3f' % last[n] for n in STAGED_VALUES],
                         '%.3f' % last['fov'] if last['fov'] is not None else None)
    lines += _if('u >= %.4f' % (last['t'] / secs), hold) if len(keys) > 1 else hold
    return lines + _follow(c) + ['setCameraPosition(cutPos);', 'setCameraRotation(cutCam);']


def _point_lines(value, into):
    return ['%s[0] = %.3f;' % (into, value[0]), '%s[1] = %.3f;' % (into, value[1]), '%s[2] = 0.0;' % into]


def _find(actor, into, lance, near=None):
    """An actor's place into an ABL real[3]. The lance is its living unit
    nearest the point in `near` (cutLead from then on); with none alive,
    its first."""
    kind, value = actor
    if kind == 'point':
        return _point_lines(value, into)
    if kind == 'lance':
        pick = []
        for pid in lance:
            pick += _if('objectStatus(%d) == 0' % pid,
                        ['cutD = distanceToPosition(%d, %s);' % (pid, near)] +
                        _if('cutD < cutBest', ['cutBest = cutD;', 'cutLead = %d;' % pid]))
        return (['cutLead = %d;' % lance[0], 'cutBest = 1000000.0;'] + pick +
                ['getObjectPosition(cutLead, %s);' % into])
    return ['getObjectPosition(%s, %s);' % ('cutFoe' if kind == 'contact' else value, into)]


def _meet(s, lance):
    """A followed shot's subject (cutSubj) and the yaw of its front
    (cutAxis), found once as it starts."""
    if not s.get('on'):
        return []
    pair = [(s['on'], 'cutSubj'), (s['front'], 'cutSide')]
    pair.sort(key=lambda a: a[0][0] == 'lance')     # the lance is found from the other
    # cutDir: the unit vector from the subject to its front
    return (_find(*pair[0], lance) + _find(*pair[1], lance, near=pair[0][1]) +
            ['cutAxis = getCameraYaw(cutSubj, cutSide);', 'cutDir[0] = cutSide[0] - cutSubj[0];',
             'cutDir[1] = cutSide[1] - cutSubj[1];', 'cutD = sqrt(cutDir[0] * cutDir[0] + cutDir[1] * cutDir[1]);'] +
            _if('cutD > 0.0', ['cutDir[0] = cutDir[0] / cutD;', 'cutDir[1] = cutDir[1] / cutD;']))


def _follow(s, pose=False):
    """A followed shot's frame: its keys' yaw from the subject's front, its
    look-at point the subject's, which moves (a held pose's does not)."""
    if not s['on']:
        return []
    kind, value = s['on']
    lines = []
    if not pose and kind != 'point':
        who = {'contact': 'cutFoe', 'lance': 'cutLead'}.get(kind, value)
        lines = ['getObjectPosition(%s, cutSubj);' % who]
    lines += ['cutD = cutPos[0];',
              'cutPos[0] = cutSubj[0] + cutPos[0] * cutDir[1] + cutPos[1] * cutDir[0];',
              'cutPos[1] = cutSubj[1] + cutPos[1] * cutDir[1] - cutD * cutDir[0];',
              'cutCam[1] = cutCam[1] + cutAxis;']
    lift = s['lift']
    if lift and kind == 'object' and value == lift['part_id']:
        # the camera looks at the ship, not at where she stood
        lines.append('cutPos[2] = cutPos[2] + %s;' % ('%.3f' % lift['start'] if pose else 'cutLift'))
    return lines


def _raise(s):
    """A shot's lift this frame (cutE): slow off the ground, gathering."""
    lift = s['lift']
    if not lift:
        return []
    # t squared from where a run up from the ground would have reached from
    f = math.sqrt(min(lift['start'], lift['to']) / max(lift['start'], lift['to']))
    a, b = (f, 1.0) if lift['to'] >= lift['start'] else (1.0, f)
    top = max(lift['start'], lift['to'])
    lines = ['u = cutE / %.3f;' % s['seconds']] + _if('u > 1.0', ['u = 1.0;'])
    lines += ['u = %s;' % _lerp(a, '%.5f' % b), 'cutLift = %.3f * u * u;' % top]
    return lines + ['setObjectLift(%d, cutLift, %d);' % (lift['part_id'], lift['effect'])]


def render_shot(c):
    """A cut's frame at u (0 to 1, eased): a fly-in from high over its point
    to the view the cut started from; a look circling its point."""
    if c['kind'] == 'fly_in':
        tilt = _lerp(c['tilt'], 'cutRot[0]') if c['tilt'] is not None else 'cutRot[0]'
        lines = ['cutPos[0] = %s;' % _lerp(c['x'], 'cutView[0]'), 'cutPos[1] = %s;' % _lerp(c['y'], 'cutView[1]'),
                 'cutPos[2] = cutView[2];', 'cutCam[0] = %s;' % tilt,
                 'cutCam[1] = cutRot[1] - %.3f * (1.0 - u);' % c['orbit'],
                 'cutCam[2] = %s;' % _lerp(c['altitude'], 'cutRot[2]')]
    else:
        tilt = '%.3f' % c['tilt'] if c['tilt'] is not None else 'cutRot[0]'
        lines = ['cutPos[0] = %.3f;' % c['x'], 'cutPos[1] = %.3f;' % c['y'], 'cutPos[2] = cutView[2];',
                 'cutCam[0] = %s;' % tilt, 'cutCam[1] = cutRot[1] + %.3f * u;' % c['orbit'],
                 'cutCam[2] = %.3f;' % c['altitude']]
    return lines + ['setCameraPosition(cutPos);', 'setCameraRotation(cutCam);']


def _if(cond, then, other=None):
    """ABL if lines, the bodies a tab deeper than the if."""
    def deeper(lines):
        return ['\t' + line for line in lines]
    return (['if (%s) then' % cond] + deeper(then) + (['else'] + deeper(other) if other else []) +
            ['endif;'])


CUT_STATICS = [('integer', 'cutPlaying'), ('integer', 'cutStatus'), ('integer', 'cutVR'), ('integer', 'cutShot'),
               ('real', 'cutStart'),
               ('real', 'cutFov'), ('real', 'u'), ('real', 'cutE'), ('real[3]', 'cutView'), ('real[3]', 'cutRot'), ('real[3]', 'cutPos'),
               ('real[3]', 'cutCam')]
# what only a cut that follows a subject, lifts a building or waits for an
# enemy needs
FOLLOW_STATICS = [('integer', 'cutLead'), ('integer', 'cutFoe'), ('integer', 'cutScan'), ('real', 'cutD'),
                  ('real', 'cutBest'), ('real', 'cutAxis'), ('real', 'cutLift'), ('real[3]', 'cutSubj'),
                  ('real[3]', 'cutSide'), ('real[3]', 'cutDir')]


# VR (INGAME-CUTSCENES.md, "VR"): a cut is the shot's first pose, held, with
# fades to and from black (the cut's vr_fade, seconds) between it and the
# player's view. Each step waits VR_WAIT longer than its fade: a fade asked
# for while one runs is ignored.
VR_FADE = 1.0
VR_WAIT = 0.1
BLACK = 4278190080  # 0xFF000000, as the stock scripts write it
FADE_OUT = 2.0      # an ending that stays black (end = "black"): its fade


def _fade(color, seconds):
    # execFadeToColor reads its time as a whole number (a stock
    # fadeToColor(0, 0.1) does nothing)
    return '%s(%d, %.1f);' % ('fadeToColor' if seconds == int(seconds) else 'quickFade', color, seconds)


def _after(c):
    return ['playWave("%s", 0);' % c['after']] if c['after'] else []


def render_pose(c):
    """A cut's first pose, held: a fly-in high over its point, a look at the
    circle's start, a staged shot's first key. The headset keeps its own
    field of view."""
    if c['kind'] == 'staged':
        key = c['keys'][0]
        return (_staged_frame(['%.3f' % key[n] for n in STAGED_VALUES], None) + _follow(c, pose=True) +
                ['setCameraPosition(cutPos);', 'setCameraRotation(cutCam);'])
    return ['u = 0.0;'] + render_shot(c)


def _by_shot(cases, n=1):
    """Lines for the shot playing (cutShot): cases[0] for shot n, and on;
    the last case is the else (an empty last case: no else)."""
    if len(cases) == 1:
        return cases[0]
    return _if('cutShot == %d' % n, cases[0], _by_shot(cases[1:], n + 1))


def enter_shot(s, n, lance=(), flat=True):
    """A shot's first frame, at the cut's begin or after a hard cut: the
    cinematic camera on for a staged shot and off for the others (a look or
    fly-in reads its height from the ground, cutView), and in the flat game
    the view's field of view back unless the shot sets its own."""
    staged = s['kind'] == 'staged'
    return (['cutShot = %d;' % n, 'setCinematicCamera(%s);' % ('true' if staged else 'false')] +
            (['setCameraZoom(cutFov);'] if flat and not (staged and s['keys'][0]['fov'] is not None) else []) +
            _meet(s, lance) + (['setObjectHidden(%d, true);' % p for p in lance] if s['aboard'] else []) + _voice(s))


def _clock_on(seconds):
    """The next shot's clock: on by exactly the last one's length, so no
    frame's overshoot is lost at a cut."""
    return ['cutStart = cutStart + %.3f;' % seconds, 'cutE = cutE - %.3f;' % seconds]


def _voice(c):
    return ['playWave("%s", 0);' % c['voice']] if c['voice'] else []


def render_vr_cut(c, restore, finish):
    """A cut in the headset, after its begin has faded to black (cutVR 1):
    the first shot's pose and the voice, faded in (2), each shot's pose held
    for its length (cutE from the shot's start), then black (3), the
    player's view faded in (4), done. Escape, once a fade is in, ends the
    cut. Shots are joined by a hard cut to the next pose, or (vr_join
    "fade") a fade to black (5) and in."""
    shots = c['shots']
    step = lambda n: ['cutVR = %d;' % n, 'cutStart = getCutTime;']
    fade_in = [_fade(0, c['vr_fade'])]
    black = [_fade(BLACK, c['vr_fade'])]
    wait = c['vr_fade'] + VR_WAIT
    enter = [enter_shot(s, n, c['lance'], flat=False) + render_pose(s) for n, s in enumerate(shots, 1)]
    # full size, also from the tabletop: switched in the black
    show = ['setCutView(true);'] + enter[0] + _voice(c) + fade_in + step(2)
    out = black + step(3)
    ready = 'cutE >= %.1f' % wait
    fade = c['vr_join'] == 'fade'
    holds = []
    for n, s in enumerate(shots, 1):
        hold = max(s['seconds'], wait)
        if n == len(shots):
            done = out
        else:
            done = black + step(5) if fade else enter[n] + _clock_on(hold)
        holds.append(_raise(s) + render_pose(s) + _if('cutE >= %.3f' % hold, done))
    if c['end'] == 'black':
        # the mission ends in the dark: the engine's countdown starts here
        back = finish + step(6)
    else:
        back = ['setCutView(false);'] + restore + fade_in + step(4)
    end = ['endMovieNow;', 'cutPlaying = 0;', 'cutVR = 0;'] + _after(c) + finish
    tail = _if('cutVR == 3', _if(ready, back), _if('cutVR == 4', _if(ready, end)) if c['end'] == 'view' else None)
    if fade and len(shots) > 1:
        # black after shot n (cutShot): shot n + 1's pose, faded in
        tail = _if('cutVR == 5', _if(ready, _by_shot([e + fade_in + step(2) for e in enter[1:]])), tail)
    # Escape waits for a fade in to finish; after a hard cut none runs
    skip = ready if fade or len(shots) == 1 else '(cutShot > 1) or (%s)' % ready
    return _if('cutVR == 1', _if(ready, show),
               _if('cutVR == 2', _if('forceMovieEnd == 1', _if(skip, out), _by_shot(holds)), tail))


def render_flat_cut(c, restore, finish):
    """A cut on a screen: its shots back to back (cutShot, cutE from the
    shot's start), a hard cut between them; the view given back after the
    last or on Escape."""
    shots = c['shots']
    over = 'cutE >= %.3f' % shots[-1]['seconds']
    if len(shots) > 1:
        over = '(cutShot == %d) and (%s)' % (len(shots), over)
    cuts = [_if('cutE >= %.3f' % s['seconds'], enter_shot(shots[n], n + 1, c['lance']) + _clock_on(s['seconds']))
            for n, s in enumerate(shots[:-1], 1)]
    frames = [_raise(s) + ['u = cutE / %.3f;' % s['seconds']] +
              (render_staged(s) if s['kind'] == 'staged' else
               (_if('u > 1.0', ['u = 1.0;']) if c['end'] == 'black' else []) +
               ['u = u * u * (3.0 - 2.0 * u);'] + render_shot(s))
              for s in shots]
    # the cuts first: the end is then tested on the shot that plays, so no
    # frame is drawn past its end
    if c['end'] == 'black':
        # the fade runs out as the last shot does, and the engine's countdown
        # (finish lets it go) then runs in the dark; the shot goes on under
        # the fade, and the picture stays its last
        last = shots[-1]['seconds']
        dark = '(cutShot == %d) and (cutE >= %.3f)' % (len(shots), max(0.0, last - FADE_OUT))
        out = _if('cutFade == 0', _if('(%s) or (forceMovieEnd == 1)' % dark,
                                      ['cutFade = 1;', 'fadeToColor(%d, %.1f);' % (BLACK, FADE_OUT)] + finish))
        # skipped, it fades on the shot it was in: no later shot, no later voice
        return (_if('cutFade == 0', _by_shot(cuts + [[]])) if cuts else []) + out + _by_shot(frames)
    return ((_by_shot(cuts + [[]]) if cuts else []) +
            _if('(%s) or (forceMovieEnd == 1)' % over, restore + ['endMovieNow;', 'cutPlaying = 0;'] + _after(c) + finish,
                _by_shot(frames)))


def _watch(c, start):
    """A contact cut's trigger: one enemy tested a frame (cutScan), in
    turn: alive, near the lance and seen by it."""
    foes = c['foes']
    pick = ['cutScan = cutScan + 1;'] + _if('cutScan > %d' % len(foes), ['cutScan = 1;'])
    for n, foe in enumerate(foes, 1):
        pick += _if('cutScan == %d' % n, ['cutFoe = %d;' % foe])
    near = ['getObjectPosition(cutFoe, cutSide);'] + _if(
        'distanceToPosition(%d, cutSide) < %.1f' % (PLAYER_TEAM, c['within']),
        _if('objectVisible(%d, cutFoe) == 1' % PLAYER_TEAM, start))
    return _if('cutPlaying == 0', pick + _if('objectStatus(cutFoe) == 0', near))


def render_cutscenes(cuts):
    """The cuts' declarations, init and code. One plays at a time
    (cutPlaying: its number); each plays once (cutDone<n>), and a finished
    cut costs one comparison a frame. On its first frame a cut reads the
    player's view (cutView, cutRot with its distance, cutFov) and turns on
    movie mode; when its time is up, or on Escape (ForceMovieEnd), it gives
    the view back exactly. An ending cut returns -1 from the mission's
    first frame of a result, which holds the engine's ending
    (Mission::update) until the cut is over, and cancels the cuts still
    waiting. In the headset, where the head is the camera, a cut is held
    views joined by fades (render_vr_cut), and nothing moves. ABL evaluates both sides of an "and", so each
    test is its own if, the cheap ones outside."""
    follows = any(c['foes'] or any(s.get('on') or s['lift'] for s in c['shots']) for c in cuts)
    statics = (CUT_STATICS + (FOLLOW_STATICS if follows else []) +
               ([('integer', 'cutFade')] if any(c['end'] == 'black' for c in cuts) else []) +
               [('integer', 'cutDone%d' % n) for n in range(1, len(cuts) + 1)])
    decls = ''.join('\t\tstatic %s\t\t%s;\n' % kv for kv in statics)
    inits = ''.join('\t\t%s = 0;\n' % name for typ, name in statics if typ == 'integer')
    endings = [n for n, c in enumerate(cuts, 1) if c['when'] in ENDINGS]
    waiting = [n for n, c in enumerate(cuts, 1) if c['when'] not in ENDINGS]
    code = []
    if endings:
        # the objectives as the engine judges them, once a frame while an
        # ending cut waits
        code += _if(' or '.join('(cutDone%d == 0)' % n for n in endings) if len(endings) > 1 else
                    'cutDone%d == 0' % endings[0], ['cutStatus = getObjectivesStatus;'])
    for n, c in enumerate(cuts, 1):
        ending = c['when'] in ENDINGS
        finish = ['cutDone%d = 1;' % n] + (['ScenarioResult = PLAYING;'] if ending else [])
        flat = enter_shot(c['shots'][0], 1, c['lance']) + _voice(c)
        begin = (['getCameraPosition(cutView);', 'getCameraRotation(cutRot);', 'cutRot[2] = getCameraAltitude;',
                  'cutFov = getCameraZoom;', 'SetMovieMode;'] +
                 _if('isVR', [_fade(BLACK, c['vr_fade']), 'cutVR = 1;'], flat) +
                 ['holdAction(%s);' % ('true' if c['held'] else 'false')] +
                 ['cutStart = getCutTime;', 'cutPlaying = %d;' % n] +
                 (['cutDone%d = 1;' % w for w in waiting] if ending else []))
        start = _if('cutPlaying == 0', begin)
        if ending:
            # hold the ending while the cut waits and plays
            start = _if('cutStatus == %d' % ENDINGS[c['when']], ['ScenarioResult = -1;'] + start)
        elif c['foes']:
            start = _watch(c, begin)
        elif c['index'] is not None:
            start = _if('checkObjectiveStatus(%d) == 1' % c['index'], start)
        code.append('// cut %d: %s, %s' % (n, c['when'], ', '.join(s['kind'].replace('_', '-') for s in c['shots'])))
        code += _if('cutDone%d == 0' % n, start)
        restore = ['setCameraPosition(cutView);', 'setCameraRotation(cutRot);', 'setCameraZoom(cutFov);']
        if any(s['aboard'] for s in c['shots']):
            restore += ['setObjectHidden(%d, false);' % p for p in c['lance']]
        # back on the ground: it is still in play there
        restore += ['setObjectLift(%d, 0.0, -1);' % p
                    for p in sorted({s['lift']['part_id'] for s in c['shots'] if s['lift']})]
        code += _if('cutPlaying == %d' % n, ['cutE = getCutTime - cutStart;'] +
                    _if('cutVR == 0', render_flat_cut(c, restore, finish), render_vr_cut(c, restore, finish)))
    return decls, inits, ''.join('\t\t%s\n' % line for line in code)


def render_script(mid, objectives=(), neutral=(), cutscenes=(), trains=()):
    """The mission's script. Neutral buildings start on no side (team -1); an
    objective's defect buildings change to the player's side (team 0) when it
    succeeds. Gates and turrets follow their control's team (code/gate.cpp,
    turret.cpp): a player-owned Gate Control opens its gates for the player,
    and a neutral Turret Control's turrets fire on no one."""
    turns = [o for o in objectives if o.get('defect')]
    decls = ''.join('\t\tstatic boolean\t\tdefected%d;\n' % o['index'] for o in turns)
    inits = ''.join('\t\tobjectChangeSides(%d, -1);\n' % b['part_id'] for b in neutral)
    inits += ''.join('\t\tdefected%d = false;\n' % o['index'] for o in turns)
    code = ''
    if cutscenes:
        cd, ci, code = render_cutscenes(cutscenes)
        decls, inits = decls + cd, inits + ci
    for o in turns:
        code += '\t\tif ((not defected%d) and (checkObjectiveStatus(%d) == 1)) then\n' % (o['index'], o['index'])
        code += '\t\t\tdefected%d = true;\n' % o['index']
        code += ''.join('\t\t\tobjectChangeSides(%d, 0);\n' % b['part_id'] for b in o['defect'])
        code += '\t\tendif;\n'
    for t in trains:
        if t['depart'] is None:
            continue
        decls += '\t\tstatic boolean\t\ttrainLeft%d;\n' % t['index']
        inits += '\t\ttrainLeft%d = false;\n' % t['index']
        code += '\t\tif ((not trainLeft%d) and (getTime >= %s)) then\n' % (t['index'], _f(float(t['depart'])))
        code += '\t\t\ttrainLeft%d = true;\n' % t['index']
        code += '\t\t\tsetTrainSpeed(%d, %s);\n' % (t['index'], _f(t['speed']))
        code += '\t\tendif;\n'
    return """// %s: mission script, generated by scripts/build_mission.py. Win and
// loss come from the objectives and the engine (all player units down).
module %s : integer;
	const
		#include_ "misconst.abi"
	var
		static integer		ScenarioResult;
%s
function init;
	code
		ScenarioResult = PLAYING;
%sendfunction;

	code
%s		return (ScenarioResult);
endmodule.
""" % (mid, mid, decls, inits, code)


def render_purchase(model, data):
    mechs = model['purchase'].get('mechs') or []
    pilots = model['purchase'].get('pilots') or []
    out = ['FITini', '', '[Components]', '', 'b AllComponents = False', '']
    if mechs:
        _source, comps = stock_components(data, mechs)
        # the stock list that names a mech need not cover its loadout, and a
        # mech is on sale only when all of it is listed (variantOnSale). So a
        # listed mech is always sold, Clan mechs too (stock lists name them
        # from mission 18 on but leave them salvage only)
        known = mechlab_components(data)
        listed = {int(c) for c in comps}
        for m in mechs:
            for c in loadout_components(data, m, known):
                if c not in listed:
                    listed.add(c)
                    comps.append(str(c))
        out += ['l Component%d = %s' % (i, c) for i, c in enumerate(comps)]
    out += ['', '[Mechs]', '']
    out += ['st Mech%d = %s' % (i, _str(mm)) for i, mm in enumerate(mechs)]
    out += ['', '[Pilots]', '']
    out += ['st Pilot%d = %s' % (i, _str(p)) for i, p in enumerate(pilots)]
    out += ['', 'FITend', '']
    return '\n'.join(out)


#---------------------------------------------------------------- build
def build(spec_text, data, catalogue, units, autoplay=False):
    """{relative path: text} for the mission, and the model."""
    model = resolve(load_spec(spec_text), catalogue, units)
    m = model['mission']
    mid = m['id']
    stock = data.read('missions/%s.fit' % m['map'])
    if stock is None:
        raise SpecError('no missions/%s.fit in the source data' % m['map'])
    if model['buildings']:
        types = data.path('objects/object2.pak')
        if not types:
            raise SpecError('[[building]]: no loose objects/object2.pak in the source data')
        with open(types, 'rb') as f:
            name_building_types(model['buildings'], pakfile.building_types(f.read()))
    files = {}
    if autoplay:
        for p in model['parts']:
            if p['side'] == 'player':
                p['brain'] = '%s_autoplay' % mid
    blocks = map_blocks(stock)
    if m.get('lighting'):
        light = data.read('missions/%s.fit' % m['lighting'])
        if light is None:
            raise SpecError('lighting: no missions/%s.fit in the source data' % m['lighting'])
        blocks = relight(blocks, light)
    files['data/missions/%s.fit' % mid] = render_fit(model, blocks)
    files['data/missions/%s.abl' % mid] = render_script(mid, model['objectives'], model['neutral'],
                                                               model['cutscenes'], model['trains'])
    files['data/missions/purchase_%s.fit' % mid] = render_purchase(model, data)
    ids = {o['id']: o for o in model['objectives']}
    for p in model['parts']:
        if p['side'] != 'enemy':
            continue
        name = '%s_%s' % (mid, brain_name(p))
        path = 'data/missions/warriors/%s.abl' % name
        if path in files:
            continue
        w = (ids[p['withdraw']]['index'], p['withdraw'], p['exit']) if p['withdraw'] else None
        d = (ids[p['duds']]['index'], p['duds']) if p['duds'] else None
        if p['brain'] == 'idle':
            files[path] = render_idle(name)
        elif p['brain'] == 'guard':
            files[path] = render_guard(name, withdraw=w, duds=d)
        elif p['brain'] == 'convoy':
            r = (ids[p['release']]['index'], p['release']) if p['release'] else None
            files[path] = render_convoy(name, p['route'], r, w)
        else:
            t = ids[p['target']]
            files[path] = render_wave(name, ids[p['release']]['index'], p['release'], t['x'], t['y'], w, d)
    try:
        files['data/missions/warriors/%s_autoplay.abl' % mid] = render_autoplay('%s_autoplay' % mid,
                                                                                model['objectives'])
    except SpecError:
        if autoplay:     # only a test run needs it
            raise
    return files, model


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--spec', required=True)
    ap.add_argument('--src-data', required=True)
    ap.add_argument('--catalogue', required=True, help='maps.json from scripts/map_catalogue.py')
    ap.add_argument('--out', required=True, help='game directory (or a staging one) to write into')
    ap.add_argument('--autoplay', action='store_true', help='test only: the player units play the objectives')
    ap.add_argument('--mod', action='append', default=[], metavar='DIR', help=MOD_HELP)
    args = ap.parse_args(argv)

    if not os.path.isfile(args.catalogue):
        print('build_mission: no catalogue %s (scripts/map_catalogue.py makes it)' % args.catalogue,
              file=sys.stderr)
        return 2
    data = vc.DataTree([args.src_data])
    with open(args.catalogue) as f:
        catalogue = {e['name'].lower(): e for e in json.load(f)}
    with open(args.spec) as f:
        spec_text = f.read()
    try:
        files, model = build(spec_text, data, catalogue, all_units(data, args.mod), args.autoplay)
    except SpecError as e:
        print('build_mission: %s: %s' % (args.spec, e), file=sys.stderr)
        return 2
    mapname = model['mission']['map']
    pak = data.path('missions/%s.pak' % mapname)
    if not pak:
        print('build_mission: no loose missions/%s.pak in %s (give the source data, mc2srcdata)'
              % (mapname, args.src_data), file=sys.stderr)
        return 2
    for rel, text in files.items():
        path = os.path.join(args.out, *rel.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', newline='\n') as f:
            f.write(text)
    mid = model['mission']['id']
    out_pak = os.path.join(args.out, 'data', 'missions', '%s.pak' % mid)
    if model['buildings']:
        with open(pak, 'rb') as f:
            placed = pakfile.add_objects(f.read(), model['buildings'])
        with open(out_pak, 'wb') as f:
            f.write(placed)
    else:
        shutil.copyfile(pak, out_pak)
    print('build_mission: %s: %d files into %s' % (mid, len(files) + 1, args.out))
    return vc.main(['--root', args.out, '--root', args.src_data, '--mission', mid])


if __name__ == '__main__':
    sys.exit(main())
