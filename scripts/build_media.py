#!/usr/bin/env python3
"""Build a campaign's movies from its voice lines, art and mission specs.

A campaign's media directory (campaigns/<campaign>/media) holds:

  cast.txt, lines.txt   who says what (voice.py speaks them into voice/)
  movies.txt            movie | kind | detail | lines: which lines make
                        which movie (its header explains the kinds)
  shots.txt, looks.txt  image prompts for art/<line>.png (optional)

and this script makes, in a game directory:

  data/movies/<movie>.mpg   MPEG-1 + MP2, as scripts/build_gamedata.sh
                            makes the stock movies (code/mc2movie.cpp)
  data/sound/<movie>.wav    a radio call's sound, which the comms window plays

Full-screen shots use art/<line>.png when it exists, else a stand-in from
stock art; a full movie whose detail names a staged cut (a directory in the
media directory, from the staged tools' `direct.py cut`: cut.json and its
engine frames) takes the lines that cut plays under from it, each shot's
camera move with the mechs over the clean plate as parallax
(planning/future-features/ENGINE-STAGED-ART.md). Briefings are the mission's own map (textures/<map>.burnin.tga)
with the player's drop point and numbered markers for its objectives,
placed from the mission spec through build_mission.py, so they match the
mission. Radio calls show a card with the speaker's name and the pilot's
stock video clip, or static for a voice with no clip.

The movies are named in the campaign and mission specs: a group's
pre_video ("<movie>.bik") and video ("<movie>"), the campaign's
final_video, an objective's radio ("<movie>").

usage: scripts/build_media.py --media DIR --src-data DIR --catalogue maps.json
           --game-dir DIR [--only MOVIE ...] [--keep DIR] [--jobs N]
           [--mod DIR ...]   (as build_campaign.py: vehicle types of a mod)
Movies are built side by side, one a process (--jobs, default every CPU;
--jobs 1 builds them one after another in this process).
Needs ffmpeg, ffprobe, ImageMagick (magick) and Pillow (python3-pil). Camera
moves are drawn frame by frame at sub-pixel precision with Pillow: ffmpeg's
zoompan rounds each frame's crop to whole pixels, and a slow pan jitters.
"""

import argparse
import concurrent.futures
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_mission as bm  # noqa: E402
import validate_campaign as vc  # noqa: E402

KINDS = ('full', 'brief', 'radio')
FPS = 24
SIZES = {'full': (960, 540), 'brief': (512, 512), 'radio': (256, 144)}


class MediaError(Exception):
    pass


#---------------------------------------------------------------- tables
def table(text, fields, name):
    """Rows of a | table, comments and blank lines skipped; the last field
    keeps any further bars."""
    rows = []
    for n, line in enumerate(text.split('\n'), 1):
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        parts = [p.strip() for p in line.split('|', fields - 1)]
        if len(parts) != fields:
            raise MediaError('%s:%d: expected %d fields separated by |' % (name, n, fields))
        rows.append(parts)
    return rows


def parse_movies(text, line_ids):
    """movies.txt as [{'name', 'kind', 'shots': [(line, focus)], ...}]."""
    movies, seen = [], set()
    for name, kind, detail, items in table(text, 4, 'movies.txt'):
        where = 'movies.txt: %s' % name
        if kind not in KINDS:
            raise MediaError('%s: kind must be one of %s' % (where, ', '.join(KINDS)))
        if name in seen:
            raise MediaError('%s: named twice' % where)
        seen.add(name)
        shots = []
        for item in items.split():
            line, _, focus = item.partition('@')
            if line not in line_ids:
                raise MediaError('%s: no line %s in lines.txt' % (where, line))
            if focus and kind != 'brief':
                raise MediaError('%s: %s: only a brief centres on an objective' % (where, item))
            shots.append((line, focus or None))
        if not shots:
            raise MediaError('%s: no lines' % where)
        m = {'name': name, 'kind': kind, 'shots': shots}
        if kind == 'full' and detail not in ('', '-'):
            m['staged'] = detail
        if kind == 'brief':
            m['spec'] = detail
        elif kind == 'radio':
            if len(shots) != 1:
                raise MediaError('%s: a radio call is one line' % where)
            card, _, clip = detail.partition(' ')
            m['card'], m['clip'] = card, (clip.strip() if clip.strip() not in ('', '-') else None)
        movies.append(m)
    return movies


