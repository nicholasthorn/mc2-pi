#!/usr/bin/env python3
"""Tests for scripts/make_mod.py on small made-up folders.

Run: python3 -m unittest discover -s scripts/tests
"""

import contextlib
import io
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import make_mod  # noqa: E402


def write(root, rel, data):
    path = os.path.join(root, *rel.split('/'))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


class MakeModTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = os.path.join(self.tmp.name, 'base')
        self.inst = os.path.join(self.tmp.name, 'inst')
        self.out = os.path.join(self.tmp.name, 'mods', 'omnitech')
        for root in (self.base, self.inst):
            write(root, 'misc.fst', b'stock misc')
            write(root, 'data/missions/m1.fit', b'stock m1')
            write(root, 'options.cfg', b'player ' + root.encode())
            write(root, 'mc2', b'engine ' + root.encode())
        write(self.base, 'tgl.fst', b'stock tgl')
        write(self.inst, 'tgl.fst', b'mod tgl')
        write(self.inst, 'prefs.cfg', b'mod prefs')
        write(self.inst, 'data/missions/m1.fit', b'mod m1')
        write(self.inst, 'data/objects/new.csv', b'mod csv')
        write(self.inst, 'data/savegame/s.fit', b'a save')
        write(self.inst, 'shaders/x.frag', b'engine shader')
        write(self.inst, 'mc2.log', b'log')

    def tearDown(self):
        self.tmp.cleanup()

    def run_main(self, *extra):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return make_mod.main(['--base', self.base, '--installed', self.inst, '--out', self.out,
                                  '--id', 'omnitech', '--name', 'Omnitech', '--version', '6.28'] + list(extra))

    def test_only_differing_mod_files_are_taken(self):
        self.assertEqual(make_mod.differing_files(self.base, self.inst),
                         ['data/missions/m1.fit', 'data/objects/new.csv', 'prefs.cfg', 'tgl.fst'])

    def test_the_installs_windows_programs_and_shortcuts_are_not_taken(self):
        # wolfman-MC2X's install: its launcher, wipe script and web shortcut
        write(self.inst, 'mc2xgame.exe', b'launcher')
        write(self.inst, 'mc2xwipe.bat', b'wipe')
        write(self.inst, 'operation delta.url', b'link')
        write(self.inst, 'mc2xres.dll', b'string table')
        files = make_mod.differing_files(self.base, self.inst)
        self.assertIn('mc2xres.dll', files)
        for name in ('mc2xgame.exe', 'mc2xwipe.bat', 'operation delta.url'):
            self.assertNotIn(name, files)

    def test_writes_the_files_and_a_manifest(self):
        self.assertEqual(self.run_main(), 0)
        with open(os.path.join(self.out, 'tgl.fst'), 'rb') as f:
            self.assertEqual(f.read(), b'mod tgl')
        self.assertTrue(os.path.isfile(os.path.join(self.out, 'data', 'objects', 'new.csv')))
        self.assertFalse(os.path.exists(os.path.join(self.out, 'data', 'savegame')))
        self.assertFalse(os.path.exists(os.path.join(self.out, 'options.cfg')))
        with open(os.path.join(self.out, 'mod.json')) as f:
            m = json.load(f)
        self.assertEqual(m['schema'], 'mc2-mod/1')
        self.assertEqual(m['id'], 'omnitech')
        self.assertEqual(m['version'], '6.28')
        self.assertEqual(m['type'], 'campaign')
        self.assertEqual(m['dependencies'], [])

    def test_an_existing_folder_needs_force(self):
        os.makedirs(self.out)
        self.assertEqual(self.run_main(), 1)
        self.assertEqual(self.run_main('--force'), 0)

    def test_dry_run_writes_nothing(self):
        self.assertEqual(self.run_main('--dry-run'), 0)
        self.assertFalse(os.path.exists(self.out))

    def test_bad_ids_are_refused(self):
        with self.assertRaises(SystemExit):
            with contextlib.redirect_stderr(io.StringIO()):
                make_mod.main(['--base', self.base, '--installed', self.inst, '--out', self.out, '--id', 'Omni'])


if __name__ == '__main__':
    unittest.main()
