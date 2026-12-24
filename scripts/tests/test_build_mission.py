#!/usr/bin/env python3
"""Tests for scripts/build_mission.py on a made-up data tree and catalogue.

Run: python3 -m unittest discover -s scripts/tests
"""

import copy
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import build_mission as bm  # noqa: E402
import pakfile  # noqa: E402
from test_pakfile import make_pak  # noqa: E402
import validate_campaign as vc  # noqa: E402

STOCK = """FITini

[Cameras]
f PositionX = 1.0

[Terrain]
f TerrainMinX = -6400.000000

[Forest0]
l Count = 3

[Warriors]
ul NumWarriors = 2

[Parts]
ul NumParts = 2

[Warrior1]
st Brain = "PBrain"

[Part1]
ul ObjectNumber = 45
ul ControlDataType = 1
b PlayerPart = TRUE
c TeamID = 0
f PositionX = 100.000000
f PositionY = 200.000000
st CSVFile = "Werewolf"

[Warrior2]
st Brain = "x"

[Part2]
ul ObjectNumber = 118
ul ControlDataType = 2
b PlayerPart = FALSE
c TeamID = 1
f PositionX = 900.000000
f PositionY = 950.000000
st CSVFile = "Harasser"

[Script]
st ScenarioScript = "stock"
FITend
"""

PURCHASE = """FITini
[Components]
b AllComponents = False
l Component0 = 7
l Component1 = 25
[Mechs]
st Mech0 = "werewolf"
FITend
"""

CATALOGUE = {'stock': {
    'name': 'stock', 'dumped': True,
    'starts': [{'x': 100.0, 'y': 200.0}, {'x': 900.0, 'y': 950.0}, {'x': 950.0, 'y': 900.0},
               {'x': 520.0, 'y': 560.0}],    # the last near the Hangar: its approach point
    'objects': [
        {'kind': 'building', 'type': 559, 'team': 1, 'x': 500.5, 'y': 600.25, 'row': 40, 'col': 50,
         'id': 122301, 'name': 'Hangar'},
        {'kind': 'building', 'type': 559, 'team': -1, 'x': -3000.0, 'y': 0.0, 'row': 70, 'col': 10, 'name': 'Hangar'},
    ]}}

SPEC = """
[mission]
id = "t1"
name = "Test"
map = "stock"
briefing = "Go."

[[unit]]
side = "player"
unit = "Werewolf"
at = 0

[[unit]]
side = "enemy"
unit = "Harasser"
at = 1
group = "guards"
brain = "guard"

[[unit]]
side = "enemy"
unit = "Harasser"
skill = "veteran"
at = 2
group = "wave"
brain = "wave"
release = "hangar"
target = "field"

[[objective]]
id = "field"
kind = "reach"
area = [300, 300]
message = "There."

[[objective]]
id = "hangar"
kind = "destroy_building"
building = "Hangar"
near = [450, 650]
after = "field"

[[objective]]
id = "wave"
kind = "destroy_units"
units = "wave"
after = "hangar"

[[objective]]
id = "guards"
kind = "destroy_units"
units = "guards"
secondary = true

[purchase]
mechs = ["werewolf"]
pilots = ["PMWFlash"]
"""


