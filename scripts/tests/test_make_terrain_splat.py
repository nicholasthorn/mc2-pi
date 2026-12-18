"""make_terrain_splat: weights from colours, tiling layers around middle grey."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

try:
    import numpy as np
    from PIL import Image
except ImportError:  # the script needs them; CI's runner may not have them
    np = None

import make_terrain_splat as mts  # noqa: E402


@unittest.skipUnless(np is not None, 'needs numpy and Pillow')
class Weights(unittest.TestCase):
    def material(self, rgb):
        w = mts.weights_from_colour_map(np, np.array([[rgb]], np.float64) / 255.0)
        self.assertAlmostEqual(float(w.sum()), 1.0, places=6)
        return int(w[0, 0].argmax())

    def test_colours_pick_their_material(self):
        self.assertEqual(self.material((61, 77, 43)), 0)     # grass
        self.assertEqual(self.material((102, 97, 69)), 1)    # dirt
        self.assertEqual(self.material((48, 56, 48)), 2)     # dark grey: rock
        self.assertEqual(self.material((143, 145, 122)), 3)  # light grey: gravel


@unittest.skipUnless(np is not None, 'needs numpy and Pillow')
class Layers(unittest.TestCase):
    N = 64

    def test_each_tiles_around_middle_grey(self):
        for make in mts.MATERIALS:
            with self.subTest(make.__name__):
                img = make(np, self.N)
                self.assertEqual(img.shape, (self.N, self.N, 3))
                self.assertTrue(110 < img.mean() < 146, img.mean())
                # across the wrap, neighbours differ no more than inside
                lum = img.mean(-1)
                inside = np.abs(np.diff(lum, axis=1)).mean()
                wrap = np.abs(lum[:, 0] - lum[:, -1]).mean()
                self.assertLess(wrap, inside * 2.0 + 2.0)

    def test_voronoi_wraps(self):
        d1, _, _ = mts.voronoi(np, 32, 4, 1)
        self.assertLess(np.abs(d1[:, 0] - d1[:, -1]).max(), 2.0)


@unittest.skipUnless(np is not None, 'needs numpy and Pillow')
class Cli(unittest.TestCase):
    def test_writes_both_files(self):
        with tempfile.TemporaryDirectory() as d:
            cm = os.path.join(d, 'cm.png')
            img = np.zeros((64, 64, 3), np.uint8)
            img[:, :32] = (61, 77, 43)
            img[:, 32:] = (48, 56, 48)
            Image.fromarray(img).save(cm)
            mts.main(['--colour-map', cm, '--name', 'm', '--out', d,
                      '--weights-size', '32', '--layer-size', '32'])
            w = np.asarray(Image.open(os.path.join(d, 'm.splat.tga')))
            self.assertEqual(w.shape, (32, 32, 4))
            self.assertGreater(w[16, 4, 0], 200)    # grass on the left
            self.assertGreater(w[16, 28, 2], 200)   # rock on the right
            self.assertEqual(Image.open(os.path.join(d, 'm.layers.png')).size, (64, 64))


if __name__ == '__main__':
    unittest.main()
