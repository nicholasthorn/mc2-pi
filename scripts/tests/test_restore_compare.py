import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import restore_compare as rc  # noqa: E402


def logs(text):
    with tempfile.NamedTemporaryFile('w', suffix='.log', delete=False) as f:
        f.write(text)
    try:
        return rc.read_log(f.name)
    finally:
        os.unlink(f.name)


def straight(text):
    return logs(text)[0]


def restored(text):
    return logs(text)[1]


STRAIGHT = ("tick 100 mover.0 pos.x=1 hp=5,6\n"
            "tick 101 mover.0 pos.x=2 hp=5,6\n"
            "tick 102 mover.0 pos.x=3 hp=5,6\n")


class Compare(unittest.TestCase):
    def test_the_same_states_have_no_difference(self):
        after = restored("loaded 100 mover.0 pos.x=1 hp=5,6\n" + STRAIGHT)
        self.assertEqual(rc.first_differences(straight(STRAIGHT), after, 2), {})

    def test_the_first_tick_a_field_differs_is_named(self):
        after = restored("loaded 100 mover.0 pos.x=1 hp=5,6\n"
                         "tick 100 mover.0 pos.x=1 hp=5,6\n"
                         "tick 101 mover.0 pos.x=9 hp=5,6\n"
                         "tick 102 mover.0 pos.x=8 hp=5,7\n")
        self.assertEqual(rc.first_differences(straight(STRAIGHT), after, 2),
                         {"mover.0:pos.x": [101, 102, "2", "9", 2], "mover.0:hp": [102, 102, "5,6", "5,7", 1]})

    def test_a_field_the_load_lost_differs_at_the_load(self):
        after = restored("loaded 100 mover.0 pos.x=1\n" + STRAIGHT)
        self.assertEqual(rc.first_differences(straight(STRAIGHT), after, 2),
                         {"mover.0:hp": [rc.LOAD, rc.LOAD, "5,6", "(none)", 1]})

    def test_a_unit_the_load_lost_differs(self):
        before = straight("tick 100 mover.0\ntick 101 mover.0\n")
        after = restored("loaded 100 mover.1\ntick 100 mover.0\ntick 101 mover.0\n")
        self.assertEqual(set(rc.first_differences(before, after, 1)), {"mover.0:", "mover.1:"})

    def test_a_run_that_did_not_get_there_is_an_error(self):
        after = restored("loaded 100 mover.0 pos.x=1 hp=5,6\ntick 100 mover.0 pos.x=1 hp=5,6\n")
        with self.assertRaises(SystemExit):
            rc.first_differences(straight(STRAIGHT), after, 2)
        with self.assertRaises(SystemExit):
            rc.first_differences(straight(STRAIGHT), restored(STRAIGHT), 2)     # nothing was loaded

    def test_a_tick_missing_in_the_middle_is_an_error(self):
        whole = STRAIGHT + "loaded 100 mover.0 pos.x=1 hp=5,6\n" + STRAIGHT
        gap = "tick 101 mover.0 pos.x=2 hp=5,6\n"
        for log in (whole.replace(gap, "", 1), gap.join(whole.split(gap)[:2]) + whole.split(gap)[2]):
            with self.assertRaisesRegex(SystemExit, "the first is 101"):
                rc.first_differences(*logs(log), 2)

    def test_one_log_holds_the_run_before_and_after_the_load(self):
        before, after = logs(STRAIGHT + "loaded 100 mover.0 pos.x=1 hp=5,6\n" + STRAIGHT.replace("pos.x=3", "pos.x=4"))
        self.assertEqual(rc.first_differences(before, after, 2), {"mover.0:pos.x": [102, 102, "3", "4", 1]})

    def test_rounding_is_no_difference(self):
        self.assertTrue(rc.alike("mission:scenarioTime", "3.2999973297119141", "3.299997091293335"))
        self.assertTrue(rc.alike("eternals:e13", "1079334218", "1079334217"))
        self.assertTrue(rc.alike("script.0:s3", "4,1079334218", "4,1079334217"))
        self.assertFalse(rc.alike("mover.0:pos.x", "3.29", "3.30"))
        self.assertFalse(rc.alike("eternals:e13", "12", "13"))             # a counter
        self.assertFalse(rc.alike("mover.0:flags", "436207639", "436207638"))
        self.assertFalse(rc.alike("mover.0:hp", "5,6", "5"))
        self.assertFalse(rc.alike("script.0:state", "attack", "guard"))
        self.assertFalse(rc.alike("mover.0:hp", None, "5"))

    def test_a_known_difference_can_have_a_limit(self):
        known = [("mover.*:rot", None), ("mover.*:conStat", 3)]
        self.assertTrue(rc.is_known("mover.7:rot", rc.LOAD, 90, known))
        self.assertTrue(rc.is_known("mover.7:conStat", 150, 3, known))
        self.assertFalse(rc.is_known("mover.7:conStat", 150, 4, known))
        self.assertFalse(rc.is_known("mover.7:conStat", rc.LOAD, 1, known))
        self.assertFalse(rc.is_known("mover.7:pos.x", 150, 1, known))

    def run_on(self, after, expect):
        """The exit status and what is printed for STRAIGHT and then `after`."""
        with tempfile.TemporaryDirectory() as folder:
            log, known = os.path.join(folder, "log"), os.path.join(folder, "known")
            with open(log, "w") as f:
                f.write(STRAIGHT + "loaded 100 mover.0 pos.x=1 hp=5,6\n" + after)
            with open(known, "w") as f:
                f.write(expect)
            out, argv = io.StringIO(), sys.argv
            sys.argv = ["restore_compare.py", log, "--ticks", "2", "--expect", known]
            try:
                with contextlib.redirect_stdout(out):
                    return rc.main(), out.getvalue()
            finally:
                sys.argv = argv

    def test_the_first_difference_is_named_and_fails(self):
        status, out = self.run_on(STRAIGHT.replace("pos.x=2", "pos.x=9"), "mover.*:hp  # known\n")
        self.assertEqual(status, 1)
        self.assertIn("first difference: tick 101, mover.0:pos.x\n", out)
        self.assertEqual(self.run_on(STRAIGHT, "")[0], 0)

    def test_an_exceeded_allowance_fails_and_says_so(self):
        after = STRAIGHT.replace("pos.x=2", "pos.x=9").replace("pos.x=3", "pos.x=9")
        self.assertEqual(self.run_on(after, "mover.*:pos.x 2\n")[0], 0)
        status, out = self.run_on(after, "mover.*:pos.x 1\n")
        self.assertEqual(status, 1)
        self.assertIn("may differ 1 ticks and not at the load, did 2", out)

    def test_the_self_check_passes_only_when_a_spoiled_state_is_found(self):
        before, after = logs(STRAIGHT + "loaded 100 mover.0 pos.x=1 hp=5,6\n" + STRAIGHT)
        rc.self_check(before, after, 2, [])
        with self.assertRaisesRegex(SystemExit, "did not find mover.0 moved at tick 102"):
            rc.self_check(before, after, 2, [("mover.*:pos.x", None)])

    def test_units_are_dropped_from_the_kind(self):
        self.assertEqual(rc.kind("mover.12.pilot:move.path0"), "mover.*.pilot:move.path0")
        self.assertEqual(rc.kind("mission:active"), "mission:active")


if __name__ == '__main__':
    unittest.main()