#---------------------------------------------------------------- map geometry
def to_px(x, y, side, size):
    """World position to pixels of a square map image: the map spans
    -side/2..side/2, y up."""
    return (round((x + side / 2) / side * size, 2), round((side / 2 - y) / side * size, 2))


def markers(model):
    """The briefing's markers: the player's drop point, then each objective
    (primaries numbered in order, secondaries S): ring for an area, square
    for a building, dot for units."""
    players = [p for p in model['parts'] if p['side'] == 'player']
    marks = [{'label': 'DROP', 'shape': 'drop', 'x': sum(p['x'] for p in players) / len(players),
              'y': sum(p['y'] for p in players) / len(players)}]
    k = 0
    for o in model['objectives']:
        if o['secondary']:
            label = 'S'
        else:
            k += 1
            label = str(k)
        shape = 'ring' if o['kind'] == 'reach' else ('square' if 'row' in o else 'dot')
        marks.append({'id': o['id'], 'label': label, 'shape': shape, 'x': o['x'], 'y': o['y'],
                      'secondary': o['secondary']})
    return marks


OVERVIEW_MARGIN = 1.5    # the overview shows the markers' box this much wider
MAX_ZOOM = 3.0


def overview(points):
    """Centre and zoom for a shot that frames these points (fractions of
    the map image): the middle of their box, zoomed so the box with a
    margin fills the frame, from the whole map (1.0) to MAX_ZOOM."""
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    span = max(max(xs) - min(xs), max(ys) - min(ys)) * OVERVIEW_MARGIN
    zoom = MAX_ZOOM if span <= 0 else min(MAX_ZOOM, max(1.0, 1 / span))
    return ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2), zoom


def focus(model, oid):
    for o in model['objectives']:
        if o['id'] == oid:
            return (o['x'], o['y'])
    raise MediaError('%s: no objective %s' % (model['mission']['id'], oid))


def label_text(text):
    """Text for ImageMagick's label:, which expands % escapes and reads a
    file when the text starts with @."""
    text = text.replace('%', '%%')
    return '\\' + text if text.startswith('@') else text


#---------------------------------------------------------------- moves
NEAR_BG = 0.45   # a staged shot's ground takes this share of its camera move; the mechs all of it


def view_half(src, size, z):
    """Half the frame's width and height at zoom z over a still of src
    (w, h) pixels scaled to cover the frame `size`, as fractions of the
    still: a view centre nearer an edge than this is held in."""
    (w, h), (W, H) = src, size
    s = max(float(W) / w, float(H) / h) * z
    return (min(0.5, W / (2.0 * s * w)), min(0.5, H / (2.0 * s * h)))


def move_view(t, src, size, z0, z1, c0, c1):
    """The camera at t (0 to 1) of a move over a still of src (w, h)
    pixels: the still scaled to cover the frame `size`, then zoomed from z0
    to z1 while its centre moves from c0 to c1 (fractions of the image),
    the centre held where the frame stays inside the image. Returns Pillow's
    AFFINE data, which maps a frame pixel to an image pixel; nothing is
    rounded, so the move is smooth."""
    (w, h), (W, H) = src, size
    z = z0 + (z1 - z0) * t
    s = max(float(W) / w, float(H) / h) * z     # frame pixels per image pixel
    half = view_half(src, size, z)
    c = [min(max(a + (b - a) * t, m), 1.0 - m) for a, b, m in zip(c0, c1, half)]
    return (1.0 / s, 0.0, c[0] * w - W / (2.0 * s), 0.0, 1.0 / s, c[1] * h - H / (2.0 * s))


def move_frames(img, n, size, z0, z1, c0, c1):
    """n frames (Pillow images) of the still img moved as move_view says,
    linearly over the n frames."""
    from PIL import Image
    w, h = img.size
    # shrink once with a proper filter, so each frame's warp only enlarges:
    # a warp that shrinks skips pixels and the detail shimmers
    pre = min(1.0, max(float(size[0]) / w, float(size[1]) / h) * min(z0, z1))
    src = img if pre >= 1.0 else img.resize((max(1, round(w * pre)), max(1, round(h * pre))), Image.LANCZOS)
    kx, ky = src.size[0] / float(w), src.size[1] / float(h)
    for i in range(n):
        a, b, c, d, e, f = move_view(i / float(n), (w, h), size, z0, z1, c0, c1)
        yield src.transform(size, Image.AFFINE, (a * kx, b * kx, c * kx, d * ky, e * ky, f * ky),
                            resample=Image.BICUBIC)