class Tree:
    def __init__(self, test):
        self.dir = tempfile.TemporaryDirectory()
        test.addCleanup(self.dir.cleanup)
        self.root = os.path.join(self.dir.name, 'src')
        self.put('missions/stock.fit', STOCK)
        self.put('missions/stock.pak', 'pak')
        self.put('missions/purchase01.fit', PURCHASE)
        self.put('missions/warriors/pbrain.abl', 'fsm pbrain;')
        self.put('missions/stock.abl', 'module stock;')
        self.put('textures/stock.burnin.tga', 'tga')
        self.data = vc.DataTree([self.root])
        self.catalogue = copy.deepcopy(CATALOGUE)    # a test may change its copy

    def put(self, rel, text):
        path = os.path.join(self.root, *rel.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w') as f:
            f.write(text)

    def build(self, spec=SPEC, autoplay=False):
        return bm.build(spec, self.data, self.catalogue, bm.unit_table(self.data), autoplay)

    def write(self, files):
        out = os.path.join(self.dir.name, 'out')
        for rel, text in files.items():
            path = os.path.join(out, *rel.split('/'))
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write(text)
        with open(os.path.join(out, 'data', 'missions', 't1.pak'), 'w') as f:
            f.write('pak')
        return out


class Relight(unittest.TestCase):
    DAY = ("[Cameras]\nf PositionX = 2228.9\nuc LightRed = 255\nuc NightLightRed = 64\n"
           "f LightDirPitch = 50.0\nul FogColor = 14802644\nl UserMax = 500\n\n"
           "[TheSky]\nl SkyNumber = 4\n\n[Weather]\nf StartingRainLevel = 0.0\n\n[Terrain]\nl UserMin = 0\n")
    NIGHT = ("[Cameras]\nf PositionX = 430.4\nuc LightRed = 200\nuc NightLightRed = 32\n"
             "f LightDirPitch = 0.0\nul FogColor = 789553\nl UserMax = 650\n\n"
             "[TheSky]\nl SkyNumber = 3\n\n[Weather]\nf StartingRainLevel = 3.0\n")

    def test_light_sky_and_weather_from_the_other_mission(self):
        out = bm.relight(self.DAY, self.NIGHT)
        for line in ('uc LightRed = 200', 'uc NightLightRed = 32', 'f LightDirPitch = 0.0',
                     'ul FogColor = 789553', 'l SkyNumber = 3', 'f StartingRainLevel = 3.0'):
            self.assertIn(line, out)

    def test_the_map_keeps_its_camera_start_and_terrain(self):
        out = bm.relight(self.DAY, self.NIGHT)
        for line in ('f PositionX = 2228.9', 'l UserMax = 500', '[Terrain]', 'l UserMin = 0'):
            self.assertIn(line, out)
        self.assertNotIn('430.4', out)

    def test_light_keys_the_map_lacks_are_added(self):
        # four stock maps have no terrain shadow colour keys
        out = bm.relight(self.DAY, self.NIGHT.replace('[TheSky]', 'b TerrainShadowColorEnabled = TRUE\n\n[TheSky]'))
        cameras = out.split('[TheSky]')[0]
        self.assertIn('b TerrainShadowColorEnabled = TRUE', cameras)

    def test_the_light_mission_file_end_is_not_copied(self):
        # a light mission whose last block is [Weather]: its FITend stays out
        out = bm.relight(self.DAY + '[Script]\nst ScenarioScript = "x"\n',
                         'FITini\n' + self.NIGHT + 'FITend\n')
        self.assertNotIn('FIT', out)
        self.assertIn('[Script]', out)

    def test_a_spec_names_a_stock_mission_for_its_lighting(self):
        t = Tree(self)
        t.put('missions/night.fit', 'FITini\n' + self.NIGHT + 'FITend\n')
        t.data = vc.DataTree([t.root])
        files, _ = t.build(SPEC.replace('map = "stock"', 'map = "stock"\nlighting = "night"'))
        self.assertIn('l SkyNumber = 3', files['data/missions/t1.fit'])
        with self.assertRaises(bm.SpecError):
            t.build(SPEC.replace('map = "stock"', 'map = "stock"\nlighting = "nope"'))


class Build(unittest.TestCase):
    def setUp(self):
        self.t = Tree(self)

    def test_the_built_mission_validates(self):
        files, _ = self.t.build()
        out = self.t.write(files)
        issues = vc.check_mission(vc.DataTree([out, self.t.root]), 't1')
        self.assertEqual([str(i) for i in issues], [])

    def test_map_blocks_and_color_map(self):
        files, _ = self.t.build()
        fit = vc.parse_fit(files['data/missions/t1.fit'], 't1')
        self.assertTrue(fit.has_block('Cameras') and fit.has_block('Forest0') and fit.has_block('Terrain'))
        self.assertEqual(fit.get('ColorMap', 'ColorMapName'), 'stock')
        self.assertFalse(fit.has_block('Script') and fit.get('Script', 'ScenarioScript') == 'stock')

    def test_units_from_the_stock_table_and_the_catalogue(self):
        files, _ = self.t.build()
        fit = vc.parse_fit(files['data/missions/t1.fit'], 't1')
        self.assertEqual(fit.get('Part1', 'ObjectNumber'), '45')
        self.assertEqual(fit.get('Part1', 'ObjectProfile'), 'PM207300')
        self.assertEqual(fit.get('Part2', 'ObjectProfile'), 'pv20500')
        self.assertEqual(fit.get('Part3', 'PositionX'), '950.000000')
        self.assertEqual(fit.get('Warrior3', 'Profile'), 'PMWVeteran')
        self.assertEqual(fit.get('Warrior2', 'Brain'), 't1_guard')

    def test_building_is_the_nearest_of_its_name_at_its_exact_position(self):
        files, _ = self.t.build()
        fit = vc.parse_fit(files['data/missions/t1.fit'], 't1')
        self.assertEqual(fit.get('Team0Objective1Condition0', 'PositionX'), '500.500000')
        self.assertEqual(fit.get('Team0Objective1Condition0', 'CellX'), '40')
        self.assertEqual(fit.get('Team0Objective1Condition0', 'CellY'), '50')

    def test_flags_follow_after(self):
        files, _ = self.t.build()
        fit = vc.parse_fit(files['data/missions/t1.fit'], 't1')
        self.assertEqual(fit.get('Team0Objective1', 'ActivateFlagID'), 'field')
        self.assertEqual(fit.get('Team0Objective1', 'ActivateOnFlag'), 'TRUE')
        self.assertEqual(fit.get('Team0Objective0Action0', 'FlagID'), 'field')
        self.assertEqual(fit.get('Team0Objective3', 'Priority'), '2')

    def test_the_wave_waits_on_its_objectives_index(self):
        files, _ = self.t.build()
        wave = files['data/missions/warriors/t1_wave_hangar_field.abl']
        self.assertIn('checkObjectiveStatus(1) == 1', wave)
        self.assertIn('300.0', wave)

    def test_autoplay_attacks_the_building_by_its_part_id(self):
        # the cell formula names nothing for some buildings (mc2_03's fuel tank)
        files, _ = self.t.build(autoplay=True)
        auto = files['data/missions/warriors/t1_autoplay.abl']
        self.assertIn('coreMoveTo(approach1, 0)', auto)
        self.assertIn('approach1[0] = 520.0', auto)   # the map start nearest the building
        self.assertIn('coreAttack(122301, TACORDER_PARAM_PURSUE + TACORDER_PARAM_OBLITERATE)', auto)
        self.assertNotIn('getTerrainObjectPartID', auto)
        self.assertIn('checkObjectiveStatus(2) == 1', auto)
        # the wave marches on the field: the autoplay waits for it there
        self.assertIn('point2[0] = 300.0', auto)
        fit = vc.parse_fit(files['data/missions/t1.fit'], 't1')
        self.assertEqual(fit.get('Warrior1', 'Brain'), 't1_autoplay')

    def test_purchase_components_come_from_a_stock_list(self):
        files, _ = self.t.build()
        self.assertIn('l Component1 = 25', files['data/missions/purchase_t1.fit'])

    def test_purchase_components_cover_each_mechs_loadout(self):
        # a mech is on sale only when every MechLab component of its loadout
        # is listed (variantOnSale); the stock list that names the werewolf
        # may not cover it. Components with no icon (engine, ammo) never
        # count (LogisticsComponent::init)
        def comp(cid, kind, icon):
            return ','.join([str(cid), kind, 'x'] + ['0'] * 20 + [icon])
        self.t.put('objects/compbas.csv', '\n'.join(
            ['Component Table,Type', comp(1, 'Engine', ''), comp(7, 'Weapon', 'w.tga'),
             comp(155, 'EnergyWeapon', 'flamer.tga'), comp(201, 'Ammo', '0')]) + '\n')
        rows = ['x,,,,'] * 97
        rows[25] = 'Item0MasterId,91,-1,-1,1,Fusion Engine'
        rows[26] = 'Item1MasterId,20,-1,-1,155,Flamer Array'
        rows[27] = 'Item2MasterId,20,-1,-1,201,Ammo'
        rows[28] = 'Item3MasterId,94,-1,-1,255,EMPTY!'
        self.t.put('objects/werewolf.csv', '\n'.join(rows) + '\n')
        self.t.data = vc.DataTree([self.t.root])     # it indexes the files it is given
        files, _ = self.t.build()
        fit = vc.parse_fit(files['data/missions/purchase_t1.fit'], 'p')
        comps = sorted(int(v) for k, v in fit.blocks['Components'].items() if k.startswith('component'))
        self.assertEqual(comps, [7, 25, 155])

    def test_a_mech_with_no_csv_is_an_error_when_the_tree_has_compbas(self):
        self.t.put('objects/compbas.csv', 'Component Table,Type\n' + ','.join(
            ['155', 'EnergyWeapon', 'x'] + ['0'] * 20 + ['flamer.tga']) + '\n')
        self.t.data = vc.DataTree([self.t.root])
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build()
        self.assertIn('objects/werewolf.csv', str(cm.exception))


TRAIN = """
[[unit]]
side = "enemy"
unit = "Harasser"
at = [10, 20]
group = "cars"
brain = "idle"

[[unit]]
side = "enemy"
unit = "Harasser"
at = [10, 20]
group = "cars"
brain = "idle"

[[train]]
cars = "cars"
track = [[0, 0], [500, 0], [500, 250.5]]
spacing = 80
speed = 12
acceleration = 2
"""


class Trains(unittest.TestCase):
    """[[train]]: the [Trains] blocks code/train_fit.h reads."""

    def setUp(self):
        self.t = Tree(self)

    def fit(self, train=TRAIN):
        files, _ = self.t.build(SPEC + train)
        return files, vc.parse_fit(files['data/missions/t1.fit'], 't1')

    def test_a_mission_without_a_train_has_no_blocks(self):
        files, _ = self.t.build()
        self.assertNotIn('[Trains]', files['data/missions/t1.fit'])
        self.assertNotIn('setTrainSpeed', files['data/missions/t1.abl'])

    def test_cars_are_the_groups_parts_in_order(self):
        _, fit = self.fit()
        self.assertEqual(fit.get('Trains', 'NumTrains'), '1')
        self.assertEqual(fit.get('Train0', 'NumCars'), '2')
        # SPEC has three units: the cars are parts 4 and 5
        self.assertEqual((fit.get('Train0', 'Car0'), fit.get('Train0', 'Car1')), ('4', '5'))
        self.assertEqual(fit.get('Part4', 'CSVFile'), 'Harasser')

    def test_track_spacing_and_speed(self):
        _, fit = self.fit()
        self.assertEqual(fit.get('Train0', 'NumPoints'), '3')
        self.assertEqual(fit.get('Train0', 'Point2X'), '500.000000')
        self.assertEqual(fit.get('Train0', 'Point2Y'), '250.500000')
        self.assertEqual(fit.get('Train0', 'Spacing'), '80.000000')
        self.assertEqual(fit.get('Train0', 'Speed'), '12.000000')
        self.assertEqual(fit.get('Train0', 'Acceleration'), '2.000000')
        self.assertIsNone(fit.get('Train0', 'Start'))

    def test_the_cars_get_a_brain_that_gives_no_orders(self):
        files, fit = self.fit()
        self.assertEqual(fit.get('Warrior4', 'Brain'), 't1_idle')
        self.assertIn('fsm t1_idle;', files['data/missions/warriors/t1_idle.abl'])

    def test_a_departure_time_leaves_the_start_to_the_script(self):
        files, fit = self.fit(TRAIN + 'depart = 30\nstart = 160\n')
        self.assertEqual(fit.get('Train0', 'Speed'), '0.000000')
        self.assertEqual(fit.get('Train0', 'Start'), '160.000000')
        script = files['data/missions/t1.abl']
        self.assertIn('getTime >= 30.000000', script)
        self.assertIn('setTrainSpeed(0, 12.000000);', script)

    def test_a_train_rams_only_when_told_to(self):
        _, fit = self.fit()
        self.assertIsNone(fit.get('Train0', 'RamDamage'))
        _, fit = self.fit(TRAIN + 'ram_damage = 190\n')
        self.assertEqual(fit.get('Train0', 'RamDamage'), '190.000000')
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC + TRAIN + 'ram_damage = -1\n')
        self.assertIn('ram_damage', str(cm.exception))
        with self.assertRaises(bm.SpecError):
            self.t.build(SPEC + TRAIN + 'ram_damage = 10001\n')

    def test_the_built_mission_validates(self):
        files, _ = self.fit()
        out = self.t.write(files)
        issues = vc.check_mission(vc.DataTree([out, self.t.root]), 't1')
        self.assertEqual([str(i) for i in issues], [])

    def fails(self, old, new, words):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC + TRAIN.replace(old, new))
        self.assertIn(words, str(cm.exception))

    def test_errors(self):
        self.fails('cars = "cars"', 'cars = "nobody"', 'cars must name an enemy group')
        self.fails('track = [[0, 0], [500, 0], [500, 250.5]]', 'track = [[0, 0]]', '2 to 1024 points')
        self.fails('track = [[0, 0], [500, 0], [500, 250.5]]', 'track = [[5, 5], [5, 5]]', 'no length')
        self.fails('spacing = 80', 'spacing = 0', 'spacing must be above 0')
        self.fails('spacing = 80', 'spacing = 800', 'more room than its track has')
        self.fails('acceleration = 2', 'acceleration = 2\n\n[[train]]\ncars = "cars"\ntrack = [[0, 0], [1, 1]]',
                   'already a train')

    def test_a_mech_cannot_be_a_car(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC + TRAIN.replace('unit = "Harasser"', 'unit = "Werewolf"', 1))
        self.assertIn('not a ground vehicle', str(cm.exception))


