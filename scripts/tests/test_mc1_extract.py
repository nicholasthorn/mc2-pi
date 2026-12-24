#!/usr/bin/env python3
"""Tests for scripts/mc1_formats.py and scripts/mc1_extract.py on a game
folder made here: no MechCommander 1 data is in this repository.

Run: python3 -m unittest discover -s scripts/tests
"""

import contextlib
import io
import json
import os
import random
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import mc1_extract  # noqa: E402
import mc1_formats  # noqa: E402

MISSION = '''FITini
[TerrainSystem]
st TerrainFileName = "TMAP"
[Script]
st ScenarioScript = "T01"
[Music]
uc scenarioTuneNum = 3
[Campaign]
st BriefingFile = "brf.txt"
l MaxTonnage = 85
l NumDropZones = 1
[DropZone0]
l NumSlots = 2
f PositionX = -100
f PositionY = 200
f OffsetX0 = 0
f OffsetY0 = 0
f Rotation0 = 45
f OffsetX1 = -70
f OffsetY1 = 70
f Rotation1 = 45
[Objectives]
ul NumObjectives = 2   // up to eight
[Objective0]
st Name = "Hold the // bridge"
ul Type = 0
f TimeLeft = -1
l Points = 3000
[Objective1]
st Name = "Scout"
ul Type = 1
f TimeLeft = 120.5
l Points = 500
[Commander1Group:0]
l[12] Mates = 0,0,0,0,0,0,0,0,0,0,0,0
[Commander1Group:1]
l[12] Mates = 0,1,0,0,0,0,0,0,0,0,0,0
[Warriors]
ul NumWarriors = 2
[Warrior1]
st Profile = "PMW1"
st Brain = "guard"
[Warrior2]
st Profile = "PMW2"
st Brain = "pbrain"
[Parts]
ul NumParts = 2
[Part1]
ul ObjectNumber = 15
ul ControlType = 2   // player = 1, ai = 2
ul ControlDataType = 1
c TeamID = 1
c CommanderID = 1
st ObjectProfile = "PM2004"   // Test Mech W
ul Pilot = 1
f PositionX = 256
f PositionY = -128
f Rotation = -45
l Active = 1
l Exists = 0
[Part2]
ul ObjectNumber = 415
ul ControlType = 1
ul ControlDataType = 2
c TeamID = 0
c CommanderID = 0
st ObjectProfile = "PV227"
ul Pilot = 2
f PositionX = 0
f PositionY = 0
f Rotation = 0
'''

TERRAIN = '''FITini
[TerrainData]
l VerticesBlockSide=2
l BlocksMapSide=2
f MetersPerElevLevel=22.000000
f MetersPerVertex=128.000000
'''

TILES = 'Tile,0,dirt,dirt,null,0,0,0,0\nTile,1,grass,dirt,a,0,0,0,0\nnull,2,,,,,,,\noverlay,50,forest,forest,null,0,0,0,0\n'
OBJECTS = '3,FIT ID,INI ID,Name,Category,Rotation,Spray,Slope,Terrain,Type\np,208,180,Big Tree,Landscape,NULL,1,2,l,NULL\n'


def vertex(level, tile, overlay):
    return mc1_extract.VERTEX.pack(level, 0, 0, tile, overlay)


def make_game(root):
    """A 4 x 4 vertex map in four blocks, block b's vertices at level b + 1."""
    blocks = [b''.join(vertex(b + 1, 1 if v == 0 else 0, 50 if (b, v) == (3, 3) else mc1_extract.NO_OVERLAY)
                       for v in range(4)) for b in range(4)]
    objs = [None, mc1_extract.OBJECT.pack(208, 0, 0, 1, 1, 0x10), None,
            mc1_extract.OBJECT.pack(999, 0, 30, 0, 3, 0x01)]
    mc1_formats.write_fst(os.path.join(root, 'MISSION.FST'), {
        'data\\missions\\t01.fit': MISSION.encode(),
        'data\\missions\\mechcmdr1.fit': b'FITini\n[Scenarios]\nul numScenarios = 3\nul LastScenario = 1\n'
                                         b'st Scenario0 = "T01"\nst Scenario1 = "T02"\nst Scenario2 = "TEST"\n',
    }, pack={'data\\missions\\t01.fit'})
    mc1_formats.write_fst(os.path.join(root, 'TERRAIN.FST'), {
        'data\\terrain\\tmap.fit': TERRAIN.encode(),
        'data\\terrain\\tmap.elv': mc1_formats.write_packets(blocks, pack=True),
        'data\\terrain\\tmap.obj': mc1_formats.write_packets(objs),
        # every tile shut but the second, whose cells 0 and 8 are open; the Clans' mines on tile 6, the
        # Inner Sphere's on tile 9, a mine that went off on tile 15 (and an overlay type and path locks,
        # which are not mines)
        'data\\terrain\\tmap.dat': struct.pack('<iii', 4, 4, 1) + b''.join(
            struct.pack('<II', (1 << 14) | (1 << 30) | 5 if t == 1 else 3,
                        {6: (2 << 13) | 0x7f, 9: (2 << 11) | (1 << 15), 15: 3 << 13}.get(t, 0x1ff << 15))
            for t in range(16)),
    })
    os.makedirs(os.path.join(root, 'teditor'))
    with open(os.path.join(root, 'teditor', 'Tiles.csv'), 'w') as f:
        f.write(TILES)
    with open(os.path.join(root, 'teditor', 'TedIds.csv'), 'w') as f:
        f.write(OBJECTS)


