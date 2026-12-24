#!/usr/bin/env python3
"""Train cars of our own: an engine, a boxcar, a flat car and a tanker, as
vehicle types a mission's [Trains] block can name
(planning/future-features/TRAINS.md, section 4).

Everything is made here from boxes, prisms and cylinders, with painted flat
textures: no file of the 1998 or the 2001 game, or of any mod, is read. The
output is the mod folder mods/trains/, which is committed:

  mod.json
  data/objects/movobj_add.fit        the four type numbers (code/movobj.h)
  data/objects/<type>.fit            the vehicle type, in the stock format
  data/tgl/<type>.ini                the appearance
  data/tgl/<type>.ase                the model: 3ds Max ASCII, which is what the
  data/tgl/<type>dam.ase               engine reads vehicle shapes from; its
  data/tgl/<type>x.ase                 wreck; the shape that casts the shadow
  data/tgl/128/<type>.tga, <type>dam.tga, traincarx.tga

A model's units are world units, its front is -y and z is up (the stock
vehicles' axes). A car is 72 long and its couplers reach 42 from its centre,
so cars 84 apart, MechCommander 1's spacing, stand coupler to coupler.

usage: scripts/make_train_models.py [--out DIR] [--check]
  --out DIR   where to write (default: mods/trains beside scripts/)
  --check     write nothing; exit 1 if a file there differs from what this makes
"""
import argparse
import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_mod  # noqa: E402

SPACING = 84.0          # the spacing the models are made for
HALF_BODY = 36.0        # a car's body, from its centre
HALF_COUPLED = 42.0     # to the coupler's face
DECK = 6.0              # top of the underframe


# --------------------------------------------------------------------------
# Random numbers that are the same on every Python: a small LCG.
class Rng:
    def __init__(self, seed):
        self.s = (seed * 2654435761 + 12345) & 0xffffffff

    def next(self):             # 0 <= r < 1
        self.s = (self.s * 1664525 + 1013904223) & 0xffffffff
        return (self.s >> 8) / float(1 << 24)

    def span(self, a, b):
        return a + (b - a) * self.next()


# --------------------------------------------------------------------------
# The texture: a 256 x 256 picture a model's faces take rectangles of.
SIZE = 256


class Picture:
    def __init__(self, seed):
        self.px = [(0, 0, 0)] * (SIZE * SIZE)
        self.rng = Rng(seed)

    def fill(self, r, colour, grain=0):
        """A rectangle (x0, y0, x1, y1) of one colour, each pixel up to
        grain lighter or darker."""
        x0, y0, x1, y1 = r
        for y in range(y0, y1):
            for x in range(x0, x1):
                g = int(self.rng.span(-grain, grain)) if grain else 0
                self.px[y * SIZE + x] = tuple(max(0, min(255, c + g)) for c in colour)

    def shade(self, r, by):
        """Lighter (by > 1) or darker."""
        x0, y0, x1, y1 = r
        for y in range(max(0, y0), min(SIZE, y1)):
            for x in range(max(0, x0), min(SIZE, x1)):
                i = y * SIZE + x
                self.px[i] = tuple(max(0, min(255, int(c * by))) for c in self.px[i])

    def planks(self, r, step, upright=True, by=0.72):
        x0, y0, x1, y1 = r
        if upright:
            for x in range(x0 + step, x1, step):
                self.shade((x, y0, x + 1, y1), by)
        else:
            for y in range(y0 + step, y1, step):
                self.shade((x0, y, x1, y + 1), by)

    def frame(self, r, by=0.6, width=1):
        x0, y0, x1, y1 = r
        self.shade((x0, y0, x1, y0 + width), by)
        self.shade((x0, y1 - width, x1, y1), by)
        self.shade((x0, y0, x0 + width, y1), by)
        self.shade((x1 - width, y0, x1, y1), by)

    def disc(self, cx, cy, radius, colour):
        for y in range(int(cy - radius), int(cy + radius) + 1):
            for x in range(int(cx - radius), int(cx + radius) + 1):
                if 0 <= x < SIZE and 0 <= y < SIZE and (x - cx) ** 2 + (y - cy) ** 2 <= radius * radius:
                    self.px[y * SIZE + x] = colour

    def scorch(self, seed):
        """The wreck's picture: burnt dark, with soot patches and bare,
        rusted metal showing."""
        rng = Rng(seed)
        self.px = [(int(r * 0.46 + 20), int(g * 0.40 + 16), int(b * 0.36 + 13)) for r, g, b in self.px]
        for _ in range(110):
            cx, cy, rad = rng.span(0, SIZE), rng.span(0, SIZE), rng.span(3, 13)
            rust = rng.next() < 0.4
            for y in range(int(cy - rad), int(cy + rad) + 1):
                for x in range(int(cx - rad), int(cx + rad) + 1):
                    d = ((x - cx) ** 2 + (y - cy) ** 2) / (rad * rad)
                    if 0 <= x < SIZE and 0 <= y < SIZE and d <= 1.0:
                        i = y * SIZE + x
                        r, g, b = self.px[i]
                        k = (1.0 - d) * 0.8
                        tr, tg, tb = (120, 66, 38) if rust else (10, 10, 10)
                        self.px[i] = (int(r + (tr - r) * k), int(g + (tg - g) * k), int(b + (tb - b) * k))

    def tga(self, side=SIZE):
        """24-bit uncompressed, rows from the top; its top left corner only
        when side is smaller than the picture."""
        head = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, side, side, 24, 0x20)
        return head + b''.join(bytes((b, g, r)) for y in range(side) for r, g, b in self.px[y * SIZE:y * SIZE + side])


