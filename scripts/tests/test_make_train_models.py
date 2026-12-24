#!/usr/bin/env python3
"""Tests for scripts/make_train_models.py: the mod it makes is the one
committed, and its models are what the engine's ASE reader expects.

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import make_train_models as mt  # noqa: E402
import validate_campaign as vc  # noqa: E402

MOD = os.path.join(HERE, '..', '..', 'mods', 'trains')


class Mod(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files, cls.notes = mt.make()

    def test_the_committed_mod_is_what_the_script_makes(self):
        self.assertEqual(mt.stale(self.files, MOD), [])

    def test_every_type_has_its_files(self):
        for name, number, *_ in mt.CARS:
            for rel in ('objects/%s.fit', 'tgl/%s.ini', 'tgl/%s.ase', 'tgl/%sdam.ase', 'tgl/%sx.ase',
                        'tgl/128/%s.tga', 'tgl/128/%sdam.tga'):
                self.assertIn('data/' + rel % name, self.files)
            table = vc.parse_fit(self.files['data/objects/movobj_add.fit'].decode(), 'movobj_add.fit')
            self.assertEqual(table.get(str(number), 'CSVname'), name)
            self.assertEqual(table.get(str(number), 'ObjectTypeNum'), '3')

    def test_a_car_dies_of_six_to_ten_damage_and_weighs_eighty_tons(self):
        for name, _, _, _, _, armour, structure, tons, _ in mt.CARS:
            self.assertTrue(6 <= armour + structure <= 10, name)
            fit = vc.parse_fit(self.files['data/objects/%s.fit' % name].decode(), name)
            self.assertEqual(float(fit.get('General', 'CurTonnage')), tons)
            self.assertEqual(int(fit.get('Front', 'MaxArmorPoints')), armour)
            self.assertEqual(fit.get('ObjectType', 'AppearanceName'), name)
        self.assertEqual(sum(c[7] for c in mt.CARS) / len(mt.CARS), 80.0)

    def test_every_car_gives_its_name_in_words(self):
        shown = set()
        for name, *_ in mt.CARS:
            fit = vc.parse_fit(self.files['data/objects/%s.fit' % name].decode(), name)
            self.assertIsNone(fit.get('General', 'DescIndex'))
            shown.add(fit.get('General', 'DisplayName'))
        self.assertEqual(shown, {'Locomotive', 'Boxcar', 'Flat Car', 'Tank Car'})

    def test_cars_at_their_spacing_stand_coupler_to_coupler(self):
        for name, _, build, *_ in mt.CARS:
            (x0, x1), (y0, y1), (z0, z1) = build().size()
            self.assertAlmostEqual(y1 - y0, mt.SPACING, msg=name)
            self.assertAlmostEqual(y0, -mt.SPACING / 2, msg=name)
            self.assertEqual(z0, 0.0, name)
            self.assertLessEqual(x1 - x0, 18.0, name)

    def test_a_model_is_what_the_ase_reader_looks_for(self):
        # mclib/tgl.cpp finds vertex i as "*MESH_VERTEX" + "%5d" and face i as
        # "*MESH_FACE" + "%5d:", and wants a face normal and three vertex
        # normals a face, and texture corners for every face
        for name, *_ in mt.CARS:
            for kind in ('', 'dam', 'x'):
                text = self.files['data/tgl/%s%s.ase' % (name, kind)].decode()
                self.assertTrue(text.startswith('*3DSMAX_ASCIIEXPORT\t200'), name)
                self.assertNotIn('\u2014', text)
                verts = int(re.search(r'\*MESH_NUMVERTEX (\d+)', text).group(1))
                faces = int(re.search(r'\*MESH_NUMFACES (\d+)', text).group(1))
                self.assertTrue(0 < faces <= 400, '%s%s: %d triangles' % (name, kind, faces))
                for i in (0, verts - 1):
                    self.assertIn('*MESH_VERTEX%5d\t' % i, text)
                for i in (0, faces - 1):
                    self.assertIn('*MESH_FACE%5d:' % i, text)
                    self.assertIn('*MESH_TFACE %d\t' % i, text)
                    self.assertIn('*MESH_FACENORMAL %d\t' % i, text)
                self.assertEqual(text.count('*MESH_VERTEXNORMAL'), faces * 3)
                self.assertEqual(text.count('*BITMAP '), 1)
                used = {int(v) for f in re.findall(r'A: +(\d+) B: +(\d+) C: +(\d+)', text) for v in f}
                self.assertEqual(used, set(range(verts)), '%s%s: a vertex no face uses' % (name, kind))

    def test_a_whole_car_has_the_nodes_the_game_asks_for(self):
        for name, *_ in mt.CARS:
            text = self.files['data/tgl/%s.ase' % name].decode()
            for node in ('HitNode', 'smoke_body', 'weapon_01'):
                self.assertIn('*NODE_NAME "%s"' % node, text)

    def test_the_wreck_is_lower_than_the_car(self):
        for name, _, build, _, seed, *_ in mt.CARS:
            mesh = build()
            self.assertLess(mt.wrecked(mesh, seed).size()[2][1], mesh.size()[2][1] - 2.0, name)

    def test_a_texture_is_a_square_24_bit_tga(self):
        for rel, data in self.files.items():
            if rel.endswith('.tga'):
                side = 8 if rel.endswith('traincarx.tga') else 256
                self.assertEqual(len(data), 18 + side * side * 3, rel)
                self.assertEqual((data[2], data[16]), (2, 24), rel)


if __name__ == '__main__':
    unittest.main()
