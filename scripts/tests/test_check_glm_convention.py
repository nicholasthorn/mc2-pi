"""check_glm_convention.py: the column-convention glm helpers are reported (negative control) and the tree is clean.

From the Vulkan remaster's scripts/tests/test_check_glm_convention.py (a87ced4ac), as unittest.
"""
import importlib.util
import os
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(os.path.dirname(HERE), "check_glm_convention.py")
spec = importlib.util.spec_from_file_location("check_glm_convention", SCRIPT)
gc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gc)


class GlmConventionTest(unittest.TestCase):
    def test_selftest_probes_fire(self):
        self.assertEqual(gc.selftest(), 0)

    def test_each_forbidden_shape_is_reported(self):
        for probe in gc.PROBES_BAD:
            self.assertTrue(gc.scan_text(probe), probe)

    def test_comments_and_adapters_pass(self):
        self.assertFalse(gc.scan_text("/* glm::translate(m, p) */ auto q = mc2::math::quatXYZW(0, 0, 0, 1);"))

    def test_tree_is_clean(self):
        self.assertEqual(gc.scan_tree(), [])


if __name__ == "__main__":
    unittest.main()
