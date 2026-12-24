#!/usr/bin/env python3
"""Tests for scripts/build_campaign.py, on the made-up data tree and
catalogue of test_build_mission.py.

Run: python3 -m unittest discover -s scripts/tests
"""

import contextlib
import io
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_campaign as bc  # noqa: E402
import build_mission as bm  # noqa: E402
import validate_campaign as vc  # noqa: E402
from test_build_mission import CATALOGUE, SPEC, Tree, write_mod  # noqa: E402

CAMPAIGN = """
[campaign]
id = "thor"
name = "Thorin"
cbills = 160000

[[group]]
missions = ["t1.toml"]
pre_video = "th_intro"

[[group]]
missions = ["t2.toml"]
video = "th_brief2"
"""


class Campaign(unittest.TestCase):
    def setUp(self):
        self.t = Tree(self)
        self.dir = os.path.join(self.t.dir.name, 'campaign')
        os.makedirs(self.dir)
        self.spec('t1.toml', SPEC)
        self.spec('t2.toml', SPEC.replace('id = "t1"', 'id = "t2"'))
        self.t.put('art/mcl_cm_op1_1.fit', 'FITini\nFITend\n')
        self.t.data = vc.DataTree([self.t.root])

    def spec(self, name, text):
        with open(os.path.join(self.dir, name), 'w') as f:
            f.write(text)

    def build(self, text=CAMPAIGN):
        return bc.build(text, self.dir, self.t.data, CATALOGUE, bm.unit_table(self.t.data))

    def test_campaign_file_lists_the_groups_in_order(self):
        files, _ = self.build()
        fit = vc.parse_fit(files['data/campaign/thor.fit'], 'thor')
        self.assertEqual(fit.get('Campaign', 'GroupCount'), '2')
        self.assertEqual(fit.get('Campaign', 'CBills'), '160000')
        self.assertEqual(fit.get('Campaign', 'CampaignName'), 'Thorin')
        self.assertEqual(fit.get('Group0Mission0', 'FileName'), 't1')
        self.assertEqual(fit.get('Group0Mission0', 'PurchaseFile'), 'purchase_t1')
        self.assertEqual(fit.get('Group1Mission0', 'FileName'), 't2')
        self.assertEqual(fit.get('Group0', 'PreVideo'), 'th_intro')
        self.assertEqual(fit.get('Group1', 'Video'), 'th_brief2')
        self.assertEqual(fit.get('Group0', 'NumberToComplete'), '1')

    def test_every_mission_is_built(self):
        files, missions = self.build()
        self.assertEqual(missions, [('t1', 'stock'), ('t2', 'stock')])
        self.assertIn('data/missions/t1.fit', files)
        self.assertIn('data/missions/t2.fit', files)

    def test_the_built_campaign_validates(self):
        files, missions = self.build()
        out = self.t.write(files)
        for m, _map in missions:
            with open(os.path.join(out, 'data', 'missions', '%s.pak' % m), 'w') as f:
                f.write('pak')
        data = vc.DataTree([out, self.t.root])
        issues = vc.check_campaign(data, os.path.join(out, 'data', 'campaign', 'thor.fit'))
        self.assertEqual([str(i) for i in issues if i.level == 'error'], [])

    def test_a_mission_in_two_groups_is_an_error(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.build(CAMPAIGN.replace('missions = ["t2.toml"]', 'missions = ["t1.toml"]'))
        self.assertIn('twice', str(cm.exception))

    def test_a_missing_spec_is_an_error(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.build(CAMPAIGN.replace('t2.toml', 'nope.toml'))
        self.assertIn('nope.toml', str(cm.exception))

    def test_a_missing_map_pak_writes_nothing(self):
        # checked before any file is written, so no half-installed campaign
        os.remove(os.path.join(self.t.root, 'missions', 'stock.pak'))
        cat = os.path.join(self.t.dir.name, 'maps.json')
        with open(cat, 'w') as f:
            json.dump(list(CATALOGUE.values()), f)
        self.spec('campaign.toml', CAMPAIGN)
        out = os.path.join(self.t.dir.name, 'game')
        status = bc.main(['--campaign', os.path.join(self.dir, 'campaign.toml'), '--src-data', self.t.root,
                          '--catalogue', cat, '--out', out])
        self.assertEqual(status, 2)
        self.assertFalse(os.path.exists(out))

    def run_main(self, text, *extra):
        cat = os.path.join(self.t.dir.name, 'maps.json')
        with open(cat, 'w') as f:
            json.dump(list(CATALOGUE.values()), f)
        self.spec('campaign.toml', text)
        out = os.path.join(self.t.dir.name, 'game')
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            status = bc.main(['--campaign', os.path.join(self.dir, 'campaign.toml'), '--src-data', self.t.root,
                              '--catalogue', cat, '--out', out] + list(extra))
        return status, out

    def cars(self):
        """t1 names an add-on vehicle; the mod folder that has it."""
        self.spec('t1.toml', SPEC.replace('unit = "Harasser"', 'unit = "trainengine"', 1))
        return write_mod(self, self.t.dir.name)

    def test_a_mission_names_a_mods_vehicle_with_mod(self):
        mod = self.cars()
        status, out = self.run_main(CAMPAIGN)
        self.assertEqual(status, 2)
        self.assertFalse(os.path.exists(out))
        status, out = self.run_main(CAMPAIGN, '--mod', mod)
        self.assertEqual(status, 0)
        with open(os.path.join(out, 'data', 'missions', 't1.fit')) as f:
            self.assertIn('ul ObjectNumber = 3900', f.read())

    def test_as_a_mod_it_must_depend_on_the_mods_it_takes_units_from(self):
        mod = self.cars()
        status, out = self.run_main(CAMPAIGN, '--as-mod', '--mod', mod)
        self.assertEqual(status, 2)
        self.assertFalse(os.path.exists(out))
        # the dependency is looked for in <out>/mods, as the game will
        out = os.path.join(self.t.dir.name, 'game')
        os.makedirs(os.path.join(out, 'mods', 'trains'))
        status, out = self.run_main(CAMPAIGN.replace('cbills = 160000', 'cbills = 160000\ndependencies = ["trains"]'),
                                    '--as-mod', '--mod', mod)
        self.assertEqual(status, 0)
        self.assertTrue(os.path.isfile(os.path.join(out, 'mods', 'thor', 'data', 'missions', 't1.fit')))

    def test_as_a_mod_the_campaign_goes_in_its_own_mod_folder(self):
        status, out = self.run_main(CAMPAIGN.replace('cbills = 160000', 'cbills = 160000\nversion = "2.1"'),
                                    '--as-mod')
        self.assertEqual(status, 0)
        mod = os.path.join(out, 'mods', 'thor')
        self.assertTrue(os.path.isfile(os.path.join(mod, 'data', 'campaign', 'thor.fit')))
        self.assertTrue(os.path.isfile(os.path.join(mod, 'data', 'missions', 't1.fit')))
        self.assertTrue(os.path.isfile(os.path.join(mod, 'data', 'missions', 't1.pak')))
        self.assertFalse(os.path.exists(os.path.join(out, 'data')))
        with open(os.path.join(mod, 'mod.json')) as f:
            m = json.load(f)
        self.assertEqual(m, {'schema': 'mc2-mod/1', 'id': 'thor', 'name': 'Thorin', 'version': '2.1',
                             'type': 'campaign', 'dependencies': [], 'description': ''})

    def test_a_mod_whose_dependency_is_not_installed_writes_nothing(self):
        status, out = self.run_main(CAMPAIGN.replace('cbills = 160000', 'cbills = 160000\ndependencies = ["omnitech"]'),
                                    '--as-mod')
        self.assertEqual(status, 2)
        self.assertFalse(os.path.exists(os.path.join(out, 'mods', 'thor')))

    def test_without_as_mod_the_files_go_in_the_game_folder(self):
        status, out = self.run_main(CAMPAIGN)
        self.assertEqual(status, 0)
        self.assertTrue(os.path.isfile(os.path.join(out, 'data', 'campaign', 'thor.fit')))
        self.assertFalse(os.path.exists(os.path.join(out, 'mods')))

    def test_a_mod_manifest_names_its_dependencies(self):
        m = bc.mod_manifest({'id': 'desertfox', 'name': 'Desert Fox', 'dependencies': ['omnitech', 'omnitech']})
        self.assertEqual(m['dependencies'], ['omnitech'])
        self.assertEqual(m['version'], '1.0.0')
        for bad in ({'id': 'Thor', 'name': 'x'}, {'id': 'thor', 'name': 'x', 'dependencies': 'omnitech'},
                    {'id': 'thor', 'name': 'x', 'dependencies': ['../x']},
                    {'id': 'thor', 'name': 'x', 'dependencies': ['thor']}):
            with self.assertRaises(bm.SpecError):
                bc.mod_manifest(bad)

    def test_a_full_group_is_mandatory(self):
        files, _ = self.build()
        fit = vc.parse_fit(files['data/campaign/thor.fit'], 'thor')
        self.assertEqual(fit.get('Group0Mission0', 'Mandatory'), 'TRUE')

    def branch(self, extra=''):
        # group 1 a branch: play one of t2 and t3
        self.spec('t3.toml', SPEC.replace('id = "t1"', 'id = "t3"'))
        text = CAMPAIGN.replace('missions = ["t2.toml"]', 'missions = ["t2.toml", "t3.toml"]\nneed = 1' + extra)
        files, _ = self.build(text)
        return vc.parse_fit(files['data/campaign/thor.fit'], 'thor')

    def test_a_branch_makes_its_missions_optional(self):
        # the engine needs every Mandatory mission of a group done as well
        # as NumberToComplete (LogisticsMissionInfo), as the stock campaign's
        # choice groups mark theirs FALSE
        fit = self.branch()
        self.assertEqual(fit.get('Group1', 'NumberToComplete'), '1')
        self.assertEqual(fit.get('Group1Mission0', 'Mandatory'), 'FALSE')
        self.assertEqual(fit.get('Group1Mission1', 'Mandatory'), 'FALSE')

    def test_a_branch_can_name_its_mandatory_missions(self):
        fit = self.branch('\nmandatory = ["t3.toml"]')
        self.assertEqual(fit.get('Group1Mission0', 'Mandatory'), 'FALSE')
        self.assertEqual(fit.get('Group1Mission1', 'Mandatory'), 'TRUE')

    def test_more_mandatory_missions_than_needed_is_an_error(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.branch('\nmandatory = ["t2.toml", "t3.toml"]')
        self.assertIn('mandatory', str(cm.exception))

    def test_a_mandatory_mission_must_be_in_the_group(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.branch('\nmandatory = ["t1.toml"]')
        self.assertIn('t1.toml', str(cm.exception))

    def test_mandatory_must_be_a_list_and_counts_a_mission_once(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.branch('\nmandatory = "t3.toml"')
        self.assertIn('mandatory = [', str(cm.exception))
        fit = self.branch('\nmandatory = ["t3.toml", "t3.toml"]')     # once, so within need = 1
        self.assertEqual(fit.get('Group1Mission1', 'Mandatory'), 'TRUE')

    def test_a_misspelled_mandatory_is_an_error_in_any_group(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.build(CAMPAIGN.replace('missions = ["t2.toml"]', 'missions = ["t2.toml"]\nmandatory = ["t9.toml"]'))
        self.assertIn('t9.toml', str(cm.exception))

    def test_a_group_needs_missions(self):
        with self.assertRaises(bm.SpecError) as cm:
            self.build(CAMPAIGN.replace('missions = ["t2.toml"]', 'missions = []'))
        self.assertIn('no missions', str(cm.exception))


if __name__ == '__main__':
    unittest.main()