class AddOnUnits(unittest.TestCase):
    """--mod: the vehicle types of a mod's movobj_add.fit (code/movobj.h)."""

    TABLE = """FITini

[3900]
l ObjectTypeNum = 3
st CSVname = "TrainEngine"

[3950]
l ObjectTypeNum = 1
st CSVname = "shed"

[notes]
st CSVname = "nothing"

FITend
"""

    def test_vehicles_only_by_file_name(self):
        self.assertEqual(bm.addon_units(self.TABLE), {'trainengine': ('TrainEngine', 3900, 2)})

    def test_a_spec_names_one_as_a_unit(self):
        t = Tree(self)
        units = bm.unit_table(t.data)
        units.update(bm.addon_units(self.TABLE))
        spec = SPEC.replace('unit = "Harasser"', 'unit = "trainengine"', 1)
        self.assertNotEqual(spec, SPEC)
        files, _ = bm.build(spec, t.data, t.catalogue, units, False)
        fit = files['data/missions/t1.fit']
        self.assertIn('ul ObjectNumber = 3900', fit)
        self.assertIn('st CSVFile = "TrainEngine"', fit)


def write_mod(test, parent, name='trains', table=None):
    """A mod folder holding an add-on table, for --mod; its path."""
    mod = os.path.join(parent, 'mods', name)
    os.makedirs(os.path.join(mod, 'data', 'objects'))
    with open(os.path.join(mod, 'data', 'objects', 'movobj_add.fit'), 'w') as f:
        f.write(AddOnUnits.TABLE if table is None else table)
    return mod


class ModUnits(unittest.TestCase):
    """all_units: the stock table and each --mod folder's, for every builder."""

    def test_stock_units_and_the_mods(self):
        t = Tree(self)
        units = bm.all_units(t.data, [write_mod(self, t.dir.name)])
        self.assertEqual(units['trainengine'], ('TrainEngine', 3900, 2))
        self.assertIn('werewolf', units)
        self.assertEqual(bm.all_units(t.data), bm.unit_table(t.data))

    def test_a_folder_without_a_table_is_refused(self):
        t = Tree(self)
        with self.assertRaises(bm.SpecError) as cm:
            bm.all_units(t.data, [os.path.join(t.dir.name, 'mods', 'nothing')])
        self.assertIn('--mod', str(cm.exception))


class Errors(unittest.TestCase):
    def setUp(self):
        self.t = Tree(self)

    def fails(self, old, new, words):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace(old, new, 1))
        self.assertIn(words, str(cm.exception))

    def test_unknown_unit(self):
        self.fails('unit = "Werewolf"', 'unit = "Atlas"', 'no stock mission uses')

    def test_start_out_of_range(self):
        self.fails('at = 0', 'at = 9', 'starts 0 to 3')

    def test_unknown_map(self):
        self.fails('map = "stock"', 'map = "nowhere"', 'not in the catalogue')

    def test_no_such_building(self):
        self.fails('building = "Hangar"', 'building = "Silo"', 'no building named Silo')

    def test_empty_group(self):
        self.fails('units = "wave"', 'units = "nobody"', 'no enemy units in group nobody')

    def test_after_must_be_an_objective(self):
        self.fails('after = "field"', 'after = "nowhere"', 'not an objective')

    def test_wave_release_must_be_an_objective(self):
        self.fails('release = "hangar"', 'release = "later"', 'release later')

    def test_bad_toml(self):
        self.fails('[mission]', '[mission', 'not valid TOML')

    def test_no_stock_list_sells_the_mechs(self):
        self.fails('mechs = ["werewolf"]', 'mechs = ["atlas"]', 'no stock purchase file sells')

    def test_ids_must_be_abl_identifiers(self):
        # they become ABL module, fsm and file names
        self.fails('id = "t1"', 'id = "t-1"', 'letters, digits and _')
        self.fails('id = "hangar"', 'id = "the hangar"', 'letters, digits and _')
        self.fails('group = "wave"', 'group = "wave 2"', 'letters, digits and _')

    def test_numbers_must_be_numbers(self):
        self.fails('kind = "reach"', 'kind = "reach"\nreward = "lots"', 'reward must be a number')
        self.fails('at = 0', 'at = 0.5', 'at must be a start number or [x, y]')

    def test_a_primary_objective_is_needed(self):
        spec = SPEC
        for oid in ('field', 'hangar', 'wave'):
            spec = spec.replace('id = "%s"\n' % oid, 'id = "%s"\nsecondary = true\n' % oid)
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(spec)
        self.assertIn('no primary objective', str(cm.exception))

    def test_a_far_approach_must_be_given(self):
        far = SPEC.replace('near = [450, 650]', 'near = [-2900, 50]')   # the other Hangar, no start near it
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(far)
        self.assertIn('approach', str(cm.exception))
        files, _ = self.t.build(far.replace('near = [-2900, 50]', 'near = [-2900, 50]\napproach = [-2800, 0]'),
                                autoplay=True)
        self.assertIn('approach1[0] = -2800.0', files['data/missions/warriors/t1_autoplay.abl'])


CONVOY = 'brain = "convoy"\nroute = [[400, 400], [600, 700]]\n'
PROTECT = '[[objective]]\nid = "keep"\nkind = "protect"\nbuilding = "Hangar"\nnear = [450, 650]\n'


