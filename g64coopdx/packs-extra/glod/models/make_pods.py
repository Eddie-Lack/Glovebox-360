#!/usr/bin/env python3
"""Writes weemitt/src/game/g64podmodels.h: Glod's 24 pods, drawn from scratch.

Each pod has three meshes: its cockpit, its engine and its pilot. The game draws the engine twice, once on each side.
A pilot from the game, which the game reads from the player's ROM, has an empty mesh here. Each mesh is
made here from simple shapes: boxes, cylinders, cones, spheres and wedges, in Glod's own colors. Nothing comes from
any game. The light is baked into the vertices' colors: each face is lit from above, a little to the front and left.

Units are the game's world units. x is to the pod's right, y up and z forward. The cockpit's middle is at the pod's
place, which hovers 10 units over the ground. The engine's middle is at its own place. The header stores each
coordinate as a whole number in quarters of a unit.

The game loads at most 32 vertices at a time. Each mesh is cut into batches of at most 32 vertices, with each
triangle's corners in one batch.

Usage: make_pods.py (no arguments). It writes the header and prints each pod's counts.
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "..", "weemitt", "src", "game", "g64podmodels.h")
BATCH = 32
SCALE = 4  # quarters of a unit
LIGHT = (-0.4, 0.8, 0.45)


def norm(v):
    n = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return (v[0] / n, v[1] / n, v[2] / n) if n > 1e-9 else (0.0, 1.0, 0.0)


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


L = norm(LIGHT)


class Mesh:
    """Triangles with a color each. Each triangle faces away from the middle of the shape it came from."""

    def __init__(self):
        self.tris = []

    def tri(self, a, b, c, color, middle):
        n = cross(sub(b, a), sub(c, a))
        centroid = ((a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3, (a[2] + b[2] + c[2]) / 3)
        if dot(n, sub(centroid, middle)) < 0:
            b, c = c, b
        self.tris.append((a, b, c, color))

    def quad(self, a, b, c, d, color, middle):
        self.tri(a, b, c, color, middle)
        self.tri(a, c, d, color, middle)

    # The shapes. Each has a middle (x, y, z).

    def box(self, mid, size, color, top=1.0, front=1.0):
        """A box of size (sx, sy, sz). top scales the top face's width and depth; front scales the front face's
        height (a wedge when below 1: its top slopes down to the front)."""
        hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
        x, y, z = mid

        def corner(sx, sy, sz):
            w = top if sy > 0 else 1.0
            d = top if sy > 0 else 1.0
            yy = hy * sy
            if sy > 0 and sz > 0:
                yy = -hy + 2 * hy * front
            return (x + hx * sx * w, y + yy, z + hz * sz * d)

        c = {(sx, sy, sz): corner(sx, sy, sz) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)}
        faces = [
            ((-1, 1, -1), (-1, 1, 1), (1, 1, 1), (1, 1, -1)),
            ((-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)),
            ((-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)),
            ((-1, -1, -1), (-1, 1, -1), (1, 1, -1), (1, -1, -1)),
            ((1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)),
            ((-1, -1, -1), (-1, -1, 1), (-1, 1, 1), (-1, 1, -1)),
        ]
        for f in faces:
            self.quad(c[f[0]], c[f[1]], c[f[2]], c[f[3]], color, mid)

    def cyl(self, mid, axis, radius, length, color, sides=6, radius2=None, caps=True, cap_color=None):
        """A cylinder along axis 'x', 'y' or 'z'. radius2 is the far end's radius: a cone at 0, a frustum
        between. The far end is the one toward +axis."""
        r2 = radius if radius2 is None else radius2
        ring_a, ring_b = [], []
        for k in range(sides):
            t = 2 * math.pi * (k + 0.5) / sides
            u, v = math.cos(t), math.sin(t)
            ring_a.append(self._axis(mid, axis, -length / 2, u * radius, v * radius))
            ring_b.append(self._axis(mid, axis, length / 2, u * r2, v * r2))
        for k in range(sides):
            j = (k + 1) % sides
            if r2 > 0.01:
                self.quad(ring_a[k], ring_a[j], ring_b[j], ring_b[k], color, mid)
            else:
                self.tri(ring_a[k], ring_a[j], ring_b[k], color, mid)
        if caps:
            cc = cap_color or color
            a_mid = self._axis(mid, axis, -length / 2, 0, 0)
            b_mid = self._axis(mid, axis, length / 2, 0, 0)
            for k in range(sides):
                j = (k + 1) % sides
                self.tri(a_mid, ring_a[k], ring_a[j], cc, mid)
                if r2 > 0.01:
                    self.tri(b_mid, ring_b[j], ring_b[k], cc, mid)

    @staticmethod
    def _axis(mid, axis, along, u, v):
        x, y, z = mid
        if axis == "x":
            return (x + along, y + u, z + v)
        if axis == "y":
            return (x + u, y + along, z + v)
        return (x + u, y + v, z + along)

    def sphere(self, mid, radius, color, rings=3, segs=6, squash=(1.0, 1.0, 1.0), half=False):
        """A sphere of rings bands and segs sides, squashed along each axis. half keeps its top half: a dome."""
        x, y, z = mid
        lo = 0 if not half else rings

        def point(i, k):
            a = math.pi * i / (rings * (1 if half else 1)) / (2 if half else 1)
            if half:
                a = math.pi / 2 * i / rings
                py = math.cos(a)
            else:
                py = math.cos(a)
            pr = math.sin(a)
            t = 2 * math.pi * k / segs
            return (x + radius * squash[0] * pr * math.cos(t), y + radius * squash[1] * py,
                    z + radius * squash[2] * pr * math.sin(t))

        del lo
        for i in range(rings):
            for k in range(segs):
                a, b = point(i, k), point(i, k + 1)
                c, d = point(i + 1, k + 1), point(i + 1, k)
                if i == 0:
                    self.tri(a, c, d, color, mid)
                else:
                    self.quad(a, b, c, d, color, mid)
        if half:
            base = [point(rings, k) for k in range(segs)]
            for k in range(segs):
                self.tri((x, y, z), base[(k + 1) % segs], base[k], color, (x, y + radius, z))

    def spike(self, base, tip, radius, color, sides=4):
        """A cone from a ring of radius round base to the point tip, in any direction."""
        d = norm(sub(tip, base))
        u = norm(cross(d, (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0)))
        v = cross(d, u)
        ring = []
        for k in range(sides):
            t = 2 * math.pi * (k + 0.5) / sides
            ring.append(tuple(base[i] + radius * (math.cos(t) * u[i] + math.sin(t) * v[i]) for i in range(3)))
        mid = tuple((base[i] + tip[i]) / 2 for i in range(3))
        for k in range(sides):
            self.tri(ring[k], ring[(k + 1) % sides], tip, color, mid)
            self.tri(base, ring[(k + 1) % sides], ring[k], color, mid)

    def bar(self, a, b, width, color):
        """A square bar of the given width from a to b, in any direction."""
        d = norm(sub(b, a))
        u = norm(cross(d, (0, 0, 1) if abs(d[2]) < 0.9 else (1, 0, 0)))
        v = cross(d, u)
        h = width / 2
        corners = []
        for p in (a, b):
            for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                corners.append(tuple(p[i] + h * (su * u[i] + sv * v[i]) for i in range(3)))
        mid = tuple((a[i] + b[i]) / 2 for i in range(3))
        for k in range(4):
            j = (k + 1) % 4
            self.quad(corners[k], corners[j], corners[4 + j], corners[4 + k], color, mid)
        self.quad(corners[0], corners[1], corners[2], corners[3], color, mid)
        self.quad(corners[4], corners[5], corners[6], corners[7], color, mid)


def shade(color, n):
    s = 0.5 + 0.5 * max(0.0, dot(n, L))
    return tuple(max(0, min(255, int(round(ch * s)))) for ch in color)


def batches(mesh):
    """The mesh as batches of at most BATCH vertices: each a list of vertices and a list of triangles."""
    out, verts, index, tris = [], [], {}, []
    for a, b, c, color in mesh.tris:
        n = norm(cross(sub(b, a), sub(c, a)))
        col = shade(color, n)
        keys = [(round(p[0] * SCALE), round(p[1] * SCALE), round(p[2] * SCALE)) + col for p in (a, b, c)]
        new = [k for k in dict.fromkeys(keys) if k not in index]
        if len(verts) + len(new) > BATCH:
            out.append((verts, tris))
            verts, index, tris = [], {}, []
            new = list(dict.fromkeys(keys))
        for k in new:
            index[k] = len(verts)
            verts.append(k)
        tris.append(tuple(index[k] for k in keys))
    if tris:
        out.append((verts, tris))
    return out


# ---- Colors

WHITE = (240, 240, 232)
RED = (216, 48, 48)
BLUE = (48, 96, 216)
GREEN = (48, 176, 64)
YELLOW = (232, 192, 32)
ORANGE = (240, 128, 32)
PURPLE = (176, 64, 192)
CYAN = (48, 192, 192)
GRAY = (128, 128, 136)
DARK = (48, 48, 52)
BLACK = (24, 24, 28)
BROWN = (138, 90, 48)
TAN = (200, 160, 110)
PINK = (240, 140, 170)
GOLD = (230, 180, 40)
SILVER = (196, 198, 206)
GLASS = (150, 210, 240)
CORAL = (240, 110, 90)
BONE = (230, 220, 190)
STONE = (150, 140, 130)
NAVY = (40, 50, 110)
LIME = (150, 220, 60)
WOOL = (200, 60, 60)


# ---- Engines: each faces +z, about 12 wide and 36 long, with its exhaust at -z.

def engine_basic(m, body, trim):
    m.cyl((0, 0, 0), "z", 6, 30, body, sides=8)
    m.cyl((0, 0, 17), "z", 6, 5, trim, sides=8, radius2=3)
    m.cyl((0, 0, -16), "z", 4, 4, DARK, sides=8)
    m.box((0, 6, -4), (2, 5, 12), trim, top=0.7)


def engine_bowl(m, body, trim):
    m.sphere((0, 0, 6), 7, body, squash=(1, 1, 1.6))
    m.cyl((0, 0, -12), "z", 5, 10, trim, sides=6, radius2=6)


def engine_claw(m, body, trim):
    m.box((0, 0, 0), (10, 9, 26), body, top=0.8)
    m.box((-3, 0, 17), (4, 6, 10), trim, front=0.4)
    m.box((3, 0, 17), (4, 6, 10), trim, front=0.4)
    m.cyl((0, 0, -15), "z", 4, 4, DARK)


def engine_tin_duck(m, body, trim):
    m.box((0, 0, 0), (9, 9, 22), body)
    m.sphere((0, 8, 8), 4, body)
    m.box((0, 7, 14), (3, 2, 5), ORANGE)
    m.cyl((0, 0, -13), "z", 4, 4, trim)


def engine_cannon(m, body, trim):
    m.cyl((0, 0, 0), "z", 6, 32, body, sides=8, radius2=5)
    m.cyl((0, 0, 17), "z", 6.5, 3, trim, sides=8)
    m.cyl((0, -6, -4), "x", 4, 12, BROWN, sides=6)


def engine_sail(m, body, trim):
    m.cyl((0, 0, 0), "z", 5, 28, body, sides=6)
    m.box((0, 9, -2), (1, 12, 14), trim, top=0.5)
    m.cyl((0, 0, 15), "z", 5, 4, trim, radius2=1)


def engine_bone(m, body, trim):
    m.cyl((0, 0, 0), "z", 4, 28, body, sides=6)
    m.sphere((0, 0, 15), 6, body, rings=2)
    m.sphere((0, 0, -15), 6, body, rings=2)
    m.box((0, 0, 0), (12, 2, 4), trim)


def engine_stone(m, body, trim):
    m.sphere((0, 0, 4), 8, body, rings=3, segs=7)
    m.cyl((0, 0, -10), "z", 4, 8, trim, sides=6)


def engine_candle(m, body, trim):
    m.cyl((0, 0, -2), "z", 5, 28, body, sides=6)
    m.cyl((0, 0, 14), "z", 1, 4, DARK, sides=4)
    m.sphere((0, 0, 18), 2.5, YELLOW, rings=2, segs=4)
    m.box((0, -5, -2), (12, 2, 8), trim)


def engine_broom(m, body, trim):
    m.cyl((0, 0, 4), "z", 1.5, 30, BROWN, sides=4)
    m.cyl((0, 0, -12), "z", 7, 12, trim, sides=6, radius2=2)
    m.box((0, 0, 8), (8, 8, 8), body)


def engine_dish(m, body, trim):
    m.cyl((0, 0, 0), "z", 5, 24, body, sides=8)
    m.cyl((0, 0, 14), "z", 3, 4, trim, sides=8, radius2=9, caps=True)
    m.cyl((0, 0, -14), "z", 3, 4, DARK, sides=6)


def engine_coil(m, body, trim):
    m.cyl((0, 0, 0), "z", 5, 30, body, sides=6)
    for z in (-8, 0, 8):
        m.cyl((0, 0, z), "z", 6.5, 2.5, trim, sides=6)


def engine_needle(m, body, trim):
    m.cyl((0, 0, 0), "z", 3, 30, body, sides=6)
    m.cyl((0, 0, 19), "z", 3, 8, body, sides=6, radius2=0)
    m.box((0, 0, -12), (6, 2, 6), trim)


def engine_bobbin(m, body, trim):
    m.cyl((0, 0, 0), "z", 5, 22, trim, sides=8)
    m.cyl((0, 0, 12), "z", 8, 3, body, sides=8)
    m.cyl((0, 0, -12), "z", 8, 3, body, sides=8)


def engine_button(m, body, trim):
    m.cyl((0, 0, 0), "z", 7, 10, body, sides=8)
    m.cyl((0, 0, -12), "z", 4, 14, trim, sides=6)


def engine_wool(m, body, trim):
    m.sphere((0, 0, 2), 7, body, rings=3, segs=6, squash=(1, 1, 1.8))
    m.cyl((0, 0, -15), "z", 4, 4, trim)


def engine_yarn(m, body, trim):
    m.sphere((0, 0, 4), 8, body, rings=3, segs=6)
    m.cyl((0, 0, -9), "z", 1.5, 10, trim, sides=4)


def engine_shoe(m, body, trim):
    m.box((0, -2, 2), (10, 7, 28), body, front=0.6)
    m.box((0, -6, 2), (11, 2, 30), trim)
    m.cyl((0, 2, -13), "z", 3, 4, DARK)


def engine_card(m, body, trim):
    m.box((0, 0, 0), (2, 16, 24), body)
    m.cyl((0, 0, 0), "z", 4, 30, trim, sides=6)


def engine_rod(m, body, trim):
    m.cyl((0, 0, 0), "z", 5, 28, body, sides=6)
    m.cyl((0, 8, 6), "y", 1, 14, trim, sides=4)
    m.sphere((0, 15, 6), 2, YELLOW, rings=2, segs=4)


def engine_spike(m, body, trim):
    m.cyl((0, 0, 0), "z", 6, 28, body, sides=6)
    m.cyl((0, 0, 18), "z", 6, 8, trim, sides=6, radius2=0)
    m.cyl((0, 7, 0), "y", 2, 6, trim, sides=4, radius2=0)
    m.cyl((0, -7, 0), "y", 2, 6, trim, sides=4, radius2=0)


def engine_star(m, body, trim):
    m.cyl((0, 0, 0), "z", 5, 26, body, sides=5)
    m.cyl((0, 0, 15), "z", 7, 4, trim, sides=5, radius2=3)


def engine_plain(m, body, trim):
    m.box((0, 0, 0), (10, 10, 30), body, top=0.85)
    m.cyl((0, 0, -16), "z", 4, 3, trim)


# ---- Cockpits: about 20 wide, 14 high and 30 long, facing +z.

def seat(m, color, z=-2):
    m.box((0, 2, z), (10, 3, 10), color)


def cockpit_palm(m):
    m.box((0, -1, 0), (18, 7, 28), WHITE, top=0.9)
    for x in (-6, -2, 2, 6):
        m.box((x, 2, 13), (3, 5, 8), WHITE, front=0.6)
    m.box((10, 1, 2), (4, 5, 10), WHITE)
    seat(m, RED)


def cockpit_bowl(m):
    m.sphere((0, 1, 0), 10, GLASS, rings=3, segs=8, squash=(1, 0.8, 1.3))
    m.box((0, -6, 0), (14, 3, 20), CORAL)
    m.sphere((0, -1, 0), 3, ORANGE, rings=2, segs=6)


def cockpit_crab(m):
    m.sphere((0, 0, 0), 11, CORAL, rings=3, segs=8, squash=(1.2, 0.6, 1))
    m.cyl((-4, 6, 6), "y", 1, 6, CORAL, sides=4)
    m.cyl((4, 6, 6), "y", 1, 6, CORAL, sides=4)
    m.sphere((-4, 10, 6), 1.8, BLACK, rings=2, segs=4)
    m.sphere((4, 10, 6), 1.8, BLACK, rings=2, segs=4)


def cockpit_tent(m):
    m.box((0, -3, 0), (18, 6, 26), RED)
    m.cyl((0, 6, 0), "y", 10, 10, WHITE, sides=6, radius2=0)
    m.cyl((0, 13, 0), "y", 0.6, 4, DARK, sides=4)
    m.box((0, 16, 1), (0.6, 2, 3), YELLOW)


def cockpit_gallery(m):
    m.box((0, -1, 0), (18, 8, 26), YELLOW)
    m.box((0, 4, 9), (18, 3, 4), RED)
    m.sphere((0, 7, 0), 3, WHITE, rings=2, segs=6)


def cockpit_barrel(m):
    m.cyl((0, 0, 0), "z", 9, 26, BROWN, sides=8)
    for z in (-8, 8):
        m.cyl((0, 0, z), "z", 9.5, 2, DARK, sides=8)
    m.box((0, 7, -2), (10, 3, 10), TAN)


def cockpit_basket(m):
    m.cyl((0, -1, 0), "y", 10, 10, TAN, sides=8, radius2=8)
    m.cyl((0, 10, -4), "y", 1, 20, BROWN, sides=4)
    m.box((0, 14, -1), (1, 10, 8), WHITE, top=0.6)


def cockpit_fossil(m):
    m.box((0, -1, 0), (16, 8, 28), BONE, top=0.8, front=0.5)
    for z in (-8, -2, 4):
        m.box((0, 4, z), (18, 2, 2), BONE)
    m.sphere((0, 1, 14), 4, BONE, rings=2, segs=6)


def cockpit_stone(m):
    m.box((0, -1, 0), (18, 8, 26), STONE, top=0.85)
    m.cyl((0, -4, 10), "x", 4, 20, STONE, sides=6)
    m.cyl((0, -4, -10), "x", 4, 20, STONE, sides=6)


def cockpit_lantern(m):
    m.cyl((0, 1, 0), "y", 8, 12, YELLOW, sides=6)
    m.cyl((0, 9, 0), "y", 8, 4, DARK, sides=6, radius2=3)
    m.box((0, -6, 0), (16, 2, 24), DARK)
    m.cyl((0, 13, 0), "y", 1, 4, DARK, sides=4)


def cockpit_cauldron(m):
    m.sphere((0, 0, 0), 10, DARK, rings=3, segs=8, squash=(1, 0.8, 1))
    m.cyl((0, 7, 0), "y", 8, 2, LIME, sides=8)
    m.cyl((0, 9, 0), "y", 9.5, 2, BLACK, sides=8)


def cockpit_saucer(m):
    m.cyl((0, -1, 0), "y", 13, 3, GRAY, sides=8, radius2=8)
    m.sphere((0, 2, 0), 7, GLASS, rings=2, segs=8, half=True)
    m.cyl((0, -4, 0), "y", 6, 3, GRAY, sides=8)


def cockpit_can(m):
    m.cyl((0, 0, 0), "z", 9, 26, GRAY, sides=8)
    for z in (-11, 11):
        m.cyl((0, 0, z), "z", 9.6, 2, DARK, sides=8)
    m.box((0, 8, -2), (10, 3, 10), CYAN)


def cockpit_thimble(m):
    m.cyl((0, 0, 0), "y", 10, 16, GRAY, sides=8, radius2=8)
    m.sphere((0, 8, 0), 8, GRAY, rings=2, segs=8, half=True)
    m.box((0, -7, 0), (18, 2, 22), PINK)


def cockpit_spool(m):
    m.cyl((0, 0, 0), "x", 6, 16, RED, sides=8)
    m.cyl((-9, 0, 0), "x", 10, 2, TAN, sides=8)
    m.cyl((9, 0, 0), "x", 10, 2, TAN, sides=8)


def cockpit_button(m):
    m.cyl((0, -2, 0), "y", 13, 4, NAVY, sides=8)
    for x, z in ((-3, -3), (3, -3), (-3, 3), (3, 3)):
        m.cyl((x, 0.5, z), "y", 1.2, 1, BLACK, sides=4)


def cockpit_mitten(m):
    m.box((0, 0, -2), (16, 10, 22), WOOL, top=0.85)
    m.box((10, 0, 4), (5, 8, 8), WOOL)
    m.box((0, -4, -13), (17, 4, 4), WHITE)


def cockpit_yarn(m):
    m.sphere((0, 1, 0), 10, PURPLE, rings=3, segs=8)
    m.cyl((0, 1, 0), "x", 10.5, 2, PINK, sides=8)
    m.cyl((0, 1, 0), "z", 10.5, 2, PINK, sides=8)


def cockpit_sock(m):
    m.box((0, 0, 4), (14, 9, 20), GREEN)
    m.box((0, 8, -8), (13, 18, 10), GREEN)
    m.box((0, 0, 14), (14, 9, 4), WHITE)


def cockpit_garib(m):
    m.cyl((0, 0, 0), "y", 11, 6, GOLD, sides=5)
    m.cyl((0, 4, 0), "y", 6, 4, YELLOW, sides=5, radius2=2)


def cockpit_monster(m):
    m.box((0, 0, 0), (18, 10, 26), GREEN, top=0.9)
    m.cyl((-7, 6, 4), "x", 1.5, 6, GRAY, sides=4)
    m.cyl((7, 6, 4), "x", 1.5, 6, GRAY, sides=4)
    m.box((0, 6, -4), (12, 2, 12), DARK)


def cockpit_fist(m):
    m.box((0, 0, 0), (18, 10, 26), BLACK, top=0.85)
    for x in (-6, -2, 2, 6):
        m.box((x, 4, 12), (3.5, 5, 5), BLACK)
    m.cyl((0, 7, -4), "y", 2, 6, RED, sides=4, radius2=0)


def cockpit_ball(m):
    m.sphere((0, 2, 0), 11, RED, rings=4, segs=8)
    m.cyl((0, 2, 0), "y", 11.2, 2, WHITE, sides=8)


def cockpit_book(m):
    m.box((0, -2, 0), (20, 6, 26), NAVY)
    m.box((0, 1.5, 0), (18, 1.5, 24), WHITE)
    m.cyl((0, 6, 0), "y", 3, 6, GOLD, sides=5, radius2=0)


# ---- Pilots drawn from scratch: about 8 wide and 10 high, sitting on the seat (y 0 is the seat's top), facing +z.
# The game's own characters are read from the player's ROM instead.

def eyes(m, y, z, spread=1.6, size=1.4):
    for x in (-spread, spread):
        m.box((x, y, z), (size, size * 1.2, 0.6), WHITE)
        m.box((x, y - 0.1, z + 0.4), (size * 0.55, size * 0.7, 0.4), BLACK)


def pilot_thimble(m):
    m.cyl((0, 4, 0), "y", 3.6, 8, SILVER, sides=8, radius2=3.0)
    for y in (6.5, 4.5):
        for k in range(6):
            t = 2 * math.pi * k / 6
            m.box((3.4 * math.sin(t), y, 3.4 * math.cos(t)), (0.7, 0.7, 0.7), GRAY)
    eyes(m, 5.5, 3.5)


def pilot_spool(m):
    m.cyl((0, 0.8, 0), "y", 4.2, 1.6, TAN, sides=8)
    m.cyl((0, 4.5, 0), "y", 3.0, 6, BLUE, sides=8)
    m.cyl((0, 8.2, 0), "y", 4.2, 1.6, TAN, sides=8)
    eyes(m, 5, 3.0)


def pilot_button(m):
    m.cyl((0, 5, 0), "z", 5, 2, NAVY, sides=10)
    m.cyl((0, 5, 0.9), "z", 3.8, 0.6, GRAY, sides=10)
    for x, y in ((-1.4, 6.4), (1.4, 6.4), (-1.4, 3.6), (1.4, 3.6)):
        m.box((x, y, 1.3), (1.2, 1.2, 0.5), WHITE if y > 5 else BLACK)
    for x in (-1.4, 1.4):
        m.box((x, 6.3, 1.6), (0.6, 0.7, 0.3), BLACK)


def pilot_mitten(m):
    m.box((0, 1.2, 0), (7, 2.4, 4.6), WHITE)
    m.box((0, 5.5, 0), (6.4, 6.5, 4), WOOL, top=0.85)
    m.sphere((0, 8.8, 0), 3.2, WOOL, rings=2, segs=8, squash=(1, 0.6, 0.62), half=True)
    m.box((4, 5, 0), (2.2, 3.6, 2.6), WOOL, top=0.7)
    eyes(m, 6.5, 2.1)


def pilot_yarn(m):
    m.sphere((0, 4.6, 0), 4.6, PINK, rings=4, segs=8)
    for a in (-0.5, 0.0, 0.5):
        m.bar((-4.4, 4.6 + 4 * a - 1, -1), (4.4, 4.6 + 4 * a + 1, -1), 0.8, PURPLE)
    m.bar((3.0, 2.0, 2.0), (6.0, 0.6, 5.0), 0.7, PURPLE)
    eyes(m, 5.6, 4.2)


def pilot_sock(m):
    m.box((0, 5.5, -0.5), (5, 9, 4), WHITE)
    m.box((0, 1.5, 2.2), (5, 3, 5.4), WHITE)
    for y in (8.4, 6.6):
        m.box((0, y, -0.5), (5.3, 1, 4.3), RED)
    m.box((0, 1.5, 4.6), (5.3, 3.3, 0.8), RED)
    eyes(m, 7.5, 1.6, spread=1.3)


def pilot_star(m):
    mid = (0, 5, 0)
    m.sphere(mid, 2.6, GOLD, rings=3, segs=8)
    for k in range(5):
        t = 2 * math.pi * k / 5
        tip = (5.2 * math.sin(t), 5 + 5.2 * math.cos(t), 0)
        m.spike(mid, tip, 1.8, GOLD)
    eyes(m, 5.6, 2.3, spread=1.1, size=1.1)


def pilot_spark(m):
    m.box((0, 3, 0), (5, 6, 4), GRAY)
    m.sphere((0, 7.4, 0), 2.6, DARK, rings=3, segs=8)
    for x in (-1.6, 1.6):
        m.bar((x, 9, 0), (x * 1.8, 12, 0), 0.5, GRAY)
        m.sphere((x * 1.8, 12.2, 0), 0.9, YELLOW, rings=2, segs=6)
    eyes(m, 7.6, 2.3, spread=1.0, size=1.0)


def pilot_stitch(m):
    m.box((0, 3.5, 0), (6, 7, 4), BLACK, top=0.85)
    m.sphere((0, 8.4, 0), 2.6, BLACK, rings=3, segs=8)
    m.bar((-2, 1.5, 2.1), (2, 5.5, 2.1), 0.7, RED)
    m.bar((2, 1.5, 2.1), (-2, 5.5, 2.1), 0.7, RED)
    for x in (-1.0, 1.0):
        m.box((x, 8.6, 2.4), (0.9, 0.9, 0.4), RED)


def pilot_wizard(m):
    m.cyl((0, 3.5, 0), "y", 4, 7, PURPLE, sides=8, radius2=2.4)
    m.sphere((0, 8.2, 0), 2.2, TAN, rings=3, segs=8)
    m.box((0, 7, 1.8), (2.6, 2.4, 1), WHITE, front=0.4)
    m.cyl((0, 10, 0), "y", 3.6, 0.6, NAVY, sides=8)
    m.cyl((0, 12.5, 0), "y", 2.4, 5, NAVY, sides=8, radius2=0)
    m.box((0, 10.8, 1.6), (1, 1, 0.4), GOLD)
    for x in (-0.8, 0.8):
        m.box((x, 8.6, 2.1), (0.6, 0.7, 0.3), BLACK)


# ---- The pods, in the roster's order: cockpit, engine, the engine's body and trim colors, and the pilot (None for one
# from the game).

PODS = [
    ("Palm Rocket", cockpit_palm, engine_basic, RED, WHITE, None),
    ("Bubbler", cockpit_bowl, engine_bowl, CORAL, GLASS, None),
    ("Clawbarge", cockpit_crab, engine_claw, CORAL, RED, None),
    ("Big Top", cockpit_tent, engine_basic, YELLOW, RED, None),
    ("Shooting Gallery", cockpit_gallery, engine_tin_duck, GRAY, YELLOW, None),
    ("Plank Runner", cockpit_barrel, engine_cannon, DARK, GOLD, None),
    ("Crow's Nest", cockpit_basket, engine_sail, BROWN, WHITE, None),
    ("Fossil Fury", cockpit_fossil, engine_bone, BONE, BROWN, None),
    ("Stone Roller", cockpit_stone, engine_stone, STONE, DARK, None),
    ("Lantern", cockpit_lantern, engine_candle, WHITE, DARK, None),
    ("Cauldron", cockpit_cauldron, engine_broom, PURPLE, YELLOW, None),
    ("Saucer Sled", cockpit_saucer, engine_dish, GRAY, CYAN, None),
    ("Tin Can", cockpit_can, engine_coil, GRAY, ORANGE, None),
    ("Sewing Kit", cockpit_thimble, engine_needle, GRAY, PINK, pilot_thimble),
    ("Bobbin", cockpit_spool, engine_bobbin, TAN, BLUE, pilot_spool),
    ("Four Holes", cockpit_button, engine_button, NAVY, GRAY, pilot_button),
    ("Snowdrift", cockpit_mitten, engine_wool, WOOL, WHITE, pilot_mitten),
    ("Tangle", cockpit_yarn, engine_yarn, PINK, PURPLE, pilot_yarn),
    ("Heel Toe", cockpit_sock, engine_shoe, BROWN, BLACK, pilot_sock),
    ("Star Card", cockpit_garib, engine_card, WHITE, GOLD, pilot_star),
    ("Spark Coil", cockpit_monster, engine_rod, DARK, GRAY, pilot_spark),
    ("Fist", cockpit_fist, engine_spike, BLACK, RED, pilot_stitch),
    ("Bounce", cockpit_ball, engine_plain, WHITE, RED, None),
    ("Spellbook", cockpit_book, engine_star, NAVY, GOLD, pilot_wizard),
]


def main():
    verts, tris, batch_rows, mesh_rows = [], [], [], []
    report = []
    for name, cockpit, engine, body, trim, pilot in PODS:
        counts = []
        for part in (0, 1, 2):
            m = Mesh()
            if part == 0:
                cockpit(m)
            elif part == 1:
                engine(m, body, trim)
            elif pilot is not None:
                pilot(m)
            first = len(batch_rows)
            for bv, bt in batches(m):
                batch_rows.append((len(verts), len(bv), len(tris), len(bt)))
                verts.extend(bv)
                tris.extend(bt)
            mesh_rows.append((first, len(batch_rows) - first))
            counts.append(len(m.tris))
        report.append("%s: %d, %d and %d triangles" % (name, counts[0], counts[1], counts[2]))
    lines = [
        "/* g64coopdx: Glod's pods, written by packs-extra/glod/models/make_pods.py. Do not edit: change the script and run",
        "   it again. Each pod has a cockpit, an engine and a pilot mesh (G64PodMesh), each in batches of at most",
        "   %d vertices. A vertex is x, y, z in quarters of a unit, then its color. */" % BATCH,
        "#ifndef G64PODMODELS_H",
        "#define G64PODMODELS_H",
        "",
        "#define G64_POD_MODELS %d" % len(PODS),
        "#define G64_POD_MODEL_VERTS %d" % len(verts),
        "#define G64_POD_MODEL_SCALE %d" % SCALE,
        "",
        "typedef struct {",
        "    s16 first, count;      /* the batches */",
        "} G64PodMesh;",
        "",
        "typedef struct {",
        "    s16 vert, verts, tri, tris;",
        "} G64PodBatch;",
        "",
        "/* Each pod's cockpit, its engine, then its pilot (empty for a pilot from the game). */",
        "static const G64PodMesh g64PodMeshes[G64_POD_MODELS * 3] = {",
    ]
    lines += ["    {%d, %d}," % r for r in mesh_rows]
    lines += ["};", "", "static const G64PodBatch g64PodBatches[%d] = {" % len(batch_rows)]
    lines += ["    {%d, %d, %d, %d}," % r for r in batch_rows]
    lines += ["};", "", "static const s16 g64PodVerts[G64_POD_MODEL_VERTS][6] = {"]
    row = []
    for v in verts:
        row.append("{%d, %d, %d, %d, %d, %d}" % v)
        if len(row) == 4:
            lines.append("    " + ", ".join(row) + ",")
            row = []
    if row:
        lines.append("    " + ", ".join(row) + ",")
    lines += ["};", "", "static const u8 g64PodTris[%d][3] = {" % len(tris)]
    row = []
    for t in tris:
        row.append("{%d, %d, %d}" % t)
        if len(row) == 8:
            lines.append("    " + ", ".join(row) + ",")
            row = []
    if row:
        lines.append("    " + ", ".join(row) + ",")
    lines += ["};", "", "#endif", ""]
    with open(OUT, "w") as f:
        f.write("\n".join(lines))
    print("\n".join(report))
    print("%d vertices, %d triangles, %d batches" % (len(verts), len(tris), len(batch_rows)))


if __name__ == "__main__":
    main()
