#!/usr/bin/env python3
"""Tests for the pure parts of scripts/build_media.py: the movie list, the
map coordinates and the briefing markers (the ffmpeg and ImageMagick parts
need the tools and the game data, and are checked by building the movies).

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_media as bmd  # noqa: E402
from test_build_mission import SPEC, Tree  # noqa: E402

MOVIES = """# movie | kind | detail | lines
th_intro  | full  | -            | intro1 intro2
th_brief1 | brief | t1.toml      | b1 b2@hangar
th01_r1   | radio | FLASH flash1 | r1
th03_r2   | radio | BLUCHER -    | r2
"""
LINES = {'intro1', 'intro2', 'b1', 'b2', 'r1', 'r2'}


class Movies(unittest.TestCase):
    def test_parse(self):
        movies = bmd.parse_movies(MOVIES, LINES)
        self.assertEqual([m['name'] for m in movies], ['th_intro', 'th_brief1', 'th01_r1', 'th03_r2'])
        self.assertEqual(movies[1]['spec'], 't1.toml')
        self.assertEqual(movies[1]['shots'], [('b1', None), ('b2', 'hangar')])
        self.assertEqual((movies[2]['card'], movies[2]['clip']), ('FLASH', 'flash1'))
        self.assertIsNone(movies[3]['clip'])

    def test_errors(self):
        for text, msg in (('m | odd | - | intro1\n', 'kind'),
                          ('m | full | - | nope\n', 'nope'),
                          ('m | radio | FLASH flash1 | r1 r2\n', 'one line'),
                          ('m | full | - | intro1\nm | full | - | intro2\n', 'twice'),
                          ('m | full | -\n', 'fields'),
                          ('m | full | - | intro1@x\n', 'brief')):
            with self.assertRaises(bmd.MediaError) as cm:
                bmd.parse_movies(text, LINES)
            self.assertIn(msg, str(cm.exception), text)


class Captions(unittest.TestCase):
    def test_label_text_is_escaped(self):
        # ImageMagick's label: expands % escapes and reads a file for a leading @
        self.assertEqual(bmd.label_text('Armour at 50%, hold'), 'Armour at 50%%, hold')
        self.assertEqual(bmd.label_text('@home'), '\\@home')
        self.assertEqual(bmd.label_text('plain'), 'plain')


class MapGeometry(unittest.TestCase):
    def test_world_to_pixel(self):
        # a 12800 m map on a 1280 px image: 10 m a pixel, y up
        self.assertEqual(bmd.to_px(-6400, 6400, 12800, 1280), (0.0, 0.0))
        self.assertEqual(bmd.to_px(0, 0, 12800, 1280), (640.0, 640.0))
        self.assertEqual(bmd.to_px(2496, -1941.3, 12800, 1280), (889.6, 834.13))

    def test_markers_from_the_mission(self):
        t = Tree(self)
        _files, model = t.build(SPEC)
        marks = bmd.markers(model)
        self.assertEqual(marks[0]['label'], 'DROP')
        by_id = {m.get('id'): m for m in marks}
        self.assertEqual(by_id['hangar']['shape'], 'square')
        self.assertEqual(by_id['hangar']['label'], '2')
        self.assertEqual((by_id['hangar']['x'], by_id['hangar']['y']), (500.5, 600.25))
        self.assertEqual(by_id['field']['shape'], 'ring')
        self.assertEqual(by_id['guards']['label'], 'S')      # a secondary
        self.assertEqual(by_id['wave']['shape'], 'dot')

    def test_the_overview_frames_the_markers(self):
        # markers in one corner of the map: the view centres on them and
        # zooms in, with a margin, never past the zoom limit
        (cx, cy), zoom = bmd.overview([(0.1, 0.6), (0.3, 0.9)])
        self.assertAlmostEqual(cx, 0.2)
        self.assertAlmostEqual(cy, 0.75)
        self.assertAlmostEqual(zoom, 1 / (0.3 * bmd.OVERVIEW_MARGIN))
        (_c, zoom) = bmd.overview([(0.1, 0.1), (0.9, 0.9)])
        self.assertEqual(zoom, 1.0)                             # never below the whole map
        (_c, zoom) = bmd.overview([(0.5, 0.5)])
        self.assertEqual(zoom, bmd.MAX_ZOOM)

    def test_a_focus_must_be_an_objective(self):
        t = Tree(self)
        _files, model = t.build(SPEC)
        with self.assertRaises(bmd.MediaError):
            bmd.focus(model, 'nowhere')
        self.assertEqual(bmd.focus(model, 'hangar'), (500.5, 600.25))


if __name__ == '__main__':
    unittest.main()
