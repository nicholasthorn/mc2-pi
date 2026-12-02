#!/usr/bin/env python3
"""Tests for the pure parts of scripts/map_survey.py and
scripts/trace_mission.py (both otherwise read the catalogue or run the game).

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import map_survey as ms  # noqa: E402
import trace_mission as tm  # noqa: E402

ENTRY = {'name': 'm', 'starts': [{'x': 0.0, 'y': 0.0, 'team': 0, 'unit': 'Werewolf', 'player': True},
                                 {'x': 500.0, 'y': 0.0, 'team': 1, 'unit': 'Harasser', 'offmap': True}],
         'objects': [{'kind': 'building', 'name': 'Light Wall', 'type': 1, 'team': -1, 'x': 100.0, 'y': 100.0},
                     {'kind': 'building', 'name': 'Gate Control', 'type': 2, 'team': 1, 'x': 0.0, 'y': 100.0,
                      'id': 77},
                     {'kind': 'turret', 'name': 'Processing Plant', 'type': 3, 'team': 1, 'x': 200.0, 'y': 0.0}]}


class Survey(unittest.TestCase):
    def test_near_lists_objects_and_starts_by_distance(self):
        lines = ms.near(ENTRY, 0, 0, 300)
        text = '\n'.join(lines)
        self.assertIn('Gate Control', text)
        self.assertIn('id 77', text)
        self.assertIn('start 0', text)
        self.assertNotIn('start 1', text)          # 500 m away
        self.assertIn('walls: 1', text)            # walls are counted, not listed

    def test_ascii_map(self):
        rows = ms.ascii_map(ENTRY, -100, -100, 300, 200, 100)
        self.assertEqual(len(rows), 4)             # y 200 down to -100
        self.assertEqual(rows[1][1], 'G')          # the Gate Control at 0, 100
        self.assertEqual(rows[1][2], '#')          # the wall at 100, 100
        self.assertEqual(rows[2][3], 'T')          # the turret at 200, 0
        self.assertEqual(rows[2][1], 'p')          # a player start
        # an off-map start is marked x
        rows = ms.ascii_map(ENTRY, 0, 0, 600, 0, 100)
        self.assertEqual(rows[0][5], 'x')


STATE = ('[STATE] {f} {i} {name} team {t} pos {x} {y} 0x0p+0 rot 0x0p+0 status {s} awake 1 order {o}\n')


def line(f, i, name, t, x, y, s, o):
    return STATE.format(f=f, i=i, name=name, t=t, x=float(x).hex(), y=float(y).hex(), s=s, o=o)


class Trace(unittest.TestCase):
    def test_status_changes_per_unit(self):
        log = (line(0, 0, 'Werewolf', 0, 10, 20, 0, 0) + line(1, 0, 'Werewolf', 0, 11, 20, 0, 2)
               + line(2, 0, 'Werewolf', 0, 12, 20, 1, 0)
               + line(0, 1, 'Cargo Truck', 1, 5, 5, 0, 0) + line(2, 1, 'Cargo Truck', 0, 5, 6, 0, 0)
               + 'noise\n')
        units = tm.summarise(log)
        wolf = units[(0, 'Werewolf', 0)]
        self.assertEqual(wolf['changes'], [(0, 0, 10, 20), (2, 1, 12, 20)])
        self.assertEqual(wolf['last'], (2, 12, 20, 0))
        # a name with a space, and a captured unit (its team changes)
        self.assertIn((1, 'Cargo Truck', 1), units)
        self.assertIn((1, 'Cargo Truck', 0), units)


if __name__ == '__main__':
    unittest.main()
