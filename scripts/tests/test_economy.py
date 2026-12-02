#!/usr/bin/env python3
"""Tests for scripts/economy.py on made-up mech and component tables.

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import economy as ec  # noqa: E402

COMPBAS = """Component Table,Type,Name,crit hits,Recycle,Heat,Weight,Damage,BR,RP,Range
0,undefined,undefined,0,na,na,0,na,0,0,0
1,Engine,Fusion Engine,6,NA,NA,0,NA,0,100,0
7,Weapon,Big Gun,2,4,3,5,10,12,2500,long
"""


def mech_csv(tons, chassis, variants):
    """A mech table: 22 header rows, then 97 rows per variant."""
    rows = [''] * 22
    rows[2] = 'MechName,Test,,Tonnage,%d,,' % tons
    rows[10] = 'BigIcon,X,,ChassisC-Bills,%d,,' % chassis
    for name, comps in variants:
        block = [''] * 97
        block[0] = 'VariantName,%s,,,' % name
        for k, cid in enumerate(comps):
            block[3 + k] = 'Item%dMasterId,0,-1,-1,%d,x' % (k, cid)
        rows += block
    return '\n'.join(rows) + '\n'


class Tree:
    def __init__(self, files):
        self.files = files

    def read(self, rel):
        return self.files.get(rel)


DATA = Tree({'objects/compbas.csv': COMPBAS,
             'objects/zeus.csv': mech_csv(80, 48000, [('Zeus Prime', [1, 7, 7]), ('Zeus B', [1])]),
             'objects/flea.csv': mech_csv(20, 9000, [('Flea', [1, 7])])})


class Prices(unittest.TestCase):
    def test_chassis_plus_components(self):
        costs = ec.component_costs(DATA)
        self.assertEqual(costs, {0: 0, 1: 100, 7: 2500})
        self.assertEqual(ec.mech(DATA, 'Zeus', 0, costs), {'tons': 80, 'cost': 48000 + 100 + 5000,
                                                           'variant': 'Zeus Prime'})
        self.assertEqual(ec.mech(DATA, 'zeus', 1, costs)['cost'], 48100)

    def test_unknown_mech_or_variant(self):
        costs = ec.component_costs(DATA)
        with self.assertRaises(ec.EconomyError):
            ec.mech(DATA, 'Atlas', 0, costs)
        with self.assertRaises(ec.EconomyError):
            ec.mech(DATA, 'Flea', 3, costs)


class Report(unittest.TestCase):
    def mission(self, mid, drop, lance, sale, rewards):
        return {'id': mid, 'drop_weight': drop, 'lance': lance, 'sale': sale, 'rewards': rewards}

    def test_cash_flows_from_rewards(self):
        rows, problems = ec.report(20000, [
            self.mission('m1', 100, [('Flea', 0)], ['flea'], (2000, 3000)),
            self.mission('m2', 100, [('Flea', 0)], ['flea', 'zeus'], (0, 0))], DATA)
        self.assertEqual([r['cash'] for r in rows], [(20000, 20000), (22000, 23000)])
        self.assertEqual(problems, [])

    def test_the_first_lance_must_be_affordable_and_fit(self):
        _rows, problems = ec.report(5000, [self.mission('m1', 50, [('Zeus', 0)], ['zeus'], (0, 0))], DATA)
        text = ' '.join(problems)
        self.assertIn('m1', text)
        self.assertIn('cost', text)          # 53,100 against 5,000
        self.assertIn('drop weight', text)   # 80 t against 50 t

    def test_cheapest_lance_on_sale(self):
        # three Fleas, 60 t, 3 * 11,600
        rows, _ = ec.report(100000, [self.mission('m1', 100, [('Flea', 0)], ['flea', 'zeus'], (0, 0))], DATA)
        self.assertEqual(rows[0]['cheapest3'], ('flea', 'flea', 'flea'))
        self.assertEqual(rows[0]['cheapest3_cost'], 3 * 11600)


if __name__ == '__main__':
    unittest.main()