# Where each part's picture is: the same places in every car's texture.
SIDE = (0, 0, 256, 56)          # the body's long side
END = (0, 60, 64, 116)          # its end
ROOF = (68, 60, 256, 100)       # from above, front to the left
BOGIE = (0, 120, 96, 152)       # a wheel set from the side
DARK = (100, 120, 132, 152)     # underframe, couplers
EXTRA1 = (0, 156, 128, 220)     # per car
EXTRA2 = (132, 156, 256, 220)
EXTRA3 = (136, 104, 256, 152)
TRIM = (0, 224, 256, 256)

STEEL = (58, 58, 62)


def paint_common(p):
    p.fill((0, 0, SIZE, SIZE), STEEL, 6)
    p.fill(BOGIE, (44, 44, 48), 5)
    x0, y0, x1, y1 = BOGIE
    p.fill((x0, y0, x1, y0 + 9), (66, 66, 72), 5)          # the frame over the wheels
    for cx in (x0 + 24, x1 - 24):
        p.disc(cx, y1 - 12, 11, (30, 30, 33))
        p.disc(cx, y1 - 12, 8, (84, 84, 90))
        p.disc(cx, y1 - 12, 3, (40, 40, 44))
    p.fill(DARK, (40, 40, 44), 5)


def paint_boxcar(p):
    red = (138, 62, 44)
    p.fill(SIDE, red, 9)
    p.planks(SIDE, 8)
    door = (104, 6, 152, 56)
    p.fill(door, (120, 52, 38), 8)
    p.planks(door, 6, upright=False)
    p.frame(door, 0.5, 2)
    p.shade((0, 0, 256, 4), 0.6)
    p.fill((20, 22, 60, 34), (206, 196, 170), 6)           # a stencilled panel
    p.fill((196, 22, 236, 34), (206, 196, 170), 6)
    p.fill(END, red, 9)
    p.planks(END, 8)
    p.frame(END, 0.6, 2)
    p.fill(ROOF, (96, 92, 88), 7)
    p.planks(ROOF, 12)
    p.shade((ROOF[0], 78, ROOF[2], 82), 0.7)                # the ridge


def paint_flatcar(p):
    timber = (126, 98, 66)
    p.fill(ROOF, timber, 10)                                # the deck
    p.planks(ROOF, 6)
    p.fill(SIDE, (70, 66, 60), 6)                           # the side sill
    p.planks(SIDE, 32, by=0.6)
    p.fill(END, (70, 66, 60), 6)
    crate = (112, 118, 74)
    p.fill(EXTRA1, crate, 8)                                # a crate's side
    p.planks(EXTRA1, 10, upright=False)
    p.frame(EXTRA1, 0.6, 3)
    p.fill((44, 176, 84, 200), (206, 196, 150), 5)
    p.fill(EXTRA2, (150, 134, 98), 8)                       # a second, sand coloured
    p.planks(EXTRA2, 12)
    p.frame(EXTRA2, 0.6, 3)
    p.fill(EXTRA3, (74, 88, 78), 10)                        # a tarpaulin
    p.planks(EXTRA3, 16, by=0.82)
    p.planks(EXTRA3, 12, upright=False, by=0.86)
    p.fill(TRIM, (96, 102, 66), 7)                          # crate tops
    p.planks(TRIM, 9)