class Lz(unittest.TestCase):
    def test_round_trip(self):
        rng = random.Random(3)
        cases = [b'', b'a', b'ab' * 4000, bytes(rng.randrange(256) for _ in range(9000)),
                 bytes(rng.choice(b'abc') for _ in range(60000)), b'\0' * 70000]
        for data in cases:
            self.assertEqual(mc1_formats.lz_decompress(mc1_formats.lz_compress(data), len(data)), data)

    def test_known_stream(self):
        # CLEAR, 'a', 'b', 258 ("ab"), EOF as 9-bit codes, low bit first
        codes = [256, 97, 98, 258, 257]
        bits = sum(c << (9 * i) for i, c in enumerate(codes))
        self.assertEqual(mc1_formats.lz_decompress(bits.to_bytes(6, 'little')), b'abab')

    def test_bad_streams(self):
        good = mc1_formats.lz_compress(b'hello hello hello')
        with self.assertRaises(mc1_formats.FormatError):
            mc1_formats.lz_decompress(good[:-3])            # no EOF
        with self.assertRaises(mc1_formats.FormatError):
            mc1_formats.lz_decompress(good, expected=4)     # longer than stated
        bits = 256 | (97 << 9) | (300 << 18)                # a code not made yet
        with self.assertRaises(mc1_formats.FormatError):
            mc1_formats.lz_decompress(bits.to_bytes(4, 'little'))


class Containers(unittest.TestCase):
    def test_fst(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'a.fst')
            files = {'data\\x\\one.txt': b'one' * 500, 'two.bin': bytes(range(256))}
            mc1_formats.write_fst(path, files, pack={'data\\x\\one.txt'})
            fst = mc1_formats.Fst(path)
            self.assertEqual(sorted(fst.names()), sorted(files))
            self.assertEqual(fst.read('DATA/X/One.txt'), files['data\\x\\one.txt'])
            self.assertEqual(fst.read('two.bin'), files['two.bin'])
            self.assertLess(fst.entries['data\\x\\one.txt'][1], 1500)

    def test_fst_rejects_other_files(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'mc2.fst')
            with open(path, 'wb') as f:     # an MC2 FST starts with its version word
                f.write(struct.pack('<Ii', 0xFADDECAF, 1) + b'\0' * 64)
            with self.assertRaises(mc1_formats.FormatError):
                mc1_formats.Fst(path)
            with open(path, 'wb') as f:     # an entry past the end of the file
                f.write(struct.pack('<i', 1) + mc1_formats.FST_ENTRY.pack(266, 50, 50, b'x'))
            with self.assertRaises(mc1_formats.FormatError):
                mc1_formats.Fst(path)

    def test_packets(self):
        packets = [b'abc' * 100, None, b'', bytes(range(200))]
        for pack in (False, True):
            got = mc1_formats.read_packets(mc1_formats.write_packets(packets, pack=pack))
            self.assertEqual(got[0], packets[0])
            self.assertIsNone(got[1])
            self.assertEqual(got[3], packets[3])
        with self.assertRaises(mc1_formats.FormatError):
            mc1_formats.read_packets(b'\0' * 4)
        # a packet that starts past the end of the file
        table = struct.pack('<III', mc1_formats.PACKET_FILE_VERSION, 12, 400)
        with self.assertRaises(mc1_formats.FormatError):
            mc1_formats.read_packets(table + b'abcd')


