#!/usr/bin/env python3
"""Tests for scripts/map_poi.py on a made-up catalogue entry and area dump.

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import map_poi as mp  # noqa: E402


def obj(name, x, y, kind='building', team=1):
    return {'kind': kind, 'type': 1, 'class': 0, 'team': team, 'x': x, 'y': y,
            'row': 0, 'col': 0, 'name': name}


def start(x, y, team=1, player=False, offmap=False):
    return {'x': x, 'y': y, 'team': team, 'player': player, 'offmap': offmap,
            'unit': 'Hunchback', 'object': 1}


ENTRY = {
    'name': 'made_up', 'side': 2000.0, 'dumped': True,
    'objects': [
        # a base: three buildings and a turret close together
        obj('Headquarters', 100, 100), obj('Barracks', 200, 100), obj('Fuel Tank', 150, 200),
        obj('Laser Turret', 250, 150, kind='turret'),
        # a wall near it: never part of a point
        obj('Concrete Wall', 300, 300), obj('Concrete Wall', 340, 300),
        # two huts on their own, far from each other: dropped
        obj('Hut', -900, -900), obj('Hut', 900, -900),
        # one resource building on its own: kept, it is something to capture
        obj('Resource Building', -800, 800, team=-1),
    ],
    'starts': [start(-500, -500, team=0, player=True), start(-460, -520, team=0, player=True),
               start(120, 160), start(990, 990, offmap=True)],
    'nav': [{'x': 0.0, 'y': 600.0}],
}


class Points(unittest.TestCase):
    def setUp(self):
        self.pois = mp.find_pois(ENTRY)
        self.by_kind = {}
        for p in self.pois:
            self.by_kind.setdefault(p['kind'], []).append(p)

    def test_buildings_close_together_make_one_site(self):
        sites = self.by_kind['site']
        base = [s for s in sites if 'Headquarters' in s['names']]
        self.assertEqual(len(base), 1)
        self.assertEqual(base[0]['buildings'], 3)
        self.assertEqual(base[0]['turrets'], 1)
        self.assertEqual(base[0]['team'], 1)
        self.assertAlmostEqual(base[0]['x'], 175.0)
        self.assertAlmostEqual(base[0]['y'], 137.5)

    def test_walls_and_lone_huts_are_not_points(self):
        for s in self.by_kind['site']:
            self.assertNotIn('Concrete Wall', s['names'])
            self.assertNotIn('Hut', s['names'])

    def test_a_lone_notable_building_is_kept(self):
        lone = [s for s in self.by_kind['site'] if 'Resource Building' in s['names']]
        self.assertEqual(len(lone), 1)
        self.assertEqual(lone[0]['buildings'], 1)

    def test_starts_group_and_off_map_starts_are_left_out(self):
        starts = self.by_kind['start']
        self.assertEqual(len(starts), 2)
        player = [s for s in starts if s['player']]
        self.assertEqual(len(player), 1)
        self.assertEqual(player[0]['units'], 2)
        # a start's own position is known-passable ground, so it is the anchor
        self.assertIn(player[0]['anchor'], ([-500, -500], [-460, -520]))

    def test_a_site_takes_a_start_inside_it_as_its_anchor(self):
        base = [s for s in self.by_kind['site'] if 'Headquarters' in s['names']][0]
        self.assertEqual(base['anchor'], [120, 160])

    def test_nav_markers_are_points(self):
        self.assertEqual(len(self.by_kind['nav']), 1)

    def test_ids_are_unique_and_stable(self):
        ids = [p['id'] for p in self.pois]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertEqual(ids, [p['id'] for p in mp.find_pois(ENTRY)])


class StraightLinks(unittest.TestCase):
    def test_every_pair_has_a_distance(self):
        pois = [{'id': 'a', 'x': 0, 'y': 0}, {'id': 'b', 'x': 300, 'y': 400}, {'id': 'c', 'x': 0, 'y': 10}]
        links = mp.straight_links(pois)
        self.assertEqual(len(links), 3)
        ab = [k for k in links if {k['a'], k['b']} == {'a', 'b'}][0]
        self.assertAlmostEqual(ab['distance'], 500.0)
        self.assertIsNone(ab['reachable'])


# A 6 x 4 cell map, cell 100 units, cell (0, 0) centred on (50, 350).
#   area 0 | area 1 | blocked | area 2
# Areas 0 and 1 join by an open door; 1 and 2 by a closed one (a gate).
# Area 3 is a single cell with no door: an island.
AREA_LOG = """noise
[AREAMAP] made_up level=0 width=6 height=4 cell=100.000000 x0=50.000000 y0=350.000000 areas=4 doors=2
[AREA] 0 type=0 open=1 offmap=0 team=-1
[AREA] 1 type=0 open=1 offmap=0 team=-1
[AREA] 2 type=0 open=1 offmap=0 team=-1
[AREA] 3 type=0 open=1 offmap=0 team=-1
[DOOR] 0 row=0 col=1 len=2 dir=1 a0=0 a1=1 open=1 team=-1
[DOOR] 1 row=0 col=3 len=2 dir=1 a0=1 a1=2 open=0 team=1
[AREAROW] 0 0*2 1*1 -1*1 2*2
[AREAROW] 1 0*2 1*1 -1*1 2*2
[AREAROW] 2 0*2 1*1 -1*3
[AREAROW] 3 -1*5 3*1
[AREAMAP-END] rows=4
"""


class Areas(unittest.TestCase):
    def setUp(self):
        self.areas = mp.parse_areas(AREA_LOG)

    def test_the_grid_is_read(self):
        self.assertEqual((self.areas.width, self.areas.height), (6, 4))
        self.assertEqual(self.areas.area_at(50, 350), 0)
        self.assertEqual(self.areas.area_at(250, 350), 1)
        self.assertEqual(self.areas.area_at(350, 350), -1)
        self.assertEqual(self.areas.area_at(550, 50), 3)
        self.assertIsNone(self.areas.area_at(5000, 5000))

    def test_a_short_dump_is_refused(self):
        self.assertIsNone(mp.parse_areas(AREA_LOG.replace('[AREAROW] 3 -1*5 3*1\n', '')))
        self.assertIsNone(mp.parse_areas('nothing here'))

    def test_the_nearest_passable_cell(self):
        # (350, 150) is blocked; the nearest passable cell centre is (250, 150)
        self.assertEqual(self.areas.passable_near(350, 150), (250.0, 150.0))
        self.assertEqual(self.areas.passable_near(50, 350), (50.0, 350.0))

    def test_open_doors_join_areas_and_closed_ones_only_when_asked(self):
        self.assertEqual(self.areas.reach(0, 1), 'open')
        self.assertEqual(self.areas.reach(0, 2), 'gated')
        self.assertEqual(self.areas.reach(0, 3), 'no')
        self.assertEqual(self.areas.reach(2, 2), 'open')

    def test_path_length_goes_through_the_door(self):
        # (50, 350) to (250, 150): straight line 283; by the door at cells
        # (0..1, 1/2) the walk is longer than the straight line, never shorter
        d = self.areas.path_length((50, 350), (250, 150))
        self.assertGreaterEqual(d, 282.0)
        self.assertLess(d, 600.0)
        self.assertIsNone(self.areas.path_length((50, 350), (550, 50)))

    def test_links_take_reachability_and_path_from_the_areas(self):
        pois = [{'id': 'a', 'x': 50, 'y': 350, 'anchor': [50, 350]},
                {'id': 'b', 'x': 350, 'y': 150, 'anchor': None},     # blocked centre
                {'id': 'c', 'x': 550, 'y': 350, 'anchor': None},
                {'id': 'd', 'x': 550, 'y': 50, 'anchor': None}]
        mp.anchor_pois(pois, self.areas)
        self.assertEqual(pois[1]['anchor'], [250.0, 150.0])
        links = {(k['a'], k['b']): k for k in mp.area_links(pois, self.areas)}
        self.assertEqual(links[('a', 'b')]['reachable'], 'open')
        self.assertIsNotNone(links[('a', 'b')]['path'])
        self.assertEqual(links[('a', 'c')]['reachable'], 'gated')
        self.assertEqual(links[('a', 'd')]['reachable'], 'no')
        self.assertIsNone(links[('a', 'd')]['path'])


class Starts(unittest.TestCase):
    def test_start_candidates_respect_distance_and_reachability(self):
        areas = mp.parse_areas(AREA_LOG)
        # target in area 1; ask for a start 150 to 400 units of walking away
        picks = mp.start_candidates(areas, (250, 350), 150, 400)
        self.assertTrue(picks)
        for x, y, d in picks:
            self.assertEqual(areas.reach(areas.area_at(x, y), 1), 'open')
            self.assertTrue(150 <= d <= 400)
        # nothing can walk to the island
        self.assertEqual(mp.start_candidates(areas, (550, 50), 50, 400), [])


def open_field(width, height, blocked=()):
    """An area dump of one open area, cell 100, with some cells blocked."""
    lines = ['[AREAMAP] field level=0 width=%d height=%d cell=100.000000 x0=50.000000 y0=%d.000000 '
             'areas=1 doors=0' % (width, height, height * 100 - 50),
             '[AREA] 0 type=0 open=1 offmap=0 team=-1']
    for r in range(height):
        lines.append('[AREAROW] %d %s' % (r, ' '.join(
            '%d*1' % (-1 if (r, c) in blocked else 0) for c in range(width))))
    lines.append('[AREAMAP-END] rows=%d' % height)
    return mp.parse_areas('\n'.join(lines))


class Pairs(unittest.TestCase):
    def setUp(self):
        # 40 x 40 cells of 100: one site in the middle, a turret beside it
        self.areas = open_field(40, 40, blocked={(5, 5)})
        self.entry = {'name': 'field', 'side': 4000.0, 'objects': [
            obj('Headquarters', 2050, 2050), obj('Barracks', 2150, 2050), obj('Depot', 2050, 2150),
            obj('Laser Turret', 2450, 2050, kind='turret')], 'starts': [], 'nav': []}
        self.pois = mp.find_pois(self.entry)
        mp.anchor_pois(self.pois, self.areas)

    def test_clear_ground_needs_every_cell_around(self):
        self.assertTrue(mp.clear_ground(self.areas, 2050, 2050, 3))
        # cell (5, 5) is blocked: centre (550, 3450)
        self.assertFalse(mp.clear_ground(self.areas, 650, 3450, 2))
        # too near the edge of the map
        self.assertFalse(mp.clear_ground(self.areas, 50, 50, 2))

    def test_pairs_keep_their_distance_and_stay_clear_of_turrets(self):
        pairs = mp.start_pairs(self.entry, self.pois, self.areas, lo=800, hi=1500,
                               turret_gap=700, per_target=4)
        self.assertTrue(pairs)
        self.assertLessEqual(len(pairs), 4)
        for p in pairs:
            self.assertTrue(800 <= p['walk'] <= 1500)
            self.assertGreaterEqual(mp._dist(p['player'][0], p['player'][1], 2450, 2050), 700)
            self.assertTrue(mp.clear_ground(self.areas, p['player'][0], p['player'][1], mp.PLAYER_CLEAR))
            self.assertTrue(mp.clear_ground(self.areas, p['enemy'][0], p['enemy'][1], mp.ENEMY_CLEAR))

    def test_pairs_for_one_target_come_from_different_sides(self):
        pairs = mp.start_pairs(self.entry, self.pois, self.areas, lo=800, hi=1500,
                               turret_gap=0, per_target=4)
        self.assertEqual(len(pairs), 4)
        ex, ey = pairs[0]['enemy']
        quadrants = {(p['player'][0] > ex, p['player'][1] > ey) for p in pairs}
        self.assertGreaterEqual(len(quadrants), 3)

    def test_the_same_input_gives_the_same_pairs(self):
        a = mp.start_pairs(self.entry, self.pois, self.areas, lo=800, hi=1500)
        b = mp.start_pairs(self.entry, self.pois, self.areas, lo=800, hi=1500)
        self.assertEqual(a, b)

    def test_a_pair_has_a_place_for_bystanders_a_walk_from_the_enemy(self):
        # a field big enough for the walk: 100 x 100 cells, the same site in its middle
        areas = open_field(100, 100)
        entry = {'name': 'field', 'side': 10000.0, 'objects': [
            obj('Headquarters', 5050, 5050), obj('Barracks', 5150, 5050), obj('Depot', 5050, 5150),
            obj('Laser Turret', 5450, 5050, kind='turret')], 'starts': [], 'nav': []}
        pois = mp.find_pois(entry)
        mp.anchor_pois(pois, areas)
        pairs = mp.start_pairs(entry, pois, areas, lo=800, hi=1500, turret_gap=300, per_target=4)
        self.assertTrue(pairs)
        # far enough that the two do not read as one camp
        self.assertGreaterEqual(mp.NPC_GAP, 1800.0)
        for p in pairs:
            self.assertIsNotNone(p['npc'])
            nx, ny = p['npc']
            walk = areas.path_length((nx, ny), tuple(p['enemy']))
            self.assertTrue(mp.NPC_NEAR <= walk <= mp.NPC_FAR)
            self.assertGreaterEqual(mp._dist(nx, ny, p['enemy'][0], p['enemy'][1]), mp.NPC_GAP)
            self.assertGreaterEqual(mp._dist(nx, ny, p['player'][0], p['player'][1]), mp.NPC_FROM_PLAYER)
            self.assertGreaterEqual(mp._dist(nx, ny, 5450, 5050), 300)
            self.assertTrue(mp.clear_ground(areas, nx, ny, mp.ENEMY_CLEAR))

    def test_the_fit_file_gives_six_numbers_with_bystanders_and_four_without(self):
        pairs = [{'player': [1.0, 2.0], 'enemy': [3.0, 4.0], 'npc': [5.0, 6.0], 'walk': 9.0, 'target': 'a'},
                 {'player': [1.0, 2.0], 'enemy': [3.0, 4.0], 'npc': None, 'walk': 9.0, 'target': 'a'}]
        text = mp.render_starts_fit([('m', pairs, [], [])])
        self.assertIn('st Start0 = "1.0,2.0,3.0,4.0,5.0,6.0"', text)
        self.assertIn('st Start1 = "1.0,2.0,3.0,4.0"', text)

    def test_civilian_spots_are_clear_ground_by_the_sites_and_apart(self):
        entry = dict(self.entry)
        entry['objects'] = self.entry['objects'] + [
            obj('Farm', 3050, 950), obj('Barn', 3150, 950), obj('Silo', 3050, 1050)]
        pois = mp.find_pois(entry)
        mp.anchor_pois(pois, self.areas)
        spots = mp.civilian_spots(pois, self.areas)
        self.assertEqual(len(spots), 2)
        for x, y in spots:
            self.assertTrue(mp.clear_ground(self.areas, x, y, mp.SPOT_CLEAR))
        (ax, ay), (bx, by) = spots
        self.assertGreaterEqual(mp._dist(ax, ay, bx, by), mp.SPOT_GAP)
        self.assertEqual(len(mp.civilian_spots(pois, self.areas, limit=1)), 1)
        # the headquarters has a turret beside it: nobody waits there
        safe = mp.civilian_spots(pois, self.areas, turrets=[(2450, 2050)])
        self.assertEqual(len(safe), 1)
        self.assertGreaterEqual(mp._dist(safe[0][0], safe[0][1], 2450, 2050), 900.0)

    def test_the_fit_file_lists_a_maps_spots(self):
        pairs = [{'player': [1.0, 2.0], 'enemy': [3.0, 4.0], 'npc': None, 'walk': 9.0, 'target': 'a'}]
        text = mp.render_starts_fit([('m', pairs, [[10.0, 20.0], [30.0, -40.0]], []), ('n', pairs, [], [])])
        self.assertIn('l NumSpots = 2', text)
        self.assertIn('st Spot1 = "30.0,-40.0"', text)
        self.assertIn('l NumSpots = 0', text)

    def test_demolition_targets_are_buildings_the_stock_missions_destroy(self):
        entry = {'objects': [
            {'kind': 'building', 'name': 'Ammo Dump', 'x': -1130.666504, 'y': 704.0, 'row': 166, 'col': 123, 'team': -1},
            {'kind': 'building', 'name': 'Light Wall', 'x': 1.0, 'y': 2.0, 'row': 1, 'col': 2, 'team': 1},
            {'kind': 'building', 'name': 'Three-Way Pipe', 'x': 1.0, 'y': 2.0, 'row': 1, 'col': 2, 'team': -1},
            {'kind': 'turret', 'name': 'Power Generator', 'x': 1.0, 'y': 2.0, 'row': 1, 'col': 2, 'team': 1},
            {'kind': 'building', 'name': 'Headquarters', 'x': 50.0, 'y': 60.0, 'row': 7, 'col': 8, 'team': 1}]}
        targets = mp.demolition_targets(entry)
        self.assertEqual(targets, [[-1130.666504, 704.0, 166, 123, -1, 'Ammo Dump'],
                                   [50.0, 60.0, 7, 8, 1, 'Headquarters']])
        self.assertEqual(len(mp.demolition_targets(entry, limit=1)), 1)
        self.assertEqual(mp.demolition_targets({}), [])

    def test_the_fit_file_lists_a_maps_targets(self):
        pairs = [{'player': [1.0, 2.0], 'enemy': [3.0, 4.0], 'npc': None, 'walk': 9.0, 'target': 'a'}]
        text = mp.render_starts_fit([('m', pairs, [], [[-1130.666504, 704.0, 166, 123, -1, 'Ammo Dump']]),
                                     ('n', pairs, [], [])])
        self.assertIn('l NumTargets = 1', text)
        self.assertIn('st Target0 = "-1130.666504,704.000000,166,123,-1,Ammo Dump"', text)
        self.assertIn('l NumTargets = 0', text)

    def test_the_fit_file_lists_each_map(self):
        pairs = mp.start_pairs(self.entry, self.pois, self.areas, lo=800, hi=1500, per_target=2)
        text = mp.render_starts_fit([('field', pairs, [], []), ('empty', [], [], [])])
        self.assertTrue(text.startswith('FITini'))
        self.assertIn('[field]', text)
        self.assertIn('l NumStarts = %d' % len(pairs), text)
        self.assertIn('st Start0 = "', text)
        self.assertNotIn('[empty]', text)
        first = text.split('st Start0 = "')[1].split('"')[0].split(',')
        self.assertIn(len(first), (4, 6))
        self.assertAlmostEqual(float(first[0]), pairs[0]['player'][0], places=1)


if __name__ == '__main__':
    unittest.main()