def layer_move(shot, k):
    """(z0, z1, c0, c1) for a layer taking the share k of a staged shot's
    camera move (cut.json: zoom, centre, pan, push)."""
    c0 = tuple(shot['centre'])
    c1 = (c0[0] + shot['pan'][0] * k, c0[1] + shot['pan'][1] * k)
    return shot['zoom'], shot['zoom'] + shot['push'] * k, c0, c1


def ground_move(shot):
    """(z0, z1, c0, c1) for a staged shot's ground (bg): its own move when
    the cut gives one (bg_push, bg_pan: an arc, a dolly zoom, a pan or
    tilt that moves everything together; a missing one is no move), else
    NEAR_BG of the mechs'."""
    if 'bg_push' not in shot and 'bg_pan' not in shot:
        return layer_move(shot, NEAR_BG)
    c0 = tuple(shot['centre'])
    push, pan = shot.get('bg_push', 0.0), shot.get('bg_pan', (0.0, 0.0))
    return shot['zoom'], shot['zoom'] + push, c0, (c0[0] + pan[0], c0[1] + pan[1])


ROOM_SLACK = 0.002   # rounding in direct.py's zoom; far less than a pixel's move


def check_room(src, size, move, what):
    """Raise MediaError when a layer's move (z0, z1, c0, c1) over a still of
    src pixels leaves the still: below zoom 1 the frame shows past its
    edges, and a centre past view_half is held in, so the layer would stop
    part-way while the others go on. direct.py cut zooms in far enough
    (room_zoom); this catches a cut that did not. Checking both ends is
    enough: the centre moves linearly and the room changes monotonically."""
    z0, z1, c0, c1 = move
    for z, c in ((z0, c0), (z1, c1)):
        if z < 1.0 - 1e-9:
            raise MediaError('%s: zoom %.3f shows past the edges of the still' % (what, z))
        for v, m in zip(c, view_half(src, size, z)):
            if v < m - ROOM_SLACK or v > 1.0 - m + ROOM_SLACK:
                raise MediaError('%s: the move needs more zoom than %.3f to stay inside the still'
                                 ' (cut it again with direct.py cut)' % (what, z))


def held(frames, n, what):
    """n frames from frames, the last held if there are fewer (a filmed
    clip a frame or two short of its line's share)."""
    last = None
    for _ in range(n):
        last = next(frames, last)
        if last is None:
            raise MediaError('%s: no frames' % what)
        yield last