class Kinds(unittest.TestCase):
    """The objective kinds and options the Thorin campaign needs."""

    def setUp(self):
        self.t = Tree(self)

    def fit(self, spec, autoplay=False):
        files, model = self.t.build(spec, autoplay=autoplay)
        self.files = files
        return vc.parse_fit(files['data/missions/t1.fit'], 't1'), model

    def test_capture_units_names_each_unit(self):
        fit, _ = self.fit(SPEC.replace('kind = "destroy_units"\nunits = "guards"',
                                       'kind = "capture_units"\nunits = "guards"'))
        b = 'Team0Objective3Condition0'
        self.assertEqual(fit.get(b, 'ConditionSpeciesString'), 'CaptureSpecificUnit')
        self.assertEqual(fit.get(b, 'ConditionSpecies'), '14')
        self.assertEqual(fit.get(b, 'PositionX'), '900.000000')

    def test_drive_off_counts_dead_or_fled(self):
        fit, _ = self.fit(SPEC.replace('kind = "destroy_units"\nunits = "guards"',
                                       'kind = "drive_off"\nunits = "guards"'))
        b = 'Team0Objective3Condition0'
        self.assertEqual(fit.get(b, 'ConditionSpeciesString'), 'DeadOrFledSpecificEnemyUnit')
        self.assertEqual(fit.get(b, 'ConditionSpecies'), '13')

    def test_a_deadline_is_a_failure_condition_on_time(self):
        fit, _ = self.fit(SPEC.replace('near = [450, 650]', 'near = [450, 650]\ndeadline = 300'))
        self.assertEqual(fit.get('Team0Objective1', 'NumFailureConditions'), '1')
        b = 'Team0Objective1FailureCondition0'
        self.assertEqual(fit.get(b, 'FailureConditionSpeciesString'), 'ElapsedMissionTime')
        self.assertEqual(fit.get(b, 'FailureConditionSpecies'), '23')
        self.assertEqual(fit.get(b, 'Time'), '300.000000')

    def test_protect_a_building_until_an_objective(self):
        # succeeds when "wave" succeeds (its flag), fails if the Hangar falls first
        fit, _ = self.fit(SPEC.replace('[purchase]', PROTECT + 'until = "wave"\nsecondary = true\n\n[purchase]'))
        b = 'Team0Objective4'
        self.assertEqual(fit.get(b + 'Condition0', 'ConditionSpeciesString'), 'BooleanFlagIsSet')
        self.assertEqual(fit.get(b + 'Condition0', 'FlagID'), 'wave')
        self.assertEqual(fit.get(b + 'FailureCondition0', 'FailureConditionSpeciesString'), 'DestroySpecificStructure')
        self.assertEqual(fit.get(b + 'FailureCondition0', 'CellX'), '40')
        # the objective it waits on sets the flag
        self.assertEqual(fit.get('Team0Objective2Action0', 'FlagID'), 'wave')
        issues = vc.check_mission(vc.DataTree([self.t.write(self.files), self.t.root]), 't1')
        self.assertEqual([str(i) for i in issues], [])

    def test_protect_needs_until(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('[purchase]', PROTECT + 'secondary = true\n\n[purchase]'))
        self.assertIn('until', str(cm.exception))

    def test_variant_and_paint(self):
        fit, _ = self.fit(SPEC.replace('at = 0\n', 'at = 0\nvariant = 2\npaint = "enemy"\n', 1))
        self.assertEqual(fit.get('Part1', 'VariantNumber'), '2')
        self.assertEqual(fit.get('Part1', 'BaseColor'), str(bm.COLORS[('enemy', 1)][0]))

    def test_part_ids_follow_the_group_blocks(self):
        # 512 + commander * 16 * 12 + group * 12 + mate (calcPartId)
        _, model = self.fit(SPEC)
        self.assertEqual(bm.part_ids(model['parts']), [512, 512 + 192, 512 + 192 + 12])

    def guards(self, keys):
        return self.fit(SPEC.replace('group = "guards"\nbrain = "guard"\n', 'group = "guards"\n' + keys))

    def test_convoy_drives_its_route_and_ignores_contacts(self):
        fit, _ = self.guards(CONVOY)
        self.assertEqual(fit.get('Warrior2', 'Brain'), 't1_convoy_guards')
        abl = self.files['data/missions/warriors/t1_convoy_guards.abl']
        self.assertIn('convoyPath[1, 0] = 600.0', abl)
        self.assertIn('convoyState[1] = 2', abl)
        self.assertIn('convoyState[4] = 0', abl)          # from the first point, not the nearest
        self.assertIn('corePatrol(convoyState, convoyPath, -1)', abl)
        self.assertNotIn('trans noWeapons', abl)          # trucks carry no weapons
        self.assertIn('released = true;', abl.split('function update')[0])

    def test_convoy_released_by_an_objective(self):
        self.guards(CONVOY + 'release = "field"\n')
        abl = self.files['data/missions/warriors/t1_convoy_guards.abl']
        self.assertIn('checkObjectiveStatus(0) == 1', abl)
        self.assertNotIn('released = true;', abl.split('function update')[0])

    def test_convoy_needs_a_route(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.guards('brain = "convoy"\n')
        self.assertIn('route', str(cm.exception))

    def test_a_group_shares_one_route(self):
        spec = SPEC.replace('group = "guards"\nbrain = "guard"\n', 'group = "guards"\n' + CONVOY)
        spec = spec.replace('[[objective]]', '[[unit]]\nside = "enemy"\nunit = "Harasser"\nat = 3\n'
                            'group = "guards"\nbrain = "convoy"\nroute = [[1, 1]]\n\n[[objective]]', 1)
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(spec)
        self.assertIn('group guards', str(cm.exception))

    def test_withdraw_on_an_objective(self):
        fit, _ = self.guards('brain = "guard"\nwithdraw = "hangar"\nexit = [0, 10]\n')
        self.assertEqual(fit.get('Warrior2', 'Brain'), 't1_guard_guards_withdraw')
        abl = self.files['data/missions/warriors/t1_guard_guards_withdraw.abl']
        self.assertIn('checkObjectiveStatus(1) == 1', abl)
        self.assertIn('exitPath[0, 1] = 10.0', abl)
        self.assertIn('corePatrol(exitState, exitPath, -1)', abl)
        self.assertIn('orderWithdraw;', abl)

    def test_a_convoy_can_withdraw_too(self):
        self.guards(CONVOY + 'withdraw = "field"\nexit = [0, 0]\n')
        self.assertIn('orderWithdraw;', self.files['data/missions/warriors/t1_convoy_guards_withdraw.abl'])

    def test_withdraw_needs_an_exit_and_an_objective(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.guards('brain = "guard"\nwithdraw = "hangar"\n')
        self.assertIn('exit', str(cm.exception))
        with self.assertRaises(bm.SpecError) as cm:
            self.guards('brain = "guard"\nwithdraw = "nothing"\nexit = [0, 0]\n')
        self.assertIn('not an objective', str(cm.exception))

    def test_an_off_map_start_is_refused(self):
        self.t.catalogue['stock']['starts'][1]['offmap'] = True
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC)
        self.assertIn('off-map', str(cm.exception))

    def test_the_default_approach_skips_off_map_starts(self):
        self.t.catalogue['stock']['starts'][3]['offmap'] = True    # the one by the Hangar
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC)
        self.assertIn('approach', str(cm.exception))

    def test_defect_turns_buildings_on_success(self):
        # when "hangar" succeeds, the mission script hands the named
        # building to the player's team (a Gate Control: its gates follow)
        fit, _ = self.fit(SPEC.replace('after = "field"\n', 'after = "field"\n'
                                       'defect = [{building = "Hangar", near = [450, 650]}]\n', 1))
        script = self.files['data/missions/t1.abl']
        self.assertIn('if ((not defected1) and (checkObjectiveStatus(1) == 1)) then', script)
        self.assertIn('objectChangeSides(122301, 0);', script)

    def test_neutral_buildings_start_on_no_side(self):
        # a reused map's own Turret Control, set to no side (-1) when the
        # mission starts: its turrets follow it and fire on no one
        self.fit(SPEC.replace('briefing = "Go."\n', 'briefing = "Go."\n'
                              'neutral = [{building = "Hangar", near = [450, 650]}]\n', 1))
        script = self.files['data/missions/t1.abl']
        init = script[script.index('function init;'):script.index('endfunction;')]
        self.assertIn('objectChangeSides(122301, -1);', init)

    def test_neutral_needs_a_building_with_a_part_id(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('briefing = "Go."\n', 'briefing = "Go."\n'
                                      'neutral = [{building = "Nothing", near = [0, 0]}]\n', 1))
        self.assertIn('Nothing', str(cm.exception))

    def test_defect_needs_a_building_with_a_part_id(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('after = "field"\n', 'after = "field"\n'
                                      'defect = [{building = "Nothing", near = [0, 0]}]\n', 1))
        self.assertIn('Nothing', str(cm.exception))

    def test_duds_stop_a_unit_firing(self):
        # from the objective on, no target priorities and no target: the
        # unit keeps moving but its sabotaged ammunition never fires
        spec = SPEC.replace('release = "hangar"\ntarget = "field"\n',
                            'release = "hangar"\ntarget = "field"\nduds = "hangar"\n')
        fit, _ = self.fit(spec)
        self.assertEqual(fit.get('Warrior3', 'Brain'), 't1_wave_hangar_field_wave_duds')
        abl = self.files['data/missions/warriors/t1_wave_hangar_field_wave_duds.abl']
        self.assertIn('if ((not duds) and (checkObjectiveStatus(1) == 1)) then', abl)
        self.assertIn('setTargetPriority(1, TARGET_PRIORITY_NONE, 0, 0, 0);', abl)
        # cleared after the pilot events, which could pick a target again
        update = abl.split('function update')[1].split('endfunction')[0]
        self.assertGreater(update.index('setTarget(-1, 0);'), update.index('getNextPilotEvent'))

    def test_duds_not_on_a_convoy(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.guards(CONVOY + 'duds = "field"\n')
        self.assertIn('duds', str(cm.exception))

    def test_duds_must_name_an_objective(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.guards('brain = "guard"\nduds = "never"\n')
        self.assertIn('not an objective', str(cm.exception))

    def test_capture_building(self):
        # a building's team changes to the captor's (a Gate Control then
        # opens its gates for the player: code/gate.cpp)
        fit, _ = self.fit(SPEC.replace('kind = "destroy_building"', 'kind = "capture_building"'), autoplay=True)
        b = 'Team0Objective1Condition0'
        self.assertEqual(fit.get(b, 'ConditionSpeciesString'), 'CaptureSpecificStructure')
        self.assertEqual(fit.get(b, 'ConditionSpecies'), '15')
        self.assertEqual(fit.get(b, 'CellX'), '40')
        auto = self.files['data/missions/warriors/t1_autoplay.abl']
        self.assertIn('coreMoveTo(approach1, 0);\n\t\tcoreCapture(122301, 0);', auto)

    def test_a_deadline_cannot_go_on_a_protect(self):
        # the engine fails an objective only when all its failure conditions
        # succeed: a deadline would need the building lost as well
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('[purchase]', PROTECT + 'until = "wave"\ndeadline = 60\nsecondary = true\n\n'
                                      '[purchase]'))
        self.assertIn('deadline', str(cm.exception))

    def test_a_group_shares_one_withdraw(self):
        spec = SPEC.replace('group = "guards"\nbrain = "guard"\n',
                            'group = "guards"\nbrain = "guard"\nwithdraw = "hangar"\nexit = [0, 0]\n')
        spec = spec.replace('[[objective]]', '[[unit]]\nside = "enemy"\nunit = "Harasser"\nat = 3\n'
                            'group = "guards"\nbrain = "guard"\nwithdraw = "field"\nexit = [0, 0]\n\n'
                            '[[objective]]', 1)
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(spec)
        self.assertIn('withdraw', str(cm.exception))

    def test_too_many_enemy_groups(self):
        # part ids hold 16 group blocks per commander (calcPartId)
        extra = ''.join('[[unit]]\nside = "enemy"\nunit = "Harasser"\nat = [%d, 100]\ngroup = "g%d"\n\n'
                        % (10 * k, k) for k in range(15))
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('[[objective]]', extra + '[[objective]]', 1))
        self.assertIn('16', str(cm.exception))

    def test_autoplay_needs_something_to_play(self):
        spec = SPEC.replace('kind = "reach"\narea = [300, 300]\n',
                            'kind = "reach"\narea = [300, 300]\nsecondary = true\n')
        for oid in ('hangar', 'wave'):
            spec = spec.replace('id = "%s"\n' % oid, 'id = "%s"\nsecondary = true\n' % oid)
        spec = spec.replace('[purchase]', PROTECT + 'until = "wave"\n\n[purchase]')
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(spec, autoplay=True)
        self.assertIn('autoplay', str(cm.exception))

    def test_no_on_map_start_to_approach_from(self):
        for s in self.t.catalogue['stock']['starts']:
            s['offmap'] = True
        spec = SPEC.replace('at = 0\n', 'at = [100, 200]\n', 1).replace('at = 1\n', 'at = [900, 950]\n')
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(spec.replace('at = 2\n', 'at = [950, 900]\n'))
        self.assertIn('approach', str(cm.exception))
        self.assertIn('no on-map start', str(cm.exception))

    def test_autoplay_fits_the_engines_state_limit(self):
        # nine states per fsm (MAX_STATE_HANDLES_PER_MODULE 10, handle 0
        # unused): one state per objective, captures and approaches inside it
        self.fit(SPEC.replace('kind = "destroy_units"\nunits = "wave"', 'kind = "capture_units"\nunits = "wave"'),
                 autoplay=True)
        auto = self.files['data/missions/warriors/t1_autoplay.abl']
        self.assertLessEqual(len(re.findall(r'^state ', auto, re.M)), bm.MAX_FSM_STATES)
        self.assertNotIn('state s1a', auto)
        self.assertIn('state start;', auto)

    def test_autoplay_refuses_more_objectives_than_states(self):
        extra = ''.join('[[objective]]\nid = "r%d"\nkind = "reach"\narea = [%d, 300]\n\n' % (k, 100 * k)
                        for k in range(4))
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('[purchase]', extra + '[purchase]'), autoplay=True)
        self.assertIn('autoplay', str(cm.exception))
        files, _ = self.t.build(SPEC.replace('[purchase]', extra + '[purchase]'))   # fine without autoplay
        self.assertNotIn('data/missions/warriors/t1_autoplay.abl', files)

    def test_autoplay_captures_by_part_id(self):
        self.fit(SPEC.replace('kind = "destroy_units"\nunits = "wave"', 'kind = "capture_units"\nunits = "wave"'),
                 autoplay=True)
        self.assertIn('coreCapture(%d, 0)' % (512 + 192 + 12), self.files['data/missions/warriors/t1_autoplay.abl'])


