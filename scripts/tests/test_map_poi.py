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


if __name__ == '__main__':
    unittest.main()