def clip_frames(path, size):
    """A filmed shot's clip (direct.py path) as Pillow RGB frames at FPS,
    scaled to cover size and cropped to it."""
    from PIL import Image
    w, h = size
    p = subprocess.Popen(['ffmpeg', '-v', 'error', '-i', path, '-vf',
                          'fps=%d,scale=%d:%d:force_original_aspect_ratio=increase,crop=%d:%d' % (FPS, w, h, w, h),
                          '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        while True:
            buf = p.stdout.read(w * h * 3)
            if len(buf) < w * h * 3:
                return
            yield Image.frombytes('RGB', size, buf)
    finally:
        p.kill()
        p.wait()


def share(total, weights):
    """total split in proportion to weights (a line's length between its
    staged shots)."""
    s = float(sum(weights))
    return [total * w / s for w in weights]


#---------------------------------------------------------------- tools
def failed(tool, stderr):
    return MediaError('%s failed: %s' % (tool, stderr.decode('utf-8', 'replace').strip()[-600:]))


def run(cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode:
        raise failed(cmd[0], r.stderr)
    return r.stdout.decode('utf-8', 'replace')


def duration(path):
    return float(run(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', path]))


class Builder:
    def __init__(self, media, src_data, catalogue, game_dir, work, mods=()):
        self.media, self.src, self.cat, self.game, self.w = media, src_data, catalogue, game_dir, work
        self.mods = mods
        self.font = run(['fc-match', '-f', '%{file}', 'DejaVu Sans:bold']).strip()
        with open(os.path.join(media, 'lines.txt'), encoding='utf-8') as f:
            self.lines = {lid: text for lid, _spk, text in table(f.read(), 3, 'lines.txt')}
        self.movies_dir = os.path.join(game_dir, 'data', 'movies')
        self.sound_dir = os.path.join(game_dir, 'data', 'sound')
        os.makedirs(self.movies_dir, exist_ok=True)
        os.makedirs(self.sound_dir, exist_ok=True)

    def p(self, name):
        return os.path.join(self.w, name)

    def voice(self, lid):
        path = os.path.join(self.media, 'voice', lid + '.wav')
        if not os.path.isfile(path):
            raise MediaError('no voice/%s.wav: run voice.py --dir %s' % (lid, self.media))
        return path

    # ---- audio
    def narration(self, lid):
        out = self.p(lid + '.a.wav')
        run(['ffmpeg', '-v', 'error', '-y', '-i', self.voice(lid), '-af', 'aresample=44100,apad=pad_dur=0.6',
             '-ac', '1', out])
        return out

    def radio_audio(self, lid):
        """Band-limited and compressed, a hiss bed, a squelch at each end;
        the noise seeded from the line, so a build is the same every time
        and no two calls sound alike."""
        out, src = self.p(lid + '.a.wav'), self.voice(lid)
        d = duration(src) + 0.6
        seed = zlib.crc32(lid.encode()) & 0x7fffffff
        run(['ffmpeg', '-v', 'error', '-y', '-i', src,
             '-f', 'lavfi', '-i', 'anoisesrc=color=white:amplitude=0.25:duration=0.12:sample_rate=44100:seed=%d' % seed,
             '-f', 'lavfi', '-i', 'anoisesrc=color=pink:amplitude=0.02:sample_rate=44100:seed=%d' % (seed + 1),
             '-f', 'lavfi', '-i',
             'anoisesrc=color=white:amplitude=0.25:duration=0.15:sample_rate=44100:seed=%d' % (seed + 2),
             '-filter_complex',
             '[0]aresample=44100,highpass=f=350,lowpass=f=3000,acompressor=threshold=0.1:ratio=6:makeup=3,'
             'volume=1.4[v];[1]highpass=f=1500[s1];[3]highpass=f=1500[s2];[s1][v][s2]concat=n=3:v=0:a=1[c];'
             '[2]atrim=0:%.3f,highpass=f=400,lowpass=f=4000[bed];'
             '[c][bed]amix=inputs=2:duration=first:normalize=0,apad=pad_dur=0.3[out]' % d,
             '-map', '[out]', '-ac', '1', out])
        return out

    # ---- video
    def caption(self, lid, width):
        """The line's text as an image (ffmpeg's drawtext draws line breaks
        as boxes), wrapped."""
        words, rows, row = self.lines[lid].split(), [], ''
        for word in words:
            if row and len(row) + 1 + len(word) > width:
                rows.append(row)
                row = word
            else:
                row = (row + ' ' + word).strip()
        rows.append(row)
        return '\n'.join(rows)

    def caption_png(self, cap, size, out):
        """The caption as a translucent box of white text."""
        w, h = size
        run(['magick', '-background', 'rgba(0,0,0,0.55)', '-fill', 'white', '-font', self.font,
             '-pointsize', str(min(h // 18, w // 32)), '-interline-spacing', '3', 'label:' + label_text(cap),
             '-bordercolor', 'rgba(0,0,0,0.55)', '-border', '8', out])
        return out

    def kenburns(self, img, out, secs, size, z0, z1, c0, c1, cap=None):
        """A still, zoomed from z0 to z1 while its centre moves from c0 to
        c1 (fractions of the image), with a caption along the bottom."""
        from PIL import Image
        n = int(secs * FPS + 0.5)
        self.encode(move_frames(Image.open(img).convert('RGB'), n, size, z0, z1, c0, c1), out, secs, size, cap)

    def encode(self, frames, out, secs, size, cap):
        """Frames (Pillow RGB images) into a video segment, with the
        caption along the bottom and a fade at each end."""
        w, h = size
        args, f = [], '[0]'
        if cap:
            args = ['-i', self.caption_png(cap, size, out + '.cap.png')]
            f = '[0][1]overlay=(W-w)/2:H-h-%d,' % (h // 14)
        f += 'fade=t=in:st=0:d=0.3,fade=t=out:st=%.3f:d=0.3,format=yuv420p' % (secs - 0.3)
        with tempfile.TemporaryFile() as err:
            enc = subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24',
                                    '-s', '%dx%d' % (w, h), '-r', str(FPS), '-i', '-'] + args +
                                   ['-filter_complex', f, '-r', str(FPS), out], stdin=subprocess.PIPE, stderr=err)
            try:
                for frame in frames:
                    enc.stdin.write(frame.tobytes())
                enc.stdin.close()
            except BrokenPipeError:
                pass   # ffmpeg stopped: its own message follows
            if enc.wait():
                err.seek(0)
                raise failed('ffmpeg', err.read())

    def mpg(self, out, ids):
        """Join the segments and their audio; encode as the stock movies."""
        args, f = [], ''
        for i, lid in enumerate(ids):
            args += ['-i', self.p(lid + '.v.mp4'), '-i', self.p(lid + '.a.wav')]
            f += '[%d:v][%d:a]' % (2 * i, 2 * i + 1)
        run(['ffmpeg', '-v', 'error', '-y'] + args + [
            '-filter_complex', '%sconcat=n=%d:v=1:a=1[v][a]' % (f, len(ids)), '-map', '[v]', '-map', '[a]',
            '-c:v', 'mpeg1video', '-q:v', '2', '-c:a', 'mp2', '-b:a', '224k', '-ar', '44100', '-ac', '1',
            '-r', str(FPS), '-f', 'mpeg', out])

    # ---- movies
    def standin(self):
        out = self.p('standin.png')
        if not os.path.isfile(out):
            run(['magick', os.path.join(self.src, 'art', 'mcl_cm_op1_1.tga'), '-background', 'black',
                 '-flatten', out])
        return out

    def staged_cut(self, m):
        """A full movie's staged cut (detail: its directory in the media
        directory, from direct.py cut): its shots grouped by the line they
        play under, or None."""
        if not m.get('staged'):
            return None
        d = os.path.join(self.media, m['staged'])
        try:
            with open(os.path.join(d, 'cut.json')) as f:
                cut = json.load(f)
        except OSError:
            raise MediaError('%s: no staged cut %s/cut.json' % (m['name'], d))
        lines = {}
        for s in cut['shots']:
            if 'line' not in s:
                raise MediaError('%s: %s/cut.json: shot %s has no line (cut it again with direct.py cut)' %
                                 (m['name'], d, s.get('num')))
            lines.setdefault(s['line'], []).append(s)
        if not any(lid in lines for lid, _ in m['shots']):
            raise MediaError('%s: the staged cut plays under none of its lines' % m['name'])
        return d, lines

    def staged(self, d, shots, out, secs, size, cap):
        """A line from staged shots: each one's camera move (cut.json) over
        its engine frame, the mechs' layer (fg) taking all of the move and
        the ground (bg, the clean plate) NEAR_BG of it, which is the
        parallax, or its own move (ground_move); the line's length shared
        between its shots in proportion to theirs; hard cuts, then the
        caption and fades as for a still. A flat shot (layered false) is
        one image and plays the camera move alone: a ground move on it
        (bg_push, bg_pan) has nothing to move and is not played. A filmed
        shot (clip) plays its clip from the start, its last frame held if
        the line gives it longer."""
        # frames per shot, the last taking the remainder so the line's video
        # is as long as its voice
        total = int(secs * FPS + 0.5)
        counts = [max(1, int(t * FPS + 0.5)) for t in share(secs, [s['secs'] for s in shots])]
        counts[-1] = max(1, total - sum(counts[:-1]))
        self.encode(self.staged_frames(d, shots, counts, size), out, secs, size, cap)

    def staged_frames(self, d, shots, counts, size):
        from PIL import Image
        for s, n in zip(shots, counts):
            def img(name):
                return Image.open(os.path.join(d, '%s%d.png' % (name, s['num'])))
            if s.get('clip'):
                # filmed: the engine's camera made the move (direct.py path)
                path = os.path.join(d, s['clip'])
                yield from held(clip_frames(path, size), n, path)
                continue
            if not s.get('layered'):
                yield from move_frames(img('r').convert('RGB'), n, size, *layer_move(s, 1.0))
                continue
            plate, ground = img('bg').convert('RGB'), ground_move(s)
            if 'bg_push' in s or 'bg_pan' in s:
                check_room(plate.size, size, ground, '%s/cut.json: shot %s ground' % (d, s['num']))
            bg = move_frames(plate, n, size, *ground)
            fg = move_frames(img('fg').convert('RGBA'), n, size, *layer_move(s, 1.0))
            for b, f in zip(bg, fg):
                b.paste(f, (0, 0), f)   # the mechs over the ground, by their alpha
                yield b

    def full(self, m):
        cut = self.staged_cut(m)
        for lid, _ in m['shots']:
            secs = duration(self.narration(lid))
            art = os.path.join(self.media, 'art', lid + '.png')
            cap = self.caption(lid, 52)
            if cut and lid in cut[1]:
                self.staged(cut[0], cut[1][lid], self.p(lid + '.v.mp4'), secs, SIZES['full'], cap)
            elif os.path.isfile(art):
                self.kenburns(art, self.p(lid + '.v.mp4'), secs, SIZES['full'], 1.0, 1.12, (0.5, 0.5),
                              (0.5, 0.47), cap)
            else:
                self.kenburns(self.standin(), self.p(lid + '.v.mp4'), secs, SIZES['full'], 1.0, 1.25,
                              (0.5, 0.5), (0.55, 0.45), cap)

    def brief_map(self, model, name):
        """The mission's map, dimmed, with a faint grid and its markers."""
        mapname = model['mission']['map']
        entry = model['map']
        side = entry.get('side')
        if not side:
            raise MediaError('%s: the catalogue has no map size for %s' % (name, mapname))
        tex = os.path.join(self.src, 'textures', '%s.burnin.tga' % mapname)
        if not os.path.isfile(tex):
            raise MediaError('%s: no textures/%s.burnin.tga' % (name, mapname))
        size = int(run(['magick', 'identify', '-format', '%w', tex]))
        grid = ' '.join('M %d,0 L %d,%d M 0,%d L %d,%d' % (g, g, size, g, size, g)
                        for g in range(size // 20, size, size // 20))
        draw = []
        fs = max(13, size // 90)
        colours = {'drop': '#40ff60', 'ring': '#40c0ff', 'square': '#ff4040', 'dot': '#ff4040'}
        for mk in markers(model):
            x, y = to_px(mk['x'], mk['y'], side, size)
            colour = '#ffb040' if mk.get('secondary') else colours[mk['shape']]
            r = size // 100
            if mk['shape'] == 'ring':
                shape = 'circle %d,%d %d,%d' % (x, y, x + r * 2.5, y)
            elif mk['shape'] == 'square':
                shape = 'rectangle %d,%d %d,%d' % (x - r, y - r, x + r, y + r)
            else:
                shape = 'circle %d,%d %d,%d' % (x, y, x + r, y)
            draw += ['-stroke', colour, '-strokewidth', '3', '-fill', 'none', '-draw', shape,
                     '-stroke', 'none', '-fill', colour, '-annotate', '+%d+%d' % (x + r * 3, y + fs // 3),
                     mk['label']]
        out = self.p(name + '.map.png')
        run(['magick', tex, '-modulate', '70,60', '-stroke', 'rgba(64,255,96,0.18)', '-strokewidth', '1',
             '-fill', 'none', '-draw', "path '%s'" % grid, '-font', self.font, '-pointsize', str(fs)]
            + draw + [out])
        return out, side

    def brief(self, m, campaign_dir):
        path = os.path.join(campaign_dir, m['spec'])
        with open(path, encoding='utf-8') as f:
            spec = bm.load_spec(f.read())
        data = vc.DataTree([self.src])
        model = bm.resolve(spec, self.cat, bm.all_units(data, self.mods))
        img, side = self.brief_map(model, m['name'])
        # fractions of the map image; move_view keeps the frame inside it
        frac = lambda xy: tuple(min(max(v, 0.0), 1.0)  # noqa: E731
                                for v in ((xy[0] + side / 2) / side, (side / 2 - xy[1]) / side))
        marks = markers(model)
        # a shot with no focus frames the whole operation, not the whole map
        centre, zoom = overview([frac((mk['x'], mk['y'])) for mk in marks])
        prev = frac((marks[0]['x'], marks[0]['y']))
        for lid, oid in m['shots']:
            secs = duration(self.narration(lid))
            cap = self.caption(lid, 44)
            if oid:
                at = frac(focus(model, oid))
                z = max(zoom, 2.0)
                self.kenburns(img, self.p(lid + '.v.mp4'), secs, SIZES['brief'], z, z * 1.3, prev, at, cap)
                prev = at
            else:
                self.kenburns(img, self.p(lid + '.v.mp4'), secs, SIZES['brief'], zoom, zoom * 1.1, centre,
                              centre, cap)
                prev = centre

    def radio(self, m):
        lid = m['shots'][0][0]
        secs = duration(self.radio_audio(lid))
        card = self.p(m['name'] + '.card.png')
        run(['magick', '-size', '512x288', 'xc:#081008', '-fill', 'black', '-draw', 'rectangle 36,50 302,239',
             '-fill', '#40ff60', '-font', self.font, '-pointsize', '30', '-annotate', '+320+110', m['card'],
             '-pointsize', '15', '-annotate', '+320+145', 'LANCE CHANNEL' if m['clip'] else 'INTERCEPT',
             '-stroke', '#40ff60', '-strokewidth', '4', '-fill', 'none', '-draw', 'rectangle 2,2 509,285', card])
        scan = self.p('scan.png')
        if not os.path.isfile(scan):
            run(['magick', '-size', '512x288', 'pattern:horizontal2', '-fuzz', '10%', '-transparent', 'white',
                 '-channel', 'A', '-evaluate', 'multiply', '0.3', '+channel', scan])
        n = int(secs * FPS + 0.5)
        fade = 'fade=t=in:st=0:d=0.2,fade=t=out:st=%.3f:d=0.3,format=yuv420p' % (secs - 0.3)
        out = self.p(lid + '.v.mp4')
        if m['clip']:
            # the pilot's stock clip (76x54, static at both ends): its opening
            # static as the channel opens, then its middle looped
            clip = os.path.join(self.src, 'movies', m['clip'] + '.mp4')
            if not os.path.isfile(clip):
                raise MediaError('%s: no movies/%s.mp4' % (m['name'], m['clip']))
            mid = self.p(m['clip'] + '.mid.mp4')
            run(['ffmpeg', '-v', 'error', '-y', '-ss', '0.4', '-to', '3.3', '-i', clip, '-an', '-vf',
                 'fps=%d' % FPS, mid])
            run(['ffmpeg', '-v', 'error', '-y', '-loop', '1', '-i', card, '-t', '0.35', '-i', clip,
                 '-stream_loop', '-1', '-i', mid, '-loop', '1', '-i', scan, '-filter_complex',
                 '[1:v]fps=%d,setpts=PTS-STARTPTS[s];[2:v]setpts=PTS-STARTPTS[m];[s][m]concat=n=2:v=1:a=0,'
                 'scale=266:189:flags=lanczos[p];[0][p]overlay=36:50[c];[c][3]overlay,scale=256:144,%s'
                 % (FPS, fade), '-frames:v', str(n), '-r', str(FPS), out])
        else:
            # no face on an intercepted channel: static in the box
            run(['ffmpeg', '-v', 'error', '-y', '-loop', '1', '-i', card, '-f', 'lavfi', '-i',
                 'nullsrc=s=266x189:r=%d,geq=random(1)*200:128:128,format=yuv420p' % FPS,
                 '-loop', '1', '-i', scan, '-filter_complex',
                 '[1:v]format=gray,format=yuv420p[p];[0][p]overlay=36:50[c];[c][2]overlay,scale=256:144,%s' % fade,
                 '-frames:v', str(n), '-r', str(FPS), out])
        self.mpg(os.path.join(self.movies_dir, m['name'] + '.mpg'), [lid])
        run(['ffmpeg', '-v', 'error', '-y', '-i', self.p(lid + '.a.wav'), '-ar', '22050', '-ac', '1',
             '-c:a', 'pcm_s16le', os.path.join(self.sound_dir, m['name'] + '.wav')])

    def build(self, m, campaign_dir):
        if m['kind'] == 'radio':
            self.radio(m)
        else:
            self.full(m) if m['kind'] == 'full' else self.brief(m, campaign_dir)
            self.mpg(os.path.join(self.movies_dir, m['name'] + '.mpg'), [lid for lid, _ in m['shots']])
        out = os.path.join(self.movies_dir, m['name'] + '.mpg')
        return '%-10s %-5s %5.1fs %8d bytes' % (m['name'], m['kind'], duration(out), os.path.getsize(out))


def check_focus(movies, campaign_dir, catalogue, src_data, mods=()):
    """Every brief's line@objective names an objective of its mission,
    checked before any movie is built."""
    units = None
    for m in movies:
        if m['kind'] != 'brief' or not any(oid for _lid, oid in m['shots']):
            continue
        path = os.path.join(campaign_dir, m['spec'])
        if not os.path.isfile(path):
            raise MediaError('%s: no mission spec %s' % (m['name'], m['spec']))
        if units is None:
            units = bm.all_units(vc.DataTree([src_data]), mods)
        with open(path, encoding='utf-8') as f:
            model = bm.resolve(bm.load_spec(f.read()), catalogue, units)
        for _lid, oid in m['shots']:
            if oid:
                focus(model, oid)


def in_order(fn, items, jobs, initializer=None, initargs=()):
    """fn(item) for each item, yielded in the items' order. With jobs > 1
    they run in that many processes (fn and the items must pickle); the
    first error is raised and the work not started is dropped."""
    if jobs <= 1 or len(items) <= 1:
        if initializer:
            initializer(*initargs)
        for item in items:
            yield fn(item)
        return
    n = min(jobs, len(items), 61 if os.name == 'nt' else jobs)   # Windows' most
    with concurrent.futures.ProcessPoolExecutor(n, initializer=initializer, initargs=initargs) as pool:
        futures = [pool.submit(fn, item) for item in items]
        try:
            for f in futures:
                yield f.result()
        finally:
            for f in futures:
                f.cancel()


# a worker's builder settings, set once per process (the catalogue is large)
_job = {}


def _start(media, src_data, catalogue, game_dir, campaign_dir, work, mods=()):
    _job.update(media=media, src=src_data, cat=catalogue, game=game_dir, campaign=campaign_dir, work=work,
                mods=mods)


def _build(m):
    """One movie, in its own scratch directory: movies share no files."""
    work = os.path.join(_job['work'], m['name'])
    os.makedirs(work, exist_ok=True)
    b = Builder(_job['media'], _job['src'], _job['cat'], _job['game'], work, _job['mods'])
    return b.build(m, _job['campaign'])


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--media', required=True, help='the campaign media directory (movies.txt, lines.txt, voice/)')
    ap.add_argument('--src-data', required=True)
    ap.add_argument('--catalogue', required=True, help='maps.json from scripts/map_catalogue.py')
    ap.add_argument('--game-dir', required=True)
    ap.add_argument('--only', nargs='*', help='movies to build (default: all)')
    ap.add_argument('--keep', help='also keep the slides, maps and audio here (a folder a movie), to look at')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1,
                    help='movies built at once (default: every CPU)')
    ap.add_argument('--mod', action='append', default=[], metavar='DIR', help=bm.MOD_HELP)
    args = ap.parse_args(argv)
    for tool in ('ffmpeg', 'ffprobe', 'magick', 'fc-match'):
        if not shutil.which(tool):
            print('build_media: needs %s' % tool, file=sys.stderr)
            return 2
    try:
        import PIL  # noqa: F401
    except ImportError:
        print('build_media: needs Pillow (python3-pil)', file=sys.stderr)
        return 2
    try:
        with open(os.path.join(args.media, 'lines.txt'), encoding='utf-8') as f:
            line_ids = {lid for lid, _s, _t in table(f.read(), 3, 'lines.txt')}
        with open(os.path.join(args.media, 'movies.txt'), encoding='utf-8') as f:
            movies = parse_movies(f.read(), line_ids)
        unknown = set(args.only or ()) - {m['name'] for m in movies}
        if unknown:
            raise MediaError('--only: no movie %s in movies.txt' % ', '.join(sorted(unknown)))
        with open(args.catalogue) as f:
            catalogue = {e['name'].lower(): e for e in json.load(f)}
        campaign_dir = os.path.dirname(os.path.abspath(args.media.rstrip('/')))
        check_focus(movies, campaign_dir, catalogue, args.src_data, args.mod)
        todo = [m for m in movies if not args.only or m['name'] in args.only]
        with tempfile.TemporaryDirectory() as work:
            for line in in_order(_build, todo, args.jobs, _start,
                                 (args.media, args.src_data, catalogue, args.game_dir, campaign_dir, work, args.mod)):
                print(line, flush=True)
            if args.keep:
                for m in todo:   # a folder each: movies may make files of the same name
                    src, dst = os.path.join(work, m['name']), os.path.join(args.keep, m['name'])
                    os.makedirs(dst, exist_ok=True)
                    for name in os.listdir(src):
                        if name.endswith(('.png', '.a.wav')):
                            shutil.copy(os.path.join(src, name), dst)
    except (MediaError, bm.SpecError) as e:
        print('build_media: %s' % e, file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