class Defaults(unittest.TestCase):
    def test_player_pilots_differ_by_default(self):
        t = Tree(self)
        spec = SPEC.replace('[[unit]]\nside = "enemy"',
                            '[[unit]]\nside = "player"\nunit = "Werewolf"\nat = [120, 220]\n\n[[unit]]\nside = "enemy"', 1)
        _, model = t.build(spec)
        pilots = [p['pilot'] for p in model['parts'] if p['side'] == 'player']
        self.assertEqual(len(pilots), len(set(pilots)), pilots)

    def test_autoplay_plays_a_secondary_a_primary_waits_on(self):
        t = Tree(self)
        spec = SPEC.replace('id = "field"\n', 'id = "field"\nsecondary = true\n')
        files, _ = t.build(spec, autoplay=True)
        auto = files['data/missions/warriors/t1_autoplay.abl']
        self.assertIn('patrolPath0[0, 0] = 300.0', auto)    # the field is played first


class Cutscenes(unittest.TestCase):
    """[[cutscene]]: cuts played in the mission itself, at its start, when an
    objective succeeds, and as it is won or lost
    (planning/future-features/INGAME-CUTSCENES.md)."""

    FLY = ('[[cutscene]]\nwhen = "start"\nvoice = "t1_intro"\n'
           'fly_in = { seconds = 6.0, over = "hangar", orbit = 90.0, altitude = 1400.0, tilt = 50.0 }\n\n')
    LOOK = '[[cutscene]]\nwhen = "%s"\nlook = { at = "hangar", seconds = 5.0, orbit = 40.0, altitude = 800.0 }\n\n'

    def setUp(self):
        self.t = Tree(self)

    def script(self, cut):
        files, _ = self.t.build(SPEC.replace('[purchase]', cut + '[purchase]'))
        return files['data/missions/t1.abl']

    @staticmethod
    def block(s, head):
        # the if block that starts with head, to its endif at the same depth
        i = s.index(head)
        depth = len(s[s.rindex('\n', 0, i) + 1:i])
        end = s.index('\n' + '\t' * depth + 'endif;', i)
        return s[i:end]

    @classmethod
    def then(cls, s, head):
        # the block's then part, without its else
        block = cls.block(s, head)
        i = s.index(head)
        return block.split('\n' + s[s.rindex('\n', 0, i) + 1:i] + 'else\n')[0]

    def test_no_cutscene_no_movie_mode(self):
        files, _ = self.t.build(SPEC)
        self.assertNotIn('SetMovieMode', files['data/missions/t1.abl'])

    def test_a_cut_reads_the_view_and_gives_it_back(self):
        s = self.script(self.FLY)
        begin = self.block(s, 'if (cutPlaying == 0) then')
        for line in ('getCameraPosition(cutView);', 'getCameraRotation(cutRot);', 'cutRot[2] = getCameraAltitude;',
                     'cutFov = getCameraZoom;', 'SetMovieMode;', 'cutPlaying = 1;'):
            self.assertIn(line, begin)
        self.assertIn('playWave("t1_intro", 0);', self.block(s, 'if (isVR) then').split('else')[1])
        # the end, by time or by the player's Escape, puts the view back
        end = self.block(s, 'if ((cutE >= 6.000) or (forceMovieEnd == 1)) then')
        self.assertLess(end.index('setCameraPosition(cutView);'), end.index('endMovieNow;'))
        for line in ('setCameraRotation(cutRot);', 'setCameraZoom(cutFov);', 'cutPlaying = 0;', 'cutDone1 = 1;'):
            self.assertIn(line, end)

    def test_fly_in_starts_over_its_objective(self):
        s = self.script(self.FLY)
        # the hangar's point, 1400 out, tilted 50, turned 90 round
        self.assertIn('cutPos[0] = 500.500 + (cutView[0] - 500.500) * u;', s)
        self.assertIn('cutPos[1] = 600.250 + (cutView[1] - 600.250) * u;', s)
        self.assertIn('cutCam[2] = 1400.000 + (cutRot[2] - 1400.000) * u;', s)
        self.assertIn('cutCam[0] = 50.000 + (cutRot[0] - 50.000) * u;', s)
        self.assertIn('cutCam[1] = cutRot[1] - 90.000 * (1.0 - u);', s)
        self.assertIn('u = u * u * (3.0 - 2.0 * u);', s)

    def test_fly_in_over_a_point_with_the_start_tilt(self):
        s = self.script('[[cutscene]]\nwhen = "start"\nfly_in = { over = [10, 20] }\n\n')
        self.assertIn('cutPos[0] = 10.000 + (cutView[0] - 10.000) * u;', s)
        self.assertIn('cutCam[0] = cutRot[0];', s)
        self.assertNotIn('playWave', s)

    def test_a_negative_point_has_no_double_minus(self):
        # ABL takes "x - -5" as a syntax error
        s = self.script('[[cutscene]]\nwhen = "start"\nfly_in = { over = [-4970, -3306] }\n\n')
        self.assertIn('cutPos[0] = -4970.000 + (cutView[0] + 4970.000) * u;', s)
        self.assertNotIn('- -', s)

    def vr_steps(self, s):
        # the headset's cut, after its begin: steps 1 to 4, each in the
        # last one's else
        vr = self.block(s, 'if (cutVR == 0) then')
        return vr[vr.rindex('\n', 0, vr.index('if (cutVR == 1) then')):]

    def test_in_the_headset_held_views_and_fades(self):
        # the head is the camera there: no moving camera, the shot's first
        # pose held between fades to black
        s = self.script(self.FLY)
        begin = self.block(s, 'if (isVR) then').split('else')[0]
        self.assertIn('fadeToColor(4278190080, 1.0);', begin)
        self.assertIn('cutVR = 1;', begin)
        self.assertNotIn('playWave', begin)
        vr = self.vr_steps(s)
        show = self.block(vr, 'if (cutVR == 1) then')
        # black first, then the pose (the fly-in high over its point, u = 0),
        # the voice and the fade in
        self.assertIn('if (cutE >= 1.1) then', show)
        self.assertLess(show.index('u = 0.0;'), show.index('cutPos[0] = 500.500 + (cutView[0] - 500.500) * u;'))
        self.assertLess(show.index('setCameraRotation(cutCam);'), show.index('playWave("t1_intro", 0);'))
        self.assertIn('fadeToColor(0, 1.0);', show)
        self.assertNotIn('u = (getTime', vr)
        self.assertNotIn('3.0 - 2.0 * u', vr)
        # held for the shot's length (6 s), or to Escape once the fade is in
        hold = self.block(vr, 'if (cutVR == 2) then')
        self.assertIn('setCameraPosition(cutPos);', hold)
        self.assertIn('if (cutE >= 6.000) then', hold)
        self.assertIn('if (forceMovieEnd == 1) then', hold)
        # then black, the player's view, the fade in, and done
        back = self.block(vr, 'if (cutVR == 3) then')
        self.assertLess(back.index('setCameraPosition(cutView);'), back.index('fadeToColor(0, 1.0);'))
        done = back[back.index('cutVR = 4;'):]
        self.assertLess(done.index('endMovieNow;'), done.index('cutDone1 = 1;'))
        self.assertIn('cutVR = 0;', done)
        self.assertNotIn(' and ', vr)

    def test_in_the_headset_a_look_and_a_staged_shot_hold_their_start(self):
        look = self.vr_steps(self.script(self.LOOK % 'field'))
        self.assertIn('cutCam[1] = cutRot[1] + 40.000 * u;', self.block(look, 'if (cutVR == 2) then'))
        staged = self.vr_steps(self.script(self.STAGED))
        show = staged[:staged.index('if (cutVR == 3) then')]
        # the first key, on the cinematic camera, the headset's own field of view
        self.assertIn('cutCam[0] = -4.000;', show)
        self.assertIn('cutCam[2] = 90.000;', show)
        self.assertIn('setCinematicCamera(true);', show)
        self.assertNotIn('setCameraZoom', show)
        self.assertNotIn('12.000', staged)

    def test_look_circles_a_point(self):
        s = self.script(self.LOOK % 'field')
        self.assertIn('cutPos[0] = 500.500;', s)
        self.assertIn('cutPos[1] = 600.250;', s)
        self.assertIn('cutCam[1] = cutRot[1] + 40.000 * u;', s)
        self.assertIn('cutCam[2] = 800.000;', s)
        self.assertIn('cutCam[0] = cutRot[0];', s)

    def test_an_objective_sets_a_cut_off(self):
        # "field" is objective 0
        s = self.script(self.LOOK % 'field')
        pending = self.block(s, 'if (cutDone1 == 0) then')
        self.assertIn('if (checkObjectiveStatus(0) == 1) then', pending)
        self.assertIn('if (cutPlaying == 0) then', pending)
        self.assertNotIn('ScenarioResult = -1;', s)

    def test_a_win_cut_holds_the_ending(self):
        # the engine ends a won mission 5 s on unless the script returns -1
        s = self.script(self.LOOK % 'win')
        self.assertIn('if (cutDone1 == 0) then\n\t\t\tcutStatus = getObjectivesStatus;', s)
        hold = self.block(s, 'if (cutStatus == 1) then')
        self.assertLess(hold.index('ScenarioResult = -1;'), hold.index('if (cutPlaying == 0) then'))
        end = self.block(s, 'if ((cutE >= 5.000) or (forceMovieEnd == 1)) then')
        self.assertIn('ScenarioResult = PLAYING;', end)
        # in VR too the ending is let go when the cut is done
        self.assertIn('ScenarioResult = PLAYING;', self.vr_steps(s).split('cutVR = 4;')[1])

    def test_a_lose_cut_waits_for_a_loss(self):
        s = self.script(self.LOOK % 'lose')
        self.assertIn('if (cutStatus == 2) then', s)

    def test_an_ending_cancels_the_cuts_still_waiting(self):
        s = self.script(self.LOOK % 'win' + self.LOOK % 'hangar')
        begin = self.block(s, 'if (cutStatus == 1) then')
        self.assertIn('cutDone2 = 1;', begin)
        # the ending's code comes first, so it wins a frame where both fire
        self.assertLess(s.index('if (cutStatus == 1) then'), s.index('if (checkObjectiveStatus(1) == 1) then'))

    def test_the_objectives_are_judged_once_a_frame(self):
        # once for both endings, and only while one waits (ABL evaluates
        # both sides of an "and", so the tests are nested ifs)
        s = self.script(self.LOOK % 'win' + self.LOOK % 'lose')
        self.assertEqual(s.count('getObjectivesStatus'), 1)
        self.assertIn('if ((cutDone1 == 0) or (cutDone2 == 0)) then\n\t\t\tcutStatus = getObjectivesStatus;', s)
        self.assertNotIn(' and ', s[s.index('cutPlaying;'):])

    def test_cutscene_errors(self):
        cases = [('[[cutscene]]\nwhen = "later"\nfly_in = { over = [0, 0] }\n\n', 'when'),
                 ('[[cutscene]]\nwhen = "start"\n\n', 'fly_in'),
                 ('[[cutscene]]\nwhen = "start"\nfly_in = { over = [0, 0] }\nlook = { at = [0, 0] }\n\n',
                  'one of'),
                 ('[[cutscene]]\nwhen = "start"\nfly_in = { over = "nowhere" }\n\n', 'nowhere'),
                 ('[[cutscene]]\nwhen = "win"\nlook = { at = "nowhere" }\n\n', 'nowhere'),
                 ('[[cutscene]]\nwhen = "start"\nfly_in = { over = [0, 0], seconds = 0 }\n\n', 'seconds'),
                 ('[[cutscene]]\nwhen = "start"\nvoice = "a b"\nfly_in = { over = [0, 0] }\n\n', 'voice'),
                 ('[[cutscene]]\nwhen = ["hangar"]\nlook = { at = [0, 0] }\n\n', 'when'),
                 (self.FLY + self.FLY, 'one')]
        for cut, word in cases:
            with self.assertRaises(bm.SpecError, msg=cut) as cm:
                self.script(cut)
            self.assertIn(word, str(cm.exception))

    STAGED = ('[[cutscene]]\nwhen = "win"\nstaged = { keys = [\n'
              '  { t = 0.0, at = "hangar", h = 8.0, tilt = -4.0, yaw = 200.0, dist = 90.0, fov = 40.0 },\n'
              '  { t = 4.0, at = [100.0, -50.0], h = 12.0, tilt = 6.0, yaw = 150.0, dist = 60.0, fov = 30.0 },\n'
              '], seconds = 6.0 }\n\n')

    def test_a_staged_shot_is_on_the_cinematic_camera(self):
        s = self.script(self.STAGED)
        begin = self.block(s, 'if (cutPlaying == 0) then')
        self.assertLess(begin.index('SetMovieMode;'), begin.index('setCinematicCamera(true);'))
        play = self.block(s, 'if (cutPlaying == 1) then')
        self.assertIn('u = cutE / 6.000;', play)
        # straight lines, not eased, so a cut of several keys keeps its pace
        self.assertNotIn('3.0 - 2.0 * u', play)
        # endMovieNow turns the cinematic camera off, after the view is back
        self.assertLess(play.index('setCameraZoom(cutFov);'), play.index('endMovieNow;'))

    def test_a_staged_shot_goes_key_to_key_then_holds(self):
        play = self.block(self.script(self.STAGED), 'if (cutPlaying == 1) then')
        # key 1 to key 2 over u 0 to 4/6, then key 2 held to the end
        first = self.block(play, 'if (u < 0.6667) then')
        self.assertIn('cutPos[0] = 100.000', play)       # the held key's point
        self.assertIn('cutPos[2] = 8.000 + 6.0000 * (u - 0.0000);', first)
        self.assertIn('cutCam[0] = -4.000 + 15.0000 * (u - 0.0000);', first)
        self.assertIn('cutCam[1] = 200.000 - 75.0000 * (u - 0.0000);', first)
        self.assertIn('setCameraZoom(40.000 - 15.0000 * (u - 0.0000));', first)
        self.assertNotIn('- -', play)
        held = self.block(play, 'if (u >= 0.6667) then')
        self.assertIn('cutCam[2] = 60.000;', held)

    def test_staged_errors(self):
        key = '{ t = %s, at = [0, 0]%s }'
        cases = [('staged = { keys = [] }', 'keys'),
                 ('staged = { keys = [%s] }' % (key % ('1.0', '')), 't = 0'),
                 ('staged = { keys = [%s, %s] }' % (key % ('0.0', ''), key % ('0.0', '')), 'after'),
                 ('staged = { keys = [%s, %s] }' % (key % ('0.0', ', fov = 30.0'), key % ('2.0', '')), 'fov'),
                 ('staged = { keys = [%s], seconds = 0.0 }' % (key % ('0.0', '')), 'seconds'),
                 ('staged = { keys = [%s] }' % (key % ('0.0', ', dist = 0.0')), 'dist'),
                 ('staged = { keys = [{ t = 0.0, at = "nowhere" }] }', 'nowhere')]
        for shot, word in cases:
            with self.assertRaises(bm.SpecError, msg=shot) as cm:
                self.script('[[cutscene]]\nwhen = "start"\n%s\n\n' % shot)
            self.assertIn(word, str(cm.exception))

    # a cut of several shots: staged 6 s, a look 5 s, a fly-in 4 s
    SHOTS = ('[[cutscene]]\nwhen = "start"\nvoice = "t1_intro"%s\nshots = [\n'
             '  { staged = { keys = [{ t = 0.0, at = "hangar", fov = 40.0 }, { t = 6.0, at = [100.0, -50.0], '
             'fov = 30.0 }] } },\n'
             '  { look = { at = "hangar", seconds = 5.0, orbit = 40.0, altitude = 800.0 } },\n'
             '  { fly_in = { over = [10, 20], seconds = 4.0 } },\n]\n\n')

    def test_several_shots_play_back_to_back(self):
        s = self.script(self.SHOTS % '')
        begin = self.block(s, 'if (cutPlaying == 0) then')
        # shot 1 is set up as the cut begins: staged, on the cinematic camera
        for line in ('cutShot = 1;', 'setCinematicCamera(true);', 'playWave("t1_intro", 0);'):
            self.assertIn(line, begin)
        self.assertIn('// cut 1: start, staged, look, fly-in', s)
        play = self.then(s, 'if (cutVR == 0) then')
        # the end: the last shot's 4 s, or Escape
        self.assertIn('if (((cutShot == 3) and (cutE >= 4.000)) or (forceMovieEnd == 1)) then', play)
        # each shot's frame from its own clock, picked by cutShot
        one = self.then(play, 'if (cutShot == 1) then\n\t\t\t\t\t\tu = ')
        self.assertIn('u = cutE / 6.000;', one)
        self.assertIn('u = cutE / 5.000;', play)
        self.assertIn('u = cutE / 4.000;', play)
        self.assertIn('cutCam[1] = cutRot[1] + 40.000 * u;', play)

    def test_a_hard_cut_sets_up_the_next_shot_and_its_clock(self):
        play = self.then(self.script(self.SHOTS % ''), 'if (cutVR == 0) then')
        # shot 1's 6 s up: after a staged shot, a look is off the cinematic
        # camera (its height is cutView's) and back at the view's field of
        # view; the clock moves on by exactly 6 s
        enter = self.block(play, 'if (cutE >= 6.000) then')
        for line in ('cutShot = 2;', 'setCinematicCamera(false);', 'setCameraZoom(cutFov);',
                     'cutStart = cutStart + 6.000;', 'cutE = cutE - 6.000;'):
            self.assertIn(line, enter)
        self.assertIn('cutShot = 3;', self.block(play, 'if (cutE >= 5.000) then'))
        # the cuts come before the frame, so the new shot draws on the cut's frame
        self.assertLess(play.index('cutShot = 2;'), play.index('u = cutE / 6.000;'))

    def test_a_staged_shot_after_a_look_turns_the_cinematic_camera_on(self):
        cut = ('[[cutscene]]\nwhen = "win"\nshots = [\n  { look = { at = "hangar", seconds = 2.0 } },\n'
               '  { staged = { keys = [{ t = 0.0, at = "hangar", fov = 40.0 }], seconds = 3.0 } },\n]\n\n')
        s = self.script(cut)
        self.assertIn('setCinematicCamera(false);', self.block(s, 'if (cutPlaying == 0) then'))
        enter = self.block(s, 'if (cutE >= 2.000) then')
        self.assertIn('setCinematicCamera(true);', enter)
        self.assertNotIn('setCameraZoom(cutFov);', enter)       # its keys set their own

    def test_in_the_headset_shots_are_poses_joined_by_a_hard_cut(self):
        vr = self.vr_steps(self.script(self.SHOTS % ''))
        hold = self.block(vr, 'if (cutVR == 2) then')
        # Escape ends the cut once the fade is in, whichever shot is held
        self.assertEqual(hold.count('forceMovieEnd'), 1)
        # once the first fade is in: a hard cut has none to wait for
        self.assertIn('if ((cutShot > 1) or (cutE >= 1.1)) then', hold)
        one = self.then(hold, 'if (cutShot == 1) then')
        self.assertIn('cutPos[2] = 10.000;', one)                # the staged shot's first key
        # held 6 s, then the look's pose at once, on its own clock
        nxt = self.block(one, 'if (cutE >= 6.000) then')
        for line in ('cutShot = 2;', 'setCinematicCamera(false);', 'cutCam[2] = 800.000;',
                     'cutStart = cutStart + 6.000;'):
            self.assertIn(line, nxt)
        self.assertNotIn('fadeToColor', nxt)
        self.assertNotIn('setCameraZoom', nxt)                   # the headset keeps its own
        # the last shot, the fly-in, ends the cut: black, then the view back
        self.assertIn('cutVR = 3;', self.block(hold, 'if (cutE >= 4.000) then'))
        self.assertNotIn('cutVR == 5', vr)

    def test_in_the_headset_shots_can_be_joined_by_a_fade(self):
        vr = self.vr_steps(self.script(self.SHOTS % '\nvr_join = "fade"'))
        one = self.then(self.block(vr, 'if (cutVR == 2) then'), 'if (cutShot == 1) then')
        out = self.block(one, 'if (cutE >= 6.000) then')
        self.assertIn('fadeToColor(4278190080, 1.0);', out)
        self.assertIn('cutVR = 5;', out)
        self.assertNotIn('cutShot', out)
        # once black, the next pose and the fade in: after shot 1, shot 2
        between = self.block(vr, 'if (cutVR == 5) then')
        two = self.then(between, 'if (cutShot == 1) then')
        self.assertIn('cutShot = 2;', two)
        self.assertLess(two.index('cutCam[2] = 800.000;'), two.index('fadeToColor(0, 1.0);'))
        self.assertIn('cutVR = 2;', two)
        self.assertIn('cutShot = 3;', between)

    def test_shots_errors(self):
        look = '{ look = { at = [0, 0] } }'
        cases = [('shots = []', 'shots'),
                 ('look = { at = [0, 0] }\nshots = [%s]' % look, 'shots'),
                 ('shots = [%s, { voice = "x" }]' % look, 'shot 2'),
                 ('shots = [%s, { look = { at = [0, 0] }, voice = "x y" }]' % look, 'wav name'),
                 ('shots = [%s, { look = { at = [0, 0] }, music = 1 }]' % look, 'not music'),
                 ('shots = [{ fly_in = { over = [0, 0] } }, %s]' % look, 'last'),
                 ('shots = [%s, { look = { at = "nowhere" } }]' % look, 'shot 2'),
                 ('vr_join = "wipe"\nshots = [%s]' % look, 'vr_join')]
        for shot, word in cases:
            with self.assertRaises(bm.SpecError, msg=shot) as cm:
                self.script('[[cutscene]]\nwhen = "start"\n%s\n\n' % shot)
            self.assertIn(word, str(cm.exception))

    def test_an_objective_cannot_be_called_win(self):
        # the cut's moments would hide it: when = "win" is the ending
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC.replace('id = "hangar"', 'id = "win"', 1))
        self.assertIn('moment', str(cm.exception))