def paint_tanker(p):
    grey = (170, 172, 166)
    p.fill(SIDE, grey, 6)                                   # wraps round the tank
    for x in (62, 126, 190):
        p.shade((x, 0, x + 2, 56), 0.7)                     # the rings
    p.fill((0, 22, 256, 30), (36, 36, 40), 4)               # a black band
    p.fill((106, 6, 150, 20), (190, 46, 34), 5)             # a hazard panel
    p.frame((106, 6, 150, 20), 0.5, 1)
    p.shade((0, 44, 256, 56), 0.75)
    p.fill(END, grey, 6)                                    # the tank's end
    p.disc(32, 88, 26, (150, 152, 147))
    p.disc(32, 88, 20, grey)
    p.disc(32, 88, 4, (60, 60, 64))
    p.fill(ROOF, (60, 60, 64), 6)                           # the deck under the tank
    p.fill(EXTRA1, (120, 122, 118), 6)                      # the dome and the walkway
    p.frame(EXTRA1, 0.6, 3)
    p.fill(EXTRA2, (48, 48, 52), 5)                         # saddles
    p.planks(EXTRA2, 10)


def paint_engine(p):
    body = (38, 82, 92)
    stripe = (222, 178, 44)
    p.fill(SIDE, body, 7)                                   # the long hood's side
    p.fill((0, 40, 256, 47), stripe, 5)
    for x in range(16, 250, 22):                            # louvres
        p.fill((x, 8, x + 14, 30), (30, 62, 70), 4)
        p.planks((x, 8, x + 14, 30), 3, upright=False, by=0.7)
    p.fill(END, body, 7)                                    # an end of a hood
    p.fill((0, 100, 64, 106), stripe, 5)
    p.fill((20, 68, 44, 92), (30, 62, 70), 4)
    p.planks((20, 68, 44, 92), 3, upright=False, by=0.7)
    p.fill(ROOF, (46, 62, 68), 7)                           # the hood's top
    p.planks(ROOF, 24, by=0.75)
    cab = (40, 90, 100)
    glass = (22, 32, 46)
    p.fill(EXTRA1, cab, 7)                                  # the cab's side
    p.fill((0, 204, 128, 212), stripe, 5)
    p.fill((22, 164, 60, 188), glass, 3)
    p.fill((70, 164, 108, 188), glass, 3)
    p.frame((22, 164, 60, 188), 2.6, 1)
    p.frame((70, 164, 108, 188), 2.6, 1)
    p.fill(EXTRA2, cab, 7)                                  # the cab's front and back
    p.fill((132, 204, 256, 212), stripe, 5)
    p.fill((144, 162, 188, 184), glass, 3)
    p.fill((200, 162, 244, 184), glass, 3)
    p.frame((144, 162, 188, 184), 2.6, 1)
    p.frame((200, 162, 244, 184), 2.6, 1)
    p.fill(EXTRA3, (24, 24, 26), 4)                         # the nose: black and yellow
    x0, y0, x1, y1 = EXTRA3
    for x in range(x0, x1):
        for y in range(y0 + 26, y1):
            if ((x + y) // 10) % 2 == 0:
                p.px[y * SIZE + x] = stripe
    p.disc(x0 + 60, y0 + 12, 7, (250, 244, 200))            # the headlight
    p.fill(TRIM, (52, 54, 58), 6)                           # stacks, cab roof
    p.planks(TRIM, 16, by=0.8)


# --------------------------------------------------------------------------
# The mesh: triangles, each with its own corner points unless it is part of
# a rounded surface (smooth), whose corners are shared so the light runs
# evenly round it.
class Mesh:
    def __init__(self):
        self.tris = []      # ((p0, p1, p2), (uv0, uv1, uv2), smooth group or None)

    def quad(self, a, b, c, d, rect, smooth=None):
        """Four corners, anticlockwise seen from outside, a at the bottom
        left of the picture rectangle (x0, y0, x1, y1), in pixels."""
        x0, y0, x1, y1 = rect
        u0, v0, u1, v1 = (x0 + 0.5) / SIZE, (y0 + 0.5) / SIZE, (x1 - 0.5) / SIZE, (y1 - 0.5) / SIZE
        ua, ub, uc, ud = (u0, v1), (u1, v1), (u1, v0), (u0, v0)
        self.tris.append(((a, b, c), (ua, ub, uc), smooth))
        self.tris.append(((a, c, d), (ua, uc, ud), smooth))

    def tri(self, a, b, c, rect):
        x0, y0, x1, y1 = rect
        u0, v0, u1, v1 = (x0 + 0.5) / SIZE, (y0 + 0.5) / SIZE, (x1 - 0.5) / SIZE, (y1 - 0.5) / SIZE
        self.tris.append(((a, b, c), ((u0, v1), (u1, v1), ((u0 + u1) / 2, v0)), None))

    def box(self, x0, x1, y0, y1, z0, z1, side, end=None, top=None, bottom=False):
        end = end or side
        top = top or side
        self.quad((x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1), side)     # +x
        self.quad((x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1), side)     # -x
        self.quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), end)      # front
        self.quad((x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1), end)      # back
        self.quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), top)      # top
        if bottom:
            self.quad((x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0), top)

    def gable_roof(self, x, y0, y1, z0, z1, top, end):
        """Two slopes from the eaves (z0, at -x and x) to a ridge (z1)."""
        half = (top[0], top[1], top[2], (top[1] + top[3]) // 2)
        self.quad((x, y0, z0), (x, y1, z0), (0.0, y1, z1), (0.0, y0, z1), half)
        self.quad((-x, y1, z0), (-x, y0, z0), (0.0, y0, z1), (0.0, y1, z1), half)
        self.tri((-x, y0, z0), (x, y0, z0), (0.0, y0, z1), end)
        self.tri((x, y1, z0), (-x, y1, z0), (0.0, y1, z1), end)

    def cylinder(self, radius, y0, y1, z, sides, skin, cap, group):
        """Along y, its axis z above the ground."""
        ring = [(radius * math.cos(2 * math.pi * i / sides), radius * math.sin(2 * math.pi * i / sides))
                for i in range(sides)]
        x0, t0, x1, t1 = skin
        for i in range(sides):
            (ax, az), (bx, bz) = ring[i], ring[(i + 1) % sides]
            strip = (x0, t0 + (t1 - t0) * i // sides, x1, t0 + (t1 - t0) * (i + 1) // sides)
            self.quad((bx, y1, z + bz), (bx, y0, z + bz), (ax, y0, z + az), (ax, y1, z + az), strip, group)
        cx0, cy0, cx1, cy1 = cap
        mu, mv, ru, rv = (cx0 + cx1) / 2.0 / SIZE, (cy0 + cy1) / 2.0 / SIZE, (cx1 - cx0) / 2.0 / SIZE, (cy1 - cy0) / 2.0 / SIZE
        for i in range(sides):
            (ax, az), (bx, bz) = ring[i], ring[(i + 1) % sides]
            ua = (mu + ru * ax / radius * 0.95, mv - rv * az / radius * 0.95)
            ub = (mu + ru * bx / radius * 0.95, mv - rv * bz / radius * 0.95)
            self.tris.append((((0.0, y0, z), (ax, y0, z + az), (bx, y0, z + bz)), ((mu, mv), ua, ub), None))
            self.tris.append((((0.0, y1, z), (bx, y1, z + bz), (ax, y1, z + az)), ((mu, mv), ub, ua), None))

    def moved(self, fn):
        out = Mesh()
        out.tris = [(tuple(fn(p) for p in pts), uv, smooth) for pts, uv, smooth in self.tris]
        return out

    def size(self):
        pts = [p for t in self.tris for p in t[0]]
        return [(min(p[i] for p in pts), max(p[i] for p in pts)) for i in range(3)]


def running_gear(m):
    """What every car stands on: two wheel sets, the underframe and a
    coupler at each end."""
    for y in (-24.0, 24.0):
        m.box(-7.0, 7.0, y - 9.0, y + 9.0, 0.0, 4.6, BOGIE, DARK, DARK)
    m.box(-8.0, 8.0, -HALF_BODY, HALF_BODY, 4.6, DECK, DARK, DARK, ROOF)
    for y0, y1 in ((-HALF_COUPLED, -HALF_BODY), (HALF_BODY, HALF_COUPLED)):
        m.box(-1.3, 1.3, y0, y1, 3.4, 5.6, DARK)


def build_boxcar():
    m = Mesh()
    running_gear(m)
    m.box(-8.0, 8.0, -35.0, 35.0, DECK, 20.0, SIDE, END, ROOF)
    m.gable_roof(8.6, -35.6, 35.6, 20.0, 22.4, ROOF, END)
    return m


def build_flatcar():
    m = Mesh()
    running_gear(m)
    m.box(-8.0, 8.0, -HALF_BODY, HALF_BODY, DECK, 7.2, SIDE, END, ROOF)     # the deck
    for y in range(-30, 31, 12):                                             # stakes
        for x in (-8.0, 7.2):
            m.box(x, x + 0.8, y - 0.5, y + 0.5, 7.2, 10.4, DARK)
    m.box(-6.4, 6.4, -31.0, -13.0, 7.2, 17.6, EXTRA1, EXTRA1, TRIM)          # a tall crate
    m.box(-5.6, 5.6, -9.0, 9.0, 7.2, 14.0, EXTRA2, EXTRA2, TRIM)             # a lower one
    m.box(-6.8, 6.8, 13.0, 32.0, 7.2, 12.4, EXTRA3, EXTRA3, EXTRA3)          # a load under a tarpaulin
    m.gable_roof(6.8, 13.0, 32.0, 12.4, 15.2, EXTRA3, EXTRA3)
    return m


def build_tanker():
    m = Mesh()
    running_gear(m)
    for y in (-24.0, 24.0):                                                  # saddles
        m.box(-6.0, 6.0, y - 3.0, y + 3.0, DECK, 10.0, EXTRA2)
    m.cylinder(7.2, -33.0, 33.0, 14.4, 12, SIDE, END, 1)
    m.box(-2.6, 2.6, -4.0, 4.0, 20.6, 23.6, EXTRA1)                          # the dome
    m.box(-1.4, 1.4, -30.0, 30.0, 21.4, 21.9, EXTRA1)                        # the walkway
    return m


def build_engine():
    m = Mesh()
    running_gear(m)
    m.box(-6.4, 6.4, -35.0, -24.0, DECK, 14.4, EXTRA3, EXTRA3, TRIM)         # the nose
    m.box(-8.0, 8.0, -24.0, -8.0, DECK, 23.0, EXTRA1, EXTRA2, TRIM)          # the cab
    m.box(-6.4, 6.4, -8.0, 35.0, DECK, 19.6, SIDE, END, ROOF)                # the long hood
    for y in (4.0, 16.0):                                                    # stacks
        m.box(-2.0, 2.0, y, y + 4.0, 19.6, 22.4, TRIM)
    m.box(-4.4, 4.4, 24.0, 32.0, 19.6, 20.8, TRIM)                           # a fan housing
    # the plough: a wedge under the nose, its point at the coupler's face
    low, high = 0.8, 5.2
    tip, back = -41.0, -36.0
    m.quad((0.0, tip, low), (8.0, back, low), (8.0, back, high), (0.0, tip, high), EXTRA3)
    m.quad((-8.0, back, low), (0.0, tip, low), (0.0, tip, high), (-8.0, back, high), EXTRA3)
    m.tris.append((((0.0, tip, high), (8.0, back, high), (-8.0, back, high)),
                   ((0.6, 0.9), (0.62, 0.9), (0.61, 0.92)), None))
    return m


def wrecked(mesh, seed):
    """The car burnt out and settled: everything above the underframe is
    crushed by an amount that changes along the car, leans to one side and
    is knocked about; the whole car has dropped a little and tipped."""
    rng = Rng(seed)
    crush = [rng.span(0.34, 0.82) for _ in range(8)]        # along the car
    lean = rng.span(-0.34, 0.34)
    twist = rng.span(-0.05, 0.05)
    roll = rng.span(-0.09, 0.09)

    def knock(p, k):
        # the same for every corner at one place, so faces stay joined
        h = math.sin(p[0] * 12.9898 + p[1] * 78.233 + p[2] * 37.719 + k * 4.1) * 43758.5453
        return (h - math.floor(h)) - 0.5

    def move(p):
        x, y, z = p
        if z > DECK + 0.01:
            t = (y + HALF_BODY) / (2 * HALF_BODY) * (len(crush) - 1)
            i = max(0, min(len(crush) - 2, int(t)))
            c = crush[i] + (crush[i + 1] - crush[i]) * (t - i)
            up = z - DECK
            z = DECK + up * c + knock(p, 1) * 1.6
            x += lean * up + knock(p, 2) * 2.0 + twist * y * up / 14.0
            y += knock(p, 3) * 1.6
        z = max(0.0, z - 1.4)
        return (x * math.cos(roll) - z * math.sin(roll), y, max(0.0, x * math.sin(roll) + z * math.cos(roll)))

    return mesh.moved(move)


def shadow_of(mesh):
    """What casts the car's shadow: one box round the body, and one round
    whatever stands above its middle height at each third of its length."""
    (x0, x1), (y0, y1), (z0, z1) = mesh.size()
    m = Mesh()
    grey = (0, 0, 8, 8)
    m.box(max(x0, -8.0), min(x1, 8.0), y0, y1, 0.0, DECK + 1.0, grey, bottom=True)
    step = (y1 - y0) / 3.0
    for i in range(3):
        a, b = y0 + i * step, y0 + (i + 1) * step
        top = max([p[2] for t in mesh.tris for p in t[0] if a - 0.01 <= p[1] <= b + 0.01] or [0.0])
        if top > DECK + 1.5:
            m.box(max(x0, -8.0), min(x1, 8.0), max(a, -HALF_BODY), min(b, HALF_BODY), DECK + 1.0, top, grey)
    return m


# --------------------------------------------------------------------------
# 3ds Max ASCII export (.ase), as mclib/tgl.cpp and mclib/msl.cpp read it:
# one material with one bitmap, one mesh, and helper nodes for where smoke
# and hits go and where the car sees from.
def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _normal(a, b, c):
    u, v = _sub(b, a), _sub(c, a)
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    length = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1.0
    return (n[0] / length, n[1] / length, n[2] / length)


def _f(v):
    s = '%.4f' % v
    return '0.0000' if s == '-0.0000' else s


def _node_tm(name, pos):
    return ['\t*NODE_TM {', '\t\t*NODE_NAME "%s"' % name,
            '\t\t*INHERIT_POS 0 0 0', '\t\t*INHERIT_ROT 0 0 0', '\t\t*INHERIT_SCL 0 0 0',
            '\t\t*TM_ROW0 1.0000\t0.0000\t0.0000', '\t\t*TM_ROW1 0.0000\t1.0000\t0.0000',
            '\t\t*TM_ROW2 0.0000\t0.0000\t1.0000',
            '\t\t*TM_ROW3 %s\t%s\t%s' % tuple(_f(v) for v in pos),
            '\t\t*TM_POS %s\t%s\t%s' % tuple(_f(v) for v in pos),
            '\t\t*TM_ROTAXIS 0.0000\t0.0000\t0.0000', '\t\t*TM_ROTANGLE 0.0000',
            '\t\t*TM_SCALE 1.0000\t1.0000\t1.0000', '\t\t*TM_SCALEAXIS 0.0000\t0.0000\t0.0000',
            '\t\t*TM_SCALEAXISANG 0.0000', '\t}']


def ase(mesh, node, bitmap, helpers=()):
    verts, index, faces = [], {}, []
    for pts, uv, smooth in mesh.tris:
        flat = _normal(*pts)
        if abs(flat[0]) + abs(flat[1]) + abs(flat[2]) < 0.5:
            continue                                        # no area
        ids = []
        for p in pts:
            key = (smooth, tuple(round(c, 4) for c in p)) if smooth is not None else None
            if key is not None and key in index:
                ids.append(index[key])
                continue
            verts.append(p)
            ids.append(len(verts) - 1)
            if key is not None:
                index[key] = ids[-1]
        faces.append((ids, uv, flat, smooth))
    # a rounded surface's corner takes the mean of its faces' normals
    sums = {}
    for ids, _, flat, smooth in faces:
        if smooth is not None:
            for i in ids:
                s = sums.setdefault(i, [0.0, 0.0, 0.0])
                for k in range(3):
                    s[k] += flat[k]

    def corner_normal(i, flat):
        if i not in sums:
            return flat
        s = sums[i]
        length = math.sqrt(s[0] ** 2 + s[1] ** 2 + s[2] ** 2) or 1.0
        return (s[0] / length, s[1] / length, s[2] / length)

    out = ['*3DSMAX_ASCIIEXPORT\t200',
           '*COMMENT "scripts/make_train_models.py"',
           '*SCENE {', '\t*SCENE_FILENAME "%s"' % node, '\t*SCENE_FIRSTFRAME 0', '\t*SCENE_LASTFRAME 100',
           '\t*SCENE_FRAMESPEED 30', '\t*SCENE_TICKSPERFRAME 160', '}',
           '*MATERIAL_LIST {', '\t*MATERIAL_COUNT 1', '\t*MATERIAL 0 {',
           '\t\t*MATERIAL_NAME "%s"' % node, '\t\t*MATERIAL_CLASS "Standard"',
           '\t\t*MAP_DIFFUSE {', '\t\t\t*MAP_NAME "%s"' % node, '\t\t\t*MAP_CLASS "Bitmap"',
           '\t\t\t*BITMAP "%s"' % bitmap, '\t\t}', '\t}', '}',
           '*GEOMOBJECT {', '\t*NODE_NAME "%s"' % node]
    out += _node_tm(node, (0.0, 0.0, 0.0))
    out += ['\t*MESH {', '\t\t*TIMEVALUE 0', '\t\t*MESH_NUMVERTEX %d' % len(verts),
            '\t\t*MESH_NUMFACES %d' % len(faces), '\t\t*MESH_VERTEX_LIST {']
    out += ['\t\t\t*MESH_VERTEX %4d\t%s\t%s\t%s' % (i, _f(p[0]), _f(p[1]), _f(p[2])) for i, p in enumerate(verts)]
    out += ['\t\t}', '\t\t*MESH_FACE_LIST {']
    out += ['\t\t\t*MESH_FACE %4d:    A: %4d B: %4d C: %4d AB:    1 BC:    1 CA:    1\t *MESH_SMOOTHING \t*MESH_MTLID 0'
            % (i, f[0][0], f[0][1], f[0][2]) for i, f in enumerate(faces)]
    out += ['\t\t}', '\t\t*MESH_NUMTVERTEX %d' % (len(faces) * 3), '\t\t*MESH_TVERTLIST {']
    for i, f in enumerate(faces):       # the file's v runs up from the picture's bottom
        out += ['\t\t\t*MESH_TVERT %d\t%s\t%s\t0.0000' % (i * 3 + k, _f(u), _f(1.0 - v)) for k, (u, v) in enumerate(f[1])]
    out += ['\t\t}', '\t\t*MESH_NUMTVFACES %d' % len(faces), '\t\t*MESH_TFACELIST {']
    out += ['\t\t\t*MESH_TFACE %d\t%d\t%d\t%d' % (i, i * 3, i * 3 + 1, i * 3 + 2) for i in range(len(faces))]
    out += ['\t\t}', '\t\t*MESH_NORMALS {']
    for i, (ids, _, flat, _) in enumerate(faces):
        out.append('\t\t\t*MESH_FACENORMAL %d\t%s\t%s\t%s' % (i, _f(flat[0]), _f(flat[1]), _f(flat[2])))
        for v in ids:
            n = corner_normal(v, flat)
            out.append('\t\t\t\t*MESH_VERTEXNORMAL %d\t%s\t%s\t%s' % (v, _f(n[0]), _f(n[1]), _f(n[2])))
    out += ['\t\t}', '\t}', '\t*PROP_MOTIONBLUR 0', '\t*PROP_CASTSHADOW 1', '\t*PROP_RECVSHADOW 1',
            '\t*MATERIAL_REF 0', '}']
    for name, pos in helpers:
        out += ['*HELPEROBJECT {', '\t*NODE_NAME "%s"' % name, '\t*NODE_PARENT "%s"' % node,
                '\t*HELPER_CLASS "Dummy"']
        out += _node_tm(name, pos)
        out += ['}']
    return '\r\n'.join(out) + '\r\n', len(verts), len(faces)


# --------------------------------------------------------------------------
# The vehicle types. MechCommander 1's cars die at about 6 to 10 damage and
# its train rams for a fifth of the cars' tons (175 for eleven cars, 210 for
# thirteen), which makes a car about 80 tons.
CARS = [
    # name, number, build, paint, seed, armour, structure, tons, top of the body
    ('trainengine', 3900, build_engine, paint_engine, 11, 8, 2, 80.0, 20.0),
    ('trainboxcar', 3901, build_boxcar, paint_boxcar, 12, 6, 2, 80.0, 21.0),
    ('trainflatcar', 3902, build_flatcar, paint_flatcar, 13, 5, 2, 80.0, 12.0),
    ('traintanker', 3903, build_tanker, paint_tanker, 14, 6, 2, 80.0, 21.0),
]
VEHICLE_CLASS = 3       # GROUNDVEHICLE_TYPE, code/dobjtype.h
# What a car is called under the pointer (code/vehicle_name.h).
SHOWN = {'trainengine': 'Locomotive', 'trainboxcar': 'Boxcar', 'trainflatcar': 'Flat Car',
         'traintanker': 'Tank Car'}


def type_fit(name, armour, structure, tons):
    """The type in the stock vehicle format: no weapons, and the four
    components every stock vehicle carries. It has no DescIndex: the string
    tables have no name for a train car, so it gives its name in words
    (DisplayName, code/vehicle_name.h)."""
    out = ['FITini', '', '[ObjectClass]', 'l ObjectTypeNum = %d' % VEHICLE_CLASS, '',
           '[ObjectType]', 'st Name = "%s"' % name, 'st AppearanceName = "%s"' % name,
           'l ExplosionObject = 700', 'l DestroyedObject = 0', 'f ExtentRadius = 36.0', '',
           '[General]', 'uc Chassis = 0', 'b MineLayer = FALSE', 'b MineSweeper = FALSE',
           'l RefitPoints = 0', 'f ExplosionRadius = 0.0', 'f ExplosionDamage = 0.0',
           'f CurTonnage = %g' % tons, 'st DisplayName = "%s"' % SHOWN[name], 'c Status = 0', 'l BattleRating = 10', 'l IconIndex = 5', '',
           '[InternalStructure]'] + ['uc %s = %d' % (s, structure) for s in ('Front', 'Rear', 'Left', 'Right', 'Turret')]
    out += ['', '[VehicleDynamics]', 'f MaxAccel = 5.0', 'f MaxVelocity = 45.0', 'l MaxTurretYawRate = 150',
            'l MaxTurretYaw = 360', 'l MaxVehicleYawRate = 720']
    for s in ('Front', 'Left', 'Right', 'Rear', 'Turret'):
        out += ['', '[%s]' % s, 'uc CurInternalStructure = %d' % structure,
                'uc MaxArmorPoints = %d' % armour, 'uc CurArmorPoints = %d' % armour]
    out += ['', '[InventoryInfo]', 'uc NumOther = 4', 'uc NumWeapons = 0', 'uc NumAmmo = 0']
    for i, master in enumerate((1, 6, 35, 36)):     # engine, cockpit, life support, sensor
        out += ['', '[Item:%d]' % i, 'uc MasterID = %d' % master]
    return '\n'.join(out + ['', 'FITend', ''])


def appearance_ini(name):
    return '\n'.join(['FITini', '', '[TGLData]', 'st FileName = "%s"' % name, 'st ShadowName = "%sx"' % name, '',
                      '[TGLDamage]', 'st FileName = "%sdam"' % name, '', 'FITend', ''])


MOD_JSON = json.dumps(make_mod.mod_json(
    'trains', 'Train cars', '1', 'dependency', description=(
        "An engine, a boxcar, a flat car and a tanker for a mission's trains. "
        'Made by scripts/make_train_models.py.')), indent=2) + '\n'


def make():
    """Every file of the mod: {path: bytes}, and a line about each model."""
    files, notes = {'mod.json': MOD_JSON.encode()}, []
    table = ['FITini', '',
             '// Vehicle types this mod adds to whatever table the game or another mod',
             '// has (code/movobj.h). Written by scripts/make_train_models.py.']
    shadow = Picture(1)
    shadow.fill((0, 0, SIZE, SIZE), (90, 90, 90))
    files['data/tgl/128/traincarx.tga'] = shadow.tga(8)
    for name, number, build, paint, seed, armour, structure, tons, top in CARS:
        table += ['', '[%d]' % number, 'l ObjectTypeNum = %d' % VEHICLE_CLASS, 'st CSVname = "%s"' % name]
        mesh = build()
        picture = Picture(seed)
        paint_common(picture)
        paint(picture)
        # weapon_01 though a car has no weapon: line of sight is taken from a
        # mover's lowest weapon node, and a vehicle without one has its
        # geometry made again for every such check (Mover::getLOSPosition)
        helpers = (('HitNode', (0.0, 0.0, (DECK + top) / 2.0)), ('smoke_body', (0.0, 0.0, top)),
                   ('weapon_01', (0.0, 0.0, top - 2.0)))
        text, nverts, nfaces = ase(mesh, name, name + '.tga', helpers)
        files['data/tgl/%s.ase' % name] = text.encode()
        files['data/tgl/128/%s.tga' % name] = picture.tga()
        wreck = wrecked(mesh, seed)
        picture.scorch(seed + 100)
        wtext, _, wfaces = ase(wreck, name + 'dam', name + 'dam.tga')
        files['data/tgl/%sdam.ase' % name] = wtext.encode()
        files['data/tgl/128/%sdam.tga' % name] = picture.tga()
        files['data/tgl/%sx.ase' % name] = ase(shadow_of(mesh), name + 'x', 'traincarx.tga')[0].encode()
        files['data/tgl/%s.ini' % name] = appearance_ini(name).encode()
        files['data/objects/%s.fit' % name] = type_fit(name, armour, structure, tons).encode()
        (x0, x1), (y0, y1), (z0, z1) = mesh.size()
        notes.append('%s (type %d): %d triangles, %d vertices, %.1f wide, %.1f long, %.1f high; wreck %d triangles'
                     % (name, number, nfaces, nverts, x1 - x0, y1 - y0, z1 - z0, wfaces))
    files['data/objects/movobj_add.fit'] = '\n'.join(table + ['', 'FITend', '']).encode()
    return files, notes


def stale(files, out):
    """The files under out that are missing or not what make() gave."""
    wrong = []
    for rel, data in sorted(files.items()):
        try:
            with open(os.path.join(out, *rel.split('/')), 'rb') as f:
                if f.read() != data:
                    wrong.append(rel)
        except OSError:
            wrong.append(rel)
    return wrong


def main(argv=None):
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', default=os.path.join(here, '..', 'mods', 'trains'))
    ap.add_argument('--check', action='store_true')
    args = ap.parse_args(argv)
    files, notes = make()
    if args.check:
        wrong = stale(files, args.out)
        for rel in wrong:
            print('make_train_models: %s is not what this script makes' % rel, file=sys.stderr)
        return 1 if wrong else 0
    for rel, data in sorted(files.items()):
        path = os.path.join(args.out, *rel.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
    for note in notes:
        print('make_train_models: ' + note)
    print('make_train_models: %d files into %s (cars %g apart stand coupler to coupler)'
          % (len(files), os.path.normpath(args.out), SPACING))
    return 0


if __name__ == '__main__':
    sys.exit(main())
