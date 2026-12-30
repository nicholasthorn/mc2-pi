import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bench_sweep as sweep


class SweepTests(unittest.TestCase):
    def test_patch_only_game_block(self):
        raw = b"FITini\r\n[MechCommander2]\r\nl groundcover = 2\r\n[Other]\r\nl GroundCover = 1\r\nFITend\r\n"
        new = sweep.configure(raw, {"GroundCover": 0, "SkyDome": True})
        self.assertIn(b"l GroundCover = 0\r\n", new)
        self.assertIn(b"b SkyDome = TRUE\r\n", new)
        self.assertNotIn(b"groundcover = 2", new)
        self.assertTrue(new.endswith(b"[Other]\r\nl GroundCover = 1\r\nFITend\r\n"))
        self.assertEqual(sweep.configure(new, {"GroundCover": 0, "SkyDome": True}), new)
        with self.assertRaises(ValueError):
            sweep.configure(b"FITini\nFITend", {})

    def test_dependencies_and_controls(self):
        profiles = sweep.profiles("gl")
        self.assertTrue(profiles["shore-2"][1]["GroundAo"])
        self.assertEqual(profiles["shore-2"][0], "ao")
        self.assertEqual(profiles["reach-2"][0], "detail-2")
        self.assertEqual(profiles["reach-2"][1]["GroundDetail"], 2)
        self.assertEqual(sweep.profiles("gles")["default"][1]["GroundCover"], 1)
        self.assertEqual(profiles["default"][1]["GroundCover"], 2)
        self.assertFalse(profiles["stock"][1]["GroundAo"])
        self.assertEqual(sweep.select(profiles, ["reach-2"]), ["stock", "detail-2", "reach-2"])

    def test_order(self):
        self.assertEqual(list(sweep.schedule(["a", "b"], 2)),
                         [(1, "a"), (1, "b"), (2, "b"), (2, "a")])

    def test_validate_effective_options(self):
        fields = sweep.audit_fields("[AUDIT] GroundCover=1 gpu=unsupported", {"GroundCover": 1})
        self.assertEqual(fields["gpu"], "unsupported")
        with self.assertRaisesRegex(ValueError, "GroundCover"):
            sweep.audit_fields("[AUDIT] GroundCover=0", {"GroundCover": 1})
        with self.assertRaises(ValueError):
            sweep.audit_fields("", {})

    def test_detail_pass_active_even_with_minprefs(self):
        raw = b"FITini\n[MechCommander2]\nb DetailTexture = FALSE\nFITend\n"
        for settings in ({}, {"GroundDetail": 0}, {"GroundDetail": 2}):
            cfg = sweep.trial_config(raw, settings)
            self.assertIn(b"b DetailTexture = TRUE", cfg)
            self.assertNotIn(b"FALSE", cfg)