class DirectedCuts(unittest.TestCase):
    """Cuts whose shots follow a unit, meet an enemy or lift a ship off
    (planning/future-features/INGAME-CUTSCENES.md, "Directed cuts")."""

    BASE = SPEC.replace('side = "player"\nunit', 'side = "player"\nid = "boss"\nunit', 1)
    KEYS = 'seconds = 3, keys = [{ t = 0, h = 20, tilt = -5, yaw = 30, dist = 90 }]'
    SHIP = '[[building]]\nid = "ship"\ntype = 627\nat = [-1024, -800]\n\n'
    LIFT = '{ staged = { seconds = 4, keys = [{ t = 0, at = [0, 0], tilt = 2, yaw = 0, dist = 900 }] }, lift = %s }'

    def setUp(self):
        self.t = Tree(self)
        types = [(pakfile.NUL, b'')] * 627 + [(pakfile.RAW, (Buildings.FIT % (1, 'KuritaDropship')).encode())]
        path = os.path.join(self.t.root, 'objects', 'object2.pak')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(make_pak(types))
        self.t.data = vc.DataTree([self.t.root])
        self.t.catalogue['stock']['side'] = 12800

    def script(self, cut):
        files, _ = self.t.build(self.BASE.replace('[purchase]', self.SHIP + cut + '\n\n[purchase]'))
        return files['data/missions/t1.abl']

    def fails(self, cut, words):
        with self.assertRaises(bm.SpecError, msg=cut) as cm:
            self.script(cut)
        self.assertIn(words, str(cm.exception))

    def test_a_building_has_its_cells_id(self):
        # the catalogue's Hangar: the engine's dump gave 122301 for 500.5, 600.25
        self.assertEqual(bm._terrain_part_id(-1024, -800, 6400), 4096 + 168 * 720 + 126)
        self.assertIsNone(self.t.build()[1]['buildings'] or None)

    def test_a_contact_waits_for_an_enemy_near_and_seen(self):
        s = self.script('[[cutscene]]\nwhen = "contact"\nwithin = 200\nunits = "guards"\n'
                        'staged = { on = "contact", front = "lance", %s }' % self.KEYS)
        self.assertIn('if (cutScan > 1) then', s)      # the group's one unit
        watch = Cutscenes.block(s, 'if (objectStatus(cutFoe) == 0) then')
        for line in ('distanceToPosition(500, cutSide) < 200.0', 'objectVisible(500, cutFoe) == 1', 'SetMovieMode;'):
            self.assertIn(line, watch)
        self.assertLess(watch.index('distanceToPosition'), watch.index('objectVisible'))

    def test_a_contact_holds_the_battle_and_others_run_live(self):
        shot = 'look = { at = "hangar" }'
        held, live = 'holdAction(true);', 'holdAction(false);'
        for head, want in (('when = "contact"', held), ('when = "contact"\naction = "live"', live),
                           ('when = "start"', live), ('when = "start"\naction = "held"', held)):
            s = self.script('[[cutscene]]\n%s\n%s' % (head, shot))
            self.assertEqual([w for w in (held, live) if w in s], [want], head)
            self.assertLess(s.index('SetMovieMode;'), s.index(want))
            self.assertNotIn('getTime', s)      # its clock stands still with the battle

    def test_a_held_cut_blinks_and_speaks_after(self):
        s = self.script('[[cutscene]]\nwhen = "contact"\nafter = "keep_moving"\nlook = { at = "hangar", seconds = 2.4 }')
        self.assertIn('quickFade(4278190080, 0.2);', s)
        self.assertIn('quickFade(0, 0.2);', s)
        self.assertNotIn('fadeToColor', s)      # whole seconds only
        self.assertIn('if (cutE >= 0.3) then', s)
        # once on the screen's path, once in the headset's, with the battle back
        self.assertEqual(s.count('playWave("keep_moving", 0);'), 2)
        for part in s.split('playWave("keep_moving", 0);')[:2]:
            self.assertIn('endMovieNow;', part[-200:])
        s = self.script('[[cutscene]]\nwhen = "contact"\nvr_fade = 2\nlook = { at = "hangar" }')
        self.assertIn('fadeToColor(0, 2.0);', s)

    def test_the_headset_leaves_the_tabletop_in_the_black(self):
        s = self.script('[[cutscene]]\nwhen = "start"\nlook = { at = "hangar" }')
        for switch, fade in (('setCutView(true);', 'cutVR = 2;'), ('setCutView(false);', 'cutVR = 4;')):
            self.assertEqual(s.count(switch), 1)
            between = s[s.index(switch):s.index(fade)]
            self.assertIn('setCameraPosition', between)
            self.assertIn('fadeToColor(0, 1.0);', between)

    def test_a_followed_shot_tracks_its_subject(self):
        s = self.script('[[cutscene]]\nwhen = "start"\nstaged = { on = "boss", front = "field", %s }' % self.KEYS)
        pid = self.t.build(self.BASE)[1]['parts'][0]['part_id']
        self.assertIn('getObjectPosition(%d, cutSubj);' % pid, s)
        self.assertIn('cutSide[0] = 300.000;', s)
        self.assertIn('cutAxis = getCameraYaw(cutSubj, cutSide);', s)
        self.assertIn('cutCam[1] = cutCam[1] + cutAxis;', s)
        self.assertNotIn('- -', s)

    def test_the_lance_is_found_nearest_the_other(self):
        s = self.script('[[cutscene]]\nwhen = "start"\nstaged = { on = "lance", front = "field", %s }' % self.KEYS)
        self.assertLess(s.index('cutSide[0] = '), s.index(', cutSide);'))
        self.assertIn('cutLead = ', s)

    def test_a_lift_gathers_speed_and_meets_the_next(self):
        s = self.script('[[cutscene]]\nwhen = "win"\nend = "black"\nshots = [%s, %s]' % (
            self.LIFT % '{ building = "ship", to = 50 }', self.LIFT % '{ building = "ship", from = 50, to = 800 }'))
        pid = bm._terrain_part_id(-1024, -800, 6400)
        self.assertIn('setObjectLift(%d, cutLift, 56);' % pid, s)
        climbs = re.findall(r'(u = [^;]*;)\n\t*cutLift = ([0-9.]+) \* u \* u;', s)
        self.assertEqual([top for _, top in climbs][:2], ['50.000', '800.000'])
        # the second starts where the first ended: 800 * 0.25 * 0.25
        self.assertIn('0.250', climbs[1][0])

    def test_a_lifted_building_is_set_down_when_the_view_comes_back(self):
        cut = '[[cutscene]]\nwhen = "%s"\nshots = [' + self.LIFT % '{ building = "ship", to = 200 }' + ']'
        self.assertIn('setObjectLift(125182, 0.0, -1);', self.script(cut % 'start'))
        dark = (cut % 'win').replace('"win"', '"win"\nend = "black"')
        self.assertNotIn('setObjectLift(125182, 0.0, -1);', self.script(dark))

    def test_a_skipped_black_ending_stays_on_its_shot(self):
        s = self.script('[[cutscene]]\nwhen = "win"\nend = "black"\nshots = [{ look = { at = "hangar" } }, '
                        '{ voice = "late", look = { at = "hangar" } }]')
        flat = s[s.index('if (cutVR == 0) then'):]
        self.assertIn('cutShot = 2;', Cutscenes.block(flat, 'if (cutFade == 0) then'))
        self.assertIn('if (u > 1.0) then', flat)

    def test_a_black_ending_lets_the_engine_end_it_in_the_dark(self):
        s = self.script('[[cutscene]]\nwhen = "win"\nend = "black"\nlook = { at = "hangar", seconds = 6 }')
        self.assertIn('if ((cutE >= 4.000) or (forceMovieEnd == 1)) then',
                      s.replace('((cutShot == 1) and (cutE >= 4.000))', '(cutE >= 4.000)'))
        self.assertIn('ScenarioResult = PLAYING;', s)
        self.assertNotIn('endMovieNow;', s)

    def test_aboard_hides_the_lance_and_gives_it_back(self):
        s = self.script('[[cutscene]]\nwhen = "start"\naboard = true\nlook = { at = "hangar" }')
        self.assertIn('setObjectHidden(512, true);', s)
        self.assertIn('setObjectHidden(512, false);', s)

    def test_errors(self):
        look = 'look = { at = [0, 0] }'
        for cut, words in (
                ('when = "start"\nstaged = { on = "contact", front = "lance", %s }' % self.KEYS, 'contact cut'),
                ('when = "start"\nstaged = { on = "lance", %s }' % self.KEYS, 'go together'),
                ('when = "start"\nstaged = { on = "lance", front = "lance", %s }' % self.KEYS, 'same'),
                ('when = "start"\nend = "black"\n' + look, 'win or lose'),
                ('when = "start"\nwithin = 100\n' + look, 'contact cut'),
                ('when = "start"\nvr_fade = 0\n' + look, 'vr_fade'),
                ('when = "win"\nend = "black"\nafter = "x"\n' + look, 'after'),
                ('when = "start"\naction = "frozen"\n' + look, '"live" or "held"'),
                ('when = "start"\naction = "held"\nlift = { building = "ship", to = 10 }\n' + look, 'held'),
                ('when = "contact"\nunits = "nobody"\n' + look, 'nobody'),
                ('when = "win"\nlift = { building = "boss", to = 10 }\n' + look, 'building'),
                ('when = "win"\nlift = { building = "ship" }\n' + look, 'above 0')):
            self.fails('[[cutscene]]\n' + cut, words)

    def test_ids_are_one_name_each(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(self.BASE.replace('id = "boss"', 'id = "field"'))
        self.assertIn('taken', str(cm.exception))


class Buildings(unittest.TestCase):
    """[[building]]: a building the map does not have, added to the
    mission's copy of the map."""

    SHIP = '\n[[building]]\ntype = "Kurita Dropship"\nat = [-1024, -800]\nfacing = 180\n'
    FIT = '[ObjectClass]\r\nl ObjectTypeNum=%d\r\n\r\n[ObjectType]\r\nst Name="%s"\r\n'

    def setUp(self):
        self.t = Tree(self)
        types = [(pakfile.NUL, b'')] * 627 + [
            (pakfile.RAW, (self.FIT % (1, 'KuritaDropship')).encode()),
            (pakfile.RAW, (self.FIT % (21, 'CannonTurret')).encode())]
        path = os.path.join(self.t.root, 'objects', 'object2.pak')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(make_pak(types))
        self.t.data = vc.DataTree([self.t.root])

    def placed(self, extra):
        return self.t.build(SPEC + extra)[1]['buildings']

    def fails(self, extra, words):
        with self.assertRaises(bm.SpecError) as cm:
            self.t.build(SPEC + extra)
        self.assertIn(words, str(cm.exception))

    def test_a_type_by_name_neutral_by_default(self):
        self.assertEqual(self.placed(self.SHIP),
                         [{'type': 627, 'x': -1024.0, 'y': -800.0, 'rotation': 180.0, 'team': -1,
                           'id': None, 'part_id': None}])

    def test_a_type_by_number_on_a_side(self):
        b = self.placed('\n[[building]]\ntype = 627\nat = [0, 0]\nside = "player"\n')[0]
        self.assertEqual((b['type'], b['rotation'], b['team']), (627, 0.0, 0))
        b = self.placed('\n[[building]]\ntype = "kuritadropship"\nat = [0, 0]\nside = "enemy"\n')[0]
        self.assertEqual((b['type'], b['team']), (627, 1))

    def test_none_needs_no_object_types(self):
        os.remove(os.path.join(self.t.root, 'objects', 'object2.pak'))
        self.t.data = vc.DataTree([self.t.root])
        self.assertEqual(self.t.build()[1]['buildings'], [])
        self.fails(self.SHIP, 'no loose objects/object2.pak')

    def test_not_a_building_type(self):
        self.fails(self.SHIP.replace('"Kurita Dropship"', '"Union"'), 'Union is not a building type')
        self.fails(self.SHIP.replace('"Kurita Dropship"', '628'), '628 is not a building type')

    def test_a_name_two_types_share_needs_the_number(self):
        with self.assertRaises(bm.SpecError) as cm:
            bm.name_building_types([{'type': 'Hangar'}], {559: 'Hangar', 560: 'hangar'})
        self.assertIn('names types 559, 560: give the number', str(cm.exception))
        b = [{'type': 560}]
        bm.name_building_types(b, {559: 'Hangar', 560: 'hangar'})
        self.assertEqual(b[0]['type'], 560)

    def test_a_turret_is_not_a_building(self):
        self.fails(self.SHIP.replace('"Kurita Dropship"', '"CannonTurret"'), 'not a building type')

    def test_bad_keys_and_values(self):
        self.fails(self.SHIP + 'team = 1\n', 'unknown key team')
        self.fails(self.SHIP.replace('at = [-1024, -800]', 'at = 3'), 'at must be [x, y]')
        self.fails(self.SHIP + 'side = "allied"\n', 'side must be')
        self.fails(self.SHIP.replace('facing = 180', 'facing = "north"'), 'facing must be a number')
        self.fails(self.SHIP.replace('"Kurita Dropship"', 'true'), 'type must be')

    def test_off_the_map(self):
        self.t.catalogue['stock']['side'] = 2000.0
        self.fails(self.SHIP, 'off map stock (-1000 to 1000)')
        self.t.catalogue['stock']['side'] = 4000.0
        self.assertEqual(len(self.placed(self.SHIP)), 1)


if __name__ == '__main__':
    unittest.main()
