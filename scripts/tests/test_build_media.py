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
import build_mission as bm  # noqa: E402
from test_build_mission import SPEC, Tree, write_mod  # noqa: E402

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

    def test_staged_cut(self):
        movies = bmd.parse_movies('m | full | staged/intro | intro1 intro2\nn | full | - | intro1\n', LINES)
        self.assertEqual(movies[0]['staged'], 'staged/intro')
        self.assertNotIn('staged', movies[1])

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


class StagedMoves(unittest.TestCase):
    SHOT = {'num': 1, 'secs': 3.0, 'layered': True, 'zoom': 1.08, 'centre': [0.5, 0.5],
            'pan': [0.04, -0.02], 'push': 0.10, 'line': 'intro1'}

    def test_a_line_shared_between_its_shots(self):
        parts = bmd.share(6.0, [3.2, 2.6, 3.0])
        self.assertAlmostEqual(sum(parts), 6.0)
        self.assertAlmostEqual(parts[0] / parts[1], 3.2 / 2.6)

    def test_the_mechs_take_the_whole_move_the_ground_less(self):
        z0, z1, c0, c1 = bmd.layer_move(self.SHOT, 1.0)
        self.assertEqual((z0, c0), (1.08, (0.5, 0.5)))
        self.assertAlmostEqual(z1, 1.18)
        self.assertAlmostEqual(c1[0], 0.54)
        self.assertAlmostEqual(c1[1], 0.48)
        _, gz1, _, gc1 = bmd.layer_move(self.SHOT, bmd.NEAR_BG)
        self.assertLess(gz1, z1)
        self.assertLess(gc1[0] - 0.5, c1[0] - 0.5)

    # an arc as direct.py cuts it: the mechs hold, the ground slides the
    # other way, zoomed in enough (room_zoom) for the slide to fit
    ARC = dict(SHOT, zoom=1.183, pan=[0.015, 0.0], push=0.02, bg_push=0.0, bg_pan=[-0.07, 0.0])

    def test_the_ground_takes_its_own_move_when_the_shot_gives_one(self):
        z0, z1, c0, c1 = bmd.ground_move(self.ARC)
        self.assertEqual((z0, z1, c0), (1.183, 1.183, (0.5, 0.5)))
        self.assertAlmostEqual(c1[0], 0.43)
        # without one, the NEAR_BG share of the mechs' move
        self.assertEqual(bmd.ground_move(self.SHOT), bmd.layer_move(self.SHOT, bmd.NEAR_BG))

    def test_a_ground_move_with_one_part_missing_takes_it_as_none(self):
        pan_only = dict(self.SHOT, bg_pan=[-0.07, 0.0])
        self.assertEqual(bmd.ground_move(pan_only), (1.08, 1.08, (0.5, 0.5), (0.43, 0.5)))
        push_only = dict(self.SHOT, bg_push=0.2)
        z0, z1, c0, c1 = bmd.ground_move(push_only)
        self.assertAlmostEqual(z1, 1.28)
        self.assertEqual((z0, c0, c1), (1.08, (0.5, 0.5), (0.5, 0.5)))

    def test_a_ground_move_that_fits_the_still_passes(self):
        bmd.check_room((1280, 720), (1280, 720), bmd.ground_move(self.ARC), 'arc')

    def test_a_ground_move_that_would_stop_part_way_is_refused(self):
        # at zoom 1.08 a 16:9 still over a 16:9 frame leaves the centre
        # 0.5 - 0.5 / 1.08 = 0.037 of travel: a 0.07 slide would stall
        tight = dict(self.ARC, zoom=1.08)
        with self.assertRaises(bmd.MediaError):
            bmd.check_room((1280, 720), (1280, 720), bmd.ground_move(tight), 'arc')

    def test_a_ground_pulled_back_past_the_still_is_refused(self):
        pull = dict(self.SHOT, bg_push=-0.2, bg_pan=[0.0, 0.0])
        with self.assertRaises(bmd.MediaError):
            bmd.check_room((1280, 720), (1280, 720), bmd.ground_move(pull), 'pull')

    def test_a_filmed_shot_holds_its_last_frame_when_its_line_runs_longer(self):
        self.assertEqual(list(bmd.held(iter([1, 2, 3]), 5, 'p1.mp4')), [1, 2, 3, 3, 3])
        self.assertEqual(list(bmd.held(iter([1, 2, 3]), 2, 'p1.mp4')), [1, 2])

    def test_a_filmed_shot_without_frames_is_refused(self):
        with self.assertRaises(bmd.MediaError):
            list(bmd.held(iter([]), 3, 'p1.mp4'))

    @staticmethod
    def seen(view, x, y):
        """The image pixel a frame pixel shows, under Pillow AFFINE data."""
        a, b, c, d, e, f = view
        return (a * x + b * y + c, d * x + e * y + f)

    def test_the_frame_centre_shows_the_view_centre(self):
        # a 1920x1920 still in a 960x540 frame: covered at 0.5, zoomed 1.2
        v = bmd.move_view(0.0, (1920, 1920), (960, 540), 1.2, 1.2, (0.55, 0.6), (0.55, 0.6))
        x, y = self.seen(v, 480, 270)
        self.assertAlmostEqual(x, 0.55 * 1920)
        self.assertAlmostEqual(y, 0.6 * 1920)
        self.assertAlmostEqual(v[0], 1 / (0.5 * 1.2))

    def test_a_slow_pan_moves_by_fractions_of_a_pixel(self):
        # zoompan rounded each frame to whole pixels: the jitter
        size, src = (512, 512), (2048, 2048)
        xs = [self.seen(bmd.move_view(i / 100.0, src, size, 2.0, 2.0, (0.5, 0.5), (0.501, 0.5)), 256, 256)[0]
              for i in range(3)]
        step = xs[1] - xs[0]
        self.assertAlmostEqual(step, 2048 * 0.001 / 100)
        self.assertAlmostEqual(xs[2] - xs[1], step)

    def test_the_view_stays_inside_the_image(self):
        # centre asked at the corner: held where the frame's edge meets the image's
        v = bmd.move_view(1.0, (1000, 1000), (500, 500), 2.0, 2.0, (0.5, 0.5), (0.0, 1.0))
        self.assertAlmostEqual(self.seen(v, 0, 0)[0], 0.0)
        self.assertAlmostEqual(self.seen(v, 500, 500)[1], 1000.0)


class InOrder(unittest.TestCase):
    """Movies built side by side come back in the list's order, and the
    first error stops the build."""
    def test_results_in_order(self):
        for jobs in (1, 3):
            self.assertEqual(list(bmd.in_order(abs, [-3, 1, -2, 5], jobs)), [3, 1, 2, 5])

    def test_an_error_is_raised(self):
        for jobs in (1, 2):
            with self.assertRaises(ValueError):
                list(bmd.in_order(int, ['1', 'x', '2'], jobs))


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

    def test_a_briefs_mission_may_name_a_mods_vehicle(self):
        t = Tree(self)
        campaign = os.path.join(t.dir.name, 'campaign')
        os.makedirs(campaign)
        with open(os.path.join(campaign, 't1.toml'), 'w') as f:
            f.write(SPEC.replace('unit = "Harasser"', 'unit = "trainengine"', 1))
        movies = bmd.parse_movies(MOVIES, LINES)
        with self.assertRaises(bm.SpecError):
            bmd.check_focus(movies, campaign, t.catalogue, t.root)
        bmd.check_focus(movies, campaign, t.catalogue, t.root, [write_mod(self, t.dir.name)])


if __name__ == '__main__':
    unittest.main()
