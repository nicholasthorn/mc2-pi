#!/usr/bin/env python3
"""Tests for scripts/magic_brain_compat.py on made-up brains and archives.

The rewrite cases are the remaster's (scripts/tests/test_magic_brain.py at
c5bc87466), run against our port of its magic_brain_145.

Run: python3 -m unittest discover -s scripts/tests
"""

import contextlib
import io
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import magic_brain_compat  # noqa: E402
from magic_brain_compat import magic_brain_145  # noqa: E402


def write_fst(path, files):
    """A stored (uncompressed) fast file holding files {name: bytes}."""
    entry = struct.Struct('<IIII250s')
    head = 8 + entry.size * len(files)
    table, body = b'', b''
    for name, data in files.items():
        offset = head + len(body)
        table += entry.pack(offset, len(data), len(data), 0, name.encode('latin-1'))
        body += data
    with open(path, 'wb') as f:
        f.write(struct.pack('<II', 0xCADDECAF, len(files)) + table + body)


class RewriteTest(unittest.TestCase):
    CASES = [
        ('coreAttack(pilotEventParams[0], TACORDER_PARAM_PURSUE);', 'magicAttack(pilotEventParams[0]);'),
        ('coreAttack(0, 0);', 'magicAttack(0);'),
        ('coreAttackTactic(0, 0, TACTIC_REAR, tacticState);', 'magicAttack(0);'),
        ('coreGuard(startposition, -1, AttackStateHandle);', 'coreGuard(startposition, -1, AttackStateHandle);'),
        ('corePatrol(PatrolState, PatrolPath, AttackStateHandle);', 'corePatrol(PatrolState, PatrolPath, AttackStateHandle);'),
        ('coreEscort(moverList[0], 40.0, 135.0, -1);', 'coreEscort(moverList[0], 40.0, 135.0, -1);'),
        ('COREATTACK(getTarget(-1), 0);', 'magicAttack(getTarget(-1));'),
        ('corePatrolDelayed(s, p, getTime, attack);', 'corePatrolDelayed(s, p, getTime, attack);'),
        ('coreWait(1.0, -1, attack);', 'coreWait(1.0, -1, attack);'),
    ]

    def test_fixabl(self):
        for before, after in self.CASES:
            with self.subTest(before=before):
                result = magic_brain_145(before.encode())
                self.assertEqual(result, after.encode())
                self.assertEqual(magic_brain_145(result), result)

    def test_unrelated_bytes_and_comments_unchanged(self):
        source = b'// coreAttack(0, 0);\r\n/* coreGuard(x, -1, y); */\r\nprint("coreAttack(");\r\n'
        self.assertEqual(magic_brain_145(source), source)

    def test_unterminated_call_is_an_error(self):
        with self.assertRaises(ValueError):
            magic_brain_145(b'coreAttack(0, 0;\r\n')

    def test_strings_and_comments_inside_arguments(self):
        source = b'coreAttack(t, // fallback)\r\n 0);\r\ncoreAttack(u, "a)b,c");\r\ncoreAttack(v, /* ) */ 0);'
        self.assertEqual(magic_brain_145(source), b'magicAttack(t);\r\nmagicAttack(u);\r\nmagicAttack(v);')

    def test_nested_calls_rewrite_the_outer_call_once(self):
        self.assertEqual(magic_brain_145(b'coreAttack(coreAttack(t, 1), 0);'), b'magicAttack(magicAttack(t));')


class GenerateTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.game = os.path.join(self.tmp.name, 'game')
        self.mod = os.path.join(self.game, 'mods', 'magic-brain-1.45')
        os.makedirs(os.path.join(self.mod, 'data', 'missions'))
        with open(os.path.join(self.mod, 'mod.json'), 'w') as f:
            f.write('{"schema": "mc2-mod/1", "id": "magic-brain-1.45"}')
        with open(os.path.join(self.mod, 'data', 'missions', 'corebrain.abx'), 'wb') as f:
            f.write(b'library CoreBrain;')
        write_fst(os.path.join(self.game, 'mission.fst'), {
            'data\\missions\\warriors\\Enemy.abl': b'coreAttack(0, 0);\r\n',
            'data\\missions\\warriors\\convoy.abl': b'corePatrol(s, p, attack);',
            'data\\missions\\warriors\\enemy.abi': b'coreAttackTactic(1, 2, 3, 4);',
            'data\\missions\\mc2_01.abl': b'coreAttack(0, 0);\r\n',
            'data\\missions\\corebrain.abx': b'stock library',
        })

    def tearDown(self):
        self.tmp.cleanup()

    def run_main(self, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = magic_brain_compat.main(list(args))
        return code, out.getvalue()

    def read(self, rel):
        with open(os.path.join(self.mod, *rel.split('/')), 'rb') as f:
            return f.read()

    def test_writes_every_stock_warrior_into_the_mod(self):
        code, _ = self.run_main('--game', self.game, '--mod', self.mod)
        self.assertEqual(code, 0)
        self.assertEqual(self.read('data/missions/warriors/enemy.abl'), b'magicAttack(0);\r\n')
        self.assertEqual(self.read('data/missions/warriors/enemy.abi'), b'magicAttack(1);')
        # unchanged warriors are written too: the mod's copy, not a stale one, is what loads
        self.assertEqual(self.read('data/missions/warriors/convoy.abl'), b'corePatrol(s, p, attack);')
        # only warriors: mission scripts and the stock library are left alone
        self.assertFalse(os.path.exists(os.path.join(self.mod, 'data', 'missions', 'mc2_01.abl')))
        self.assertEqual(self.read('data/missions/corebrain.abx'), b'library CoreBrain;')

    def test_dry_run_writes_nothing(self):
        code, out = self.run_main('--game', self.game, '--mod', self.mod, '--dry-run')
        self.assertEqual(code, 0)
        self.assertIn('3 warrior', out)
        self.assertFalse(os.path.exists(os.path.join(self.mod, 'data', 'missions', 'warriors')))

    def test_a_loose_warrior_in_the_game_folder_wins_over_the_archive(self):
        loose = os.path.join(self.game, 'data', 'missions', 'warriors')
        os.makedirs(loose)
        with open(os.path.join(loose, 'convoy.abl'), 'wb') as f:
            f.write(b'coreAttack(patched, 0);')
        code, _ = self.run_main('--game', self.game, '--mod', self.mod)
        self.assertEqual(code, 0)
        self.assertEqual(self.read('data/missions/warriors/convoy.abl'), b'magicAttack(patched);')

    def test_refuses_an_archive_name_outside_the_warriors_folder(self):
        write_fst(os.path.join(self.game, 'mission.fst'), {
            'data\\missions\\warriors\\..\\..\\..\\escape.abl': b'coreAttack(0, 0);',
        })
        code, out = self.run_main('--game', self.game, '--mod', self.mod)
        self.assertEqual(code, 1)
        self.assertIn('escape.abl', out)
        self.assertFalse(os.path.exists(os.path.join(self.game, 'escape.abl')))
        self.assertFalse(os.path.exists(os.path.join(self.mod, 'escape.abl')))

    def test_refuses_a_folder_that_is_not_the_magic_profile(self):
        os.remove(os.path.join(self.mod, 'data', 'missions', 'corebrain.abx'))
        code, out = self.run_main('--game', self.game, '--mod', self.mod)
        self.assertEqual(code, 1)
        self.assertIn('corebrain.abx', out)

    def test_refuses_a_game_folder_without_mission_fst(self):
        os.remove(os.path.join(self.game, 'mission.fst'))
        code, out = self.run_main('--game', self.game, '--mod', self.mod)
        self.assertEqual(code, 1)
        self.assertIn('mission.fst', out)


if __name__ == '__main__':
    unittest.main()
