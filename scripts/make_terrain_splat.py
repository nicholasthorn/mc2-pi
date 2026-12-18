#!/usr/bin/env python3
"""Ground materials for a map: weights from its colour map, four tiling layers.

Writes, for a mod's data/textures/ (MOD-TEXTURES.md, "Ground materials"):

  <name>.splat.tga   RGBA weights over the whole map, the colour map's
                     orientation: R grass, G dirt, B rock, A gravel.
  <name>.layers.png  the four materials, 2 x 2, each tiling, around middle
                     grey (the game multiplies by twice them: 128 leaves the
                     colour map as it is). Cook it to KTX2 with the command
                     printed at the end, or rename it .tga.

The weights sort the colour map's pixels by hue, saturation and brightness:
green is grass, warm and saturated is dirt, grey and dark is rock, grey and
light is gravel. A map whose colours mean something else needs its own.

  python3 scripts/make_terrain_splat.py --colour-map sm_03.burnin.tga --name sm_03 --out out/

Needs numpy and Pillow (python3-numpy, python3-pil).
"""
import argparse
import os
import sys


def smoothstep(np, x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def weights_from_colour_map(np, rgb):
    """rgb: float array (h, w, 3) in 0..1. Returns (h, w, 4) weights adding up to 1."""
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    mx = rgb.max(-1)
    mn = rgb.min(-1)
    sat = (mx - mn) / (mx + 1e-4)
    greenish = np.clip((g - np.maximum(r, b)) / (mx + 1e-4) * 6.0, 0.0, 1.0)
    warm = (np.clip(((r - g) / (mx + 1e-4) + 0.06) * 8.0, 0.0, 1.0)
            * (b < 0.85 * g) * smoothstep(np, sat, 0.12, 0.22))
    grey = 1.0 - smoothstep(np, sat, 0.10, 0.30)
    light = smoothstep(np, mx, 0.28, 0.40)
    w = np.stack([greenish * (1.0 - grey),        # grass
                  warm * (1.0 - grey * 0.5),       # dirt
                  grey * (1.0 - light),            # rock
                  grey * light], -1) + 1e-3        # gravel
    w[..., 0] += 0.05                              # grass where nothing is sure
    return w / w.sum(-1, keepdims=True)


# ---------------------------------------------------------------- tiling noise

def band_noise(np, n, lo, hi, seed):
    """Periodic noise with frequencies between lo and hi cycles a tile, std 1."""
    rng = np.random.default_rng(seed)
    f = np.fft.fftfreq(n) * n
    fx, fy = np.meshgrid(f, f)
    k = np.sqrt(fx * fx + fy * fy)
    spec = (rng.normal(size=(n, n)) + 1j * rng.normal(size=(n, n))) * ((k >= lo) & (k <= hi))
    a = np.real(np.fft.ifft2(spec))
    return (a - a.mean()) / (a.std() + 1e-9)


def voronoi(np, n, cells, seed):
    """Periodic Voronoi on a jittered cells x cells grid: distances to the
    nearest and second nearest point, and the nearest point's index."""
    rng = np.random.default_rng(seed)
    step = n / cells
    jitter = rng.random((cells, cells, 2))
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float64) + 0.5
    cx, cy = (xx // step).astype(int), (yy // step).astype(int)
    d1 = np.full((n, n), np.inf)
    d2 = np.full((n, n), np.inf)
    ident = np.zeros((n, n), int)
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            gx, gy = cx + ox, cy + oy
            jx, jy = jitter[gy % cells, gx % cells, 0], jitter[gy % cells, gx % cells, 1]
            d = np.hypot((gx + jx) * step - xx, (gy + jy) * step - yy)
            closer = d < d1
            d2 = np.where(closer, d1, np.minimum(d2, d))
            ident = np.where(closer, (gy % cells) * cells + gx % cells, ident)
            d1 = np.where(closer, d, d1)
    return d1, d2, ident


def shade(np, h, strength=1.0):
    """Light from the north-west on a periodic height field; 1 on flat ground."""
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    lz = 0.707
    lit = (0.5 * gx + 0.5 * gy + lz) / np.sqrt(1.0 + gx * gx + gy * gy) / lz
    return np.maximum(lit, 0.05)


def finish(np, lum, tint, contrast):
    """Brightness variation (mean 1) times a light tint, into 0..255 around 128."""
    lum = lum / lum.mean()
    lum = 1.0 + (lum - 1.0) * contrast
    return np.clip(0.5 * lum[..., None] * np.asarray(tint)[None, None] * 255.0, 0, 255)


# ---------------------------------------------------------------- materials

def grass(np, n, seed=1):
    from PIL import Image, ImageDraw
    rng = np.random.default_rng(seed)
    big = 2 * n                                    # drawn at twice the size, then halved
    img = Image.new('L', (big, big), 45)
    draw = ImageDraw.Draw(img)
    count = int(110 * n * n / 1024)
    x0, y0 = rng.random(count) * big, rng.random(count) * big
    lean = rng.normal(0.0, 0.45, count)
    length = rng.uniform(12, 30, count) * big / 2048
    value = rng.integers(70, 225, count)
    width = max(1, round(big / 700))
    for x, y, a, ln, v in zip(x0, y0, lean, length, value):
        dx, dy = np.sin(a) * ln, -np.cos(a) * ln
        for ox in (-big, 0, big):                  # drawn again across each edge, so it tiles
            for oy in (-big, 0, big):
                if -30 < x + ox < big + 30 and -30 < y + oy < big + 30:
                    draw.line([(x + ox, y + oy), (x + ox + dx, y + oy + dy)], fill=int(v), width=width)
    h = np.asarray(img.resize((n, n), Image.LANCZOS), np.float64) / 255.0
    clumps = band_noise(np, n, 6, 24, seed + 1)       # tufts and thin patches, seen from further off
    lum = (0.35 + h) * (1.0 + 0.14 * clumps)
    lum *= shade(np, h * 3.0) ** 0.4
    return finish(np, lum, (0.95, 0.92, 0.86), 1.0)


def dirt(np, n, seed=2):
    rng = np.random.default_rng(seed)
    cells = 60
    d1, d2, ident = voronoi(np, n, cells, seed)
    keep = rng.random(cells * cells)[ident] > 0.75             # a stone in one cell of four, its cell's shape
    pebbles = np.clip((d2 - d1) / 4.0, 0.0, 1.0) ** 0.5 * keep
    h = 0.6 * band_noise(np, n, 1, 12, seed + 1) + 0.4 * band_noise(np, n, 60, 200, seed + 2) + 1.2 * pebbles
    cd1, cd2, _ = voronoi(np, n, 9, seed + 3)
    cracks = np.clip(1.0 - (cd2 - cd1) / 2.5, 0.0, 1.0) * (band_noise(np, n, 2, 6, seed + 4) > 0.6)
    lum = (1.0 + 0.08 * h) * shade(np, h * 0.6) ** 0.8 * (1.0 - 0.35 * cracks)
    return finish(np, lum, (1.04, 1.0, 0.94), 0.9)


def rock(np, n, seed=3):
    rng = np.random.default_rng(seed)
    d1, d2, ident = voronoi(np, n, 8, seed)
    h = 0.5 * band_noise(np, n, 1, 10, seed + 1) + 0.3 * band_noise(np, n, 40, 160, seed + 2)
    h += 1.8 * np.clip((d2 - d1) / 10.0, 0.0, 1.0)            # slabs raised, seams sunk
    lum = 1.0 + 0.05 * h + 0.05 * rng.normal(0.0, 1.0, 64)[ident]
    lum *= shade(np, h * 1.2) ** 0.9
    lum *= 1.0 - 0.45 * np.clip(1.0 - (d2 - d1) / 2.0, 0.0, 1.0)
    return finish(np, lum, (1.0, 1.0, 1.02), 1.0)


def gravel(np, n, seed=4):
    rng = np.random.default_rng(seed)
    cells = 70
    d1, d2, ident = voronoi(np, n, cells, seed)
    shadeval = rng.random(cells * cells)[ident]
    h = np.clip((d2 - d1) / (n / cells * 0.5), 0.0, 1.0) ** 0.5   # rounded stones, low at the gaps
    lum = (0.75 + 0.5 * shadeval) * shade(np, h * 6.0) ** 0.9
    lum *= 1.0 - 0.5 * np.clip(1.0 - (d2 - d1) / 1.5, 0.0, 1.0)
    lum += 0.05 * band_noise(np, n, 4, 20, seed + 1)
    return finish(np, lum, (1.0, 0.99, 0.97), 0.8)


MATERIALS = (grass, dirt, rock, gravel)


def make_layers(np, n):
    """The four materials, 2 x 2, as uint8 (2n, 2n, 3)."""
    out = np.zeros((2 * n, 2 * n, 3))
    for i, make in enumerate(MATERIALS):
        r, c = divmod(i, 2)
        out[r * n:(r + 1) * n, c * n:(c + 1) * n] = make(np, n)
    return out.astype(np.uint8)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--colour-map', required=True, help="the map's colour map (TGA, JPG, PNG)")
    ap.add_argument('--name', required=True, help='the colour map name the files take, e.g. sm_03')
    ap.add_argument('--out', required=True, help='folder to write to')
    ap.add_argument('--weights-size', type=int, default=1024)
    ap.add_argument('--layer-size', type=int, default=1024, help='pixels a side of each material')
    args = ap.parse_args(argv)
    try:
        import numpy as np
        from PIL import Image, ImageFilter
    except ImportError as e:
        sys.exit('make_terrain_splat: needs numpy and Pillow (%s)' % e)

    os.makedirs(args.out, exist_ok=True)
    cm = Image.open(args.colour_map).convert('RGB').resize((args.weights_size,) * 2, Image.BILINEAR)
    w = weights_from_colour_map(np, np.asarray(cm, np.float64) / 255.0)
    weights = Image.fromarray((w * 255.0 + 0.5).clip(0, 255).astype(np.uint8), 'RGBA')
    weights = weights.filter(ImageFilter.GaussianBlur(1.0))
    splat = os.path.join(args.out, args.name + '.splat.tga')
    weights.save(splat)
    layers = os.path.join(args.out, args.name + '.layers.png')
    Image.fromarray(make_layers(np, args.layer_size)).save(layers)
    share = (w.mean((0, 1)) * 100).round(1)
    print('%s: grass %.1f%%, dirt %.1f%%, rock %.1f%%, gravel %.1f%%' % ((splat,) + tuple(share)))
    print('%s; cook it (under 4 MB):' % layers)
    print('  basisu -ktx2 -linear -uastc -uastc_rdo_l 5 -mipmap -file %s -output_file %s'
          % (layers, os.path.join(args.out, args.name + '.layers.ktx2')))


if __name__ == '__main__':
    main()