class Fit(unittest.TestCase):
    def test_values_and_comments(self):
        fit = mc1_extract.parse_fit(MISSION + '[Group]\nl[3] Mates = 1, 2, 3\nb Flag = True\nl Pad = 007\nul Hex = 0x1F\n')
        self.assertEqual((fit['Group']['Pad'], fit['Group']['Hex']), (7, 31))
        self.assertEqual(fit['Objective0']['Name'], 'Hold the // bridge')
        self.assertEqual(fit['Objectives']['NumObjectives'], 2)
        self.assertEqual(fit['Part1'][('ObjectProfile', 'comment')], 'Test Mech W')
        self.assertEqual(fit['Part1']['Rotation'], -45.0)
        self.assertEqual(fit['Group']['Mates'], [1, 2, 3])
        self.assertIs(fit['Group']['Flag'], True)


class Extract(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        make_game(self.dir.name)
        self.game = mc1_extract.Game(self.dir.name)

    def tearDown(self):
        self.dir.cleanup()

    def test_mission(self):
        m = mc1_extract.read_mission(self.game, 't01')
        self.assertEqual((m['terrain'], m['script'], m['briefing'], m['max_tonnage'], m['tune']),
                         ('tmap', 't01', 'brf.txt', 85, 3))
        a, b = m['parts']
        self.assertEqual((a['kind'], a['team'], a['control'], a['note'], a['pilot'], a['brain'], a['exists']),
                         ('mech', 'clan', 'ai', 'Test Mech W', 'PMW1', 'guard', False))
        self.assertEqual((b['kind'], b['team'], b['control'], b['exists']), ('vehicle', 'inner_sphere', 'player', True))
        self.assertEqual((a['x'], a['y'], a['rotation']), (256.0, -128.0, -45.0))
        self.assertEqual((a['group'], a['part_id'], 'group' in b), (1, 512 + 384 + 12 + 1, False))
        self.assertEqual([o['primary'] for o in m['objectives']], [True, False])
        self.assertEqual(m['objectives'][1]['time'], 120.5)
        self.assertEqual(m['drop_zones'][0]['slots'][1], {'x': -170.0, 'y': 270.0, 'rotation': 45.0})

    def test_map_blocks_are_laid_out_in_rows(self):
        t = mc1_extract.read_terrain(self.game, 'tmap', mc1_extract.load_tiles(self.game))
        self.assertEqual((t['side'], t['units_per_vertex'], t['units_per_level']), (4, 128.0, 22.0))
        self.assertEqual(t['level'], [[1, 1, 2, 2], [1, 1, 2, 2], [3, 3, 4, 4], [3, 3, 4, 4]])
        self.assertEqual(t['ground'][0], ['grass', 'dirt', 'grass', 'dirt'])
        self.assertEqual(t['cover'][3][3], 'forest')
        self.assertEqual(t['overlay'][0][0], -1)
        self.assertEqual(t['passable'][0], [0, 0b100000001, 0, 0])
        self.assertEqual(t['passable'][3], [0, 0, 0, 0])
        self.assertEqual(t['mines'], {'inner_sphere': [[2, 1]], 'clan': [[1, 2]], 'spent': [[3, 3]]})

    def test_objects(self):
        t = mc1_extract.read_terrain(self.game, 'tmap')
        tree, other = mc1_extract.read_objects(self.game, t, mc1_extract.load_object_names(self.game))
        # block 1 is the north-east one: its vertex 1 is column 3, row 0
        self.assertEqual((tree['x'], tree['y'], tree['name'], tree['side'], tree['destroyed']),
                         (128.0, 256.0, 'Big Tree', 1, False))
        # block 3's vertex 0 is the map's centre; 30 pixels down is south-east
        self.assertEqual((other['type'], other['destroyed'], other['block'], other['vertex']), (999, True, 3, 0))
        self.assertNotIn('name', other)
        self.assertEqual((other['x'], other['y']), (30.0, -30.0))

    def test_place_matches_the_axes(self):
        t = {'block_side': 20, 'blocks': 6, 'side': 120, 'units_per_vertex': 128.0}
        self.assertEqual(mc1_extract.place(t, 0, 0, 0, 0), (-7680.0, 7680.0))
        self.assertEqual(mc1_extract.vertex_world(t, 35, 399), (7552.0, -7552.0))
        # the screen looks along the map's diagonal: across it is north-east
        # on the ground, down it south-east
        x, y = mc1_extract.place(t, 0, 0, 40, 0)
        self.assertAlmostEqual(x - -7680.0, 23.094, places=3)
        self.assertAlmostEqual(y - 7680.0, 23.094, places=3)
        x, y = mc1_extract.place(t, 0, 0, 0, 30)
        self.assertAlmostEqual(x - -7680.0, 30.0, places=3)
        self.assertAlmostEqual(y - 7680.0, -30.0, places=3)

    def test_briefing_text(self):
        self.assertEqual(mc1_extract.briefing_text('%fm%fc1%c**SECRET**%n\r\n%fs%fc4-Hold the%n\r\n%t9bridge%n\r\n'),
                         '**SECRET**\n-Hold the\nbridge')

    def test_loose_file_wins(self):
        os.makedirs(os.path.join(self.dir.name, 'data', 'missions'))
        with open(os.path.join(self.dir.name, 'data', 'missions', 't01.fit'), 'w') as f:
            f.write(MISSION.replace('"TMAP"', '"OTHER"'))
        self.assertEqual(mc1_extract.read_mission(self.game, 't01')['terrain'], 'other')

    def loose(self, name, data):
        path = os.path.join(self.dir.name, 'data', os.path.dirname(name))
        os.makedirs(path, exist_ok=True)
        with open(os.path.join(path, os.path.basename(name)), 'wb') as f:
            f.write(data)

    def test_a_drop_zone_has_the_slots_it_counts(self):
        # MC1's files carry four offsets whatever NumSlots says
        self.loose('missions/t01.fit', MISSION.replace('f Rotation1 = 45', 'f Rotation1 = 45\nf OffsetX2 = 9\n'
                                                       'f OffsetY2 = 9\nf Rotation2 = 0').encode())
        self.assertEqual(len(mc1_extract.read_mission(self.game, 't01')['drop_zones'][0]['slots']), 2)

    def test_a_part_the_tool_cannot_place_is_an_error(self):
        for change in (('ul ControlDataType = 2', 'ul ControlDataType = 9'), ('c TeamID = 0', 'c TeamID = 5'),
                       ('[Part2]', '[Spare]')):
            self.loose('missions/t01.fit', MISSION.replace(*change).encode())
            with self.assertRaises(mc1_formats.FormatError, msg=change):
                mc1_extract.read_mission(self.game, 't01')

    def test_a_map_without_its_size_is_an_error(self):
        self.loose('terrain/tmap.fit', b'FITini\n[TerrainData]\nl VerticesBlockSide=2\n')
        with self.assertRaises(mc1_formats.FormatError):
            mc1_extract.read_terrain(self.game, 'tmap')

    def test_a_block_of_objects_must_be_whole_records(self):
        t = mc1_extract.read_terrain(self.game, 'tmap')
        self.loose('terrain/tmap.obj', mc1_formats.write_packets([mc1_extract.OBJECT.pack(208, 0, 0, 1, 1, 0) + b'x']))
        with self.assertRaises(mc1_formats.FormatError):
            mc1_extract.read_objects(self.game, t)

    def test_an_archive_that_could_not_be_read_is_named(self):
        with open(os.path.join(self.dir.name, 'BROKEN.FST'), 'wb') as f:
            f.write(struct.pack('<i', 1000))
        with self.assertRaises(mc1_formats.FormatError) as e:
            mc1_extract.Game(self.dir.name).read('data\\missions\\nope.fit')
        self.assertIn('BROKEN.FST', str(e.exception))

    def test_a_game_folder_with_brackets_in_its_name(self):
        with tempfile.TemporaryDirectory() as d:
            root = os.path.join(d, 'Game [Gold]')
            os.makedirs(root)
            make_game(root)
            self.assertEqual(mc1_extract.read_mission(mc1_extract.Game(root), 't01')['terrain'], 'tmap')

    def test_the_command_line_names_an_archive_it_could_not_read(self):
        with open(os.path.join(self.dir.name, 'BROKEN.FST'), 'wb') as f:
            f.write(struct.pack('<i', 1000))
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            code = mc1_extract.main(['--game', self.dir.name, '--mission', 't01',
                                     '--out', os.path.join(self.dir.name, 'out.json')])
        self.assertEqual(code, 0)
        self.assertIn('BROKEN.FST', err.getvalue())

    def test_campaign_order_stops_at_the_last_scenario(self):
        self.assertEqual(mc1_extract.campaign_missions(self.game), ['t01', 't02'])

    def test_command_line(self):
        out = os.path.join(self.dir.name, 'out.json')
        self.assertEqual(mc1_extract.main(['--game', self.dir.name, '--mission', 'T01', '--out', out]), 0)
        with open(out) as f:
            got = json.load(f)
        self.assertEqual(len(got['objects']), 2)
        self.assertEqual(got['map']['side'], 4)
        self.assertEqual(mc1_extract.main(['--game', self.dir.name, '--mission', 'nope']), 1)


if __name__ == '__main__':
    unittest.main()
