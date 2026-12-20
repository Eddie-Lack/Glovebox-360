#!/usr/bin/env python3
"""Writes weemitt/src/game/g64podmodels.h: Glod's 24 pods and the shapes of their effects, drawn from scratch.

Each pod has three meshes: its cockpit, its engine and its pilot. The game draws the engine twice, once on each side.
A pilot from the game, which the game reads from the player's ROM, has an empty mesh here. Each mesh is
made here from simple shapes: boxes, cylinders, cones, spheres, bars and plates, in Glod's own colors. Nothing comes
from any game.

The light is baked into the vertices' colors. A round shape's vertices are lit along the shape's own normals, which
gives it a smooth turn. A flat shape's faces are lit one by one. The light has a key from above, front and left, a
fill from behind, a sky and ground share, and a highlight for the glossy colors (GLOSS). A mesh is darker at its
bottom. The colors in GLOW are drawn as they are: they are lamps.

After the pods comes one more set of three meshes, the effects' shapes: a flame, a puff and a ground shadow.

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
FILL = (0.5, 0.1, -0.85)
EYE = (0.0, 0.45, -0.9)  # the camera sits behind and above the pod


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
L2 = norm(FILL)
HALF = norm(tuple(L[i] + norm(EYE)[i] for i in range(3)))


class Mesh:
    """Triangles with a color each, and a normal at each corner (None for the face's own). Each triangle faces away
    from the middle of the shape it came from."""

    def __init__(self):
        self.tris = []

    def tri(self, a, b, c, color, middle, normals=None):
        n = cross(sub(b, a), sub(c, a))
        centroid = ((a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3, (a[2] + b[2] + c[2]) / 3)
        na, nb, nc = normals if normals else (None, None, None)
        if dot(n, sub(centroid, middle)) < 0:
            b, c = c, b
            nb, nc = nc, nb
        self.tris.append((a, b, c, color, (na, nb, nc)))

    def quad(self, a, b, c, d, color, middle, normals=None):
        n = normals
        self.tri(a, b, c, color, middle, (n[0], n[1], n[2]) if n else None)
        self.tri(a, c, d, color, middle, (n[0], n[2], n[3]) if n else None)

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

    def cyl(self, mid, axis, radius, length, color, sides=8, radius2=None, caps=True, cap_color=None, smooth=True):
        """A cylinder along axis 'x', 'y' or 'z'. radius2 is the far end's radius: a cone at 0, a frustum
        between. The far end is the one toward +axis. cap_color is one color for both ends, or a pair (near, far)."""
        r2 = radius if radius2 is None else radius2
        ring_a, ring_b, ns = [], [], []
        zero = self._axis((0, 0, 0), axis, 0, 0, 0)
        for k in range(sides):
            t = 2 * math.pi * (k + 0.5) / sides
            u, v = math.cos(t), math.sin(t)
            ring_a.append(self._axis(mid, axis, -length / 2, u * radius, v * radius))
            ring_b.append(self._axis(mid, axis, length / 2, u * r2, v * r2))
            ns.append(norm(sub(self._axis((0, 0, 0), axis, (radius - r2) / max(length, 0.01), u, v), zero)))
        for k in range(sides):
            j = (k + 1) % sides
            if r2 > 0.01:
                self.quad(ring_a[k], ring_a[j], ring_b[j], ring_b[k], color, mid,
                          (ns[k], ns[j], ns[j], ns[k]) if smooth else None)
            else:
                self.tri(ring_a[k], ring_a[j], ring_b[k], color, mid, (ns[k], ns[j], ns[k]) if smooth else None)
        if caps:
            cc = cap_color or color
            near, far = cc if isinstance(cc[0], tuple) else (cc, cc)
            a_mid = self._axis(mid, axis, -length / 2, 0, 0)
            b_mid = self._axis(mid, axis, length / 2, 0, 0)
            for k in range(sides):
                j = (k + 1) % sides
                self.tri(a_mid, ring_a[k], ring_a[j], near, mid)
                if r2 > 0.01:
                    self.tri(b_mid, ring_b[j], ring_b[k], far, mid)

    @staticmethod
    def _axis(mid, axis, along, u, v):
        x, y, z = mid
        if axis == "x":
            return (x + along, y + u, z + v)
        if axis == "y":
            return (x + u, y + along, z + v)
        return (x + u, y + v, z + along)

    def sphere(self, mid, radius, color, rings=4, segs=8, squash=(1.0, 1.0, 1.0), half=False):
        """A sphere of rings bands and segs sides, squashed along each axis. half keeps its top half: a dome."""
        x, y, z = mid

        def point(i, k):
            a = math.pi / 2 * i / rings if half else math.pi * i / rings
            py, pr = math.cos(a), math.sin(a)
            t = 2 * math.pi * k / segs
            return (x + radius * squash[0] * pr * math.cos(t), y + radius * squash[1] * py,
                    z + radius * squash[2] * pr * math.sin(t))

        def normal(p):
            return norm(((p[0] - x) / squash[0] ** 2, (p[1] - y) / squash[1] ** 2, (p[2] - z) / squash[2] ** 2))

        for i in range(rings):
            for k in range(segs):
                a, b = point(i, k), point(i, k + 1)
                c, d = point(i + 1, k + 1), point(i + 1, k)
                if i == 0:
                    self.tri(a, c, d, color, mid, (normal(a), normal(c), normal(d)))
                elif i == rings - 1 and not half:
                    self.tri(a, b, c, color, mid, (normal(a), normal(b), normal(c)))
                else:
                    self.quad(a, b, c, d, color, mid, (normal(a), normal(b), normal(c), normal(d)))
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

    def plate(self, points, thick, color):
        """A flat plate through the points (in order, in one plane), thick along the plane's normal: a fin or a
        wing of any outline."""
        n = norm(cross(sub(points[1], points[0]), sub(points[2], points[0])))
        h = thick / 2
        a = [tuple(p[i] + n[i] * h for i in range(3)) for p in points]
        b = [tuple(p[i] - n[i] * h for i in range(3)) for p in points]
        mid = tuple(sum(p[i] for p in points) / len(points) for i in range(3))
        for k in range(1, len(points) - 1):
            self.tri(a[0], a[k], a[k + 1], color, mid)
            self.tri(b[0], b[k], b[k + 1], color, mid)
        for k in range(len(points)):
            j = (k + 1) % len(points)
            self.quad(a[k], a[j], b[j], b[k], color, mid)

    # Parts that many pods share.

    def intake(self, z, radius, color, trim, sides=8):
        """An engine's mouth at z, open to +z: a lip, the dark hole, a spinner and four blades."""
        self.cyl((0, 0, z), "z", radius, 3, color, sides=sides, radius2=radius * 0.86, cap_color=SHADOW)
        self.cyl((0, 0, z + 1.6), "z", radius * 0.3, 3, trim, sides=6, radius2=0, caps=False)
        self.box((0, 0, z + 1.6), (radius * 1.5, 0.8, 0.4), trim)
        self.box((0, 0, z + 1.6), (0.8, radius * 1.5, 0.4), trim)

    def nozzle(self, z, radius, color, glow=None, sides=8, length=5):
        """An engine's exhaust at z, open to -z: a bell with a lit throat."""
        self.cyl((0, 0, z), "z", radius, length, color, sides=sides, radius2=radius * 0.62,
                 cap_color=(glow or EMBER, color))
        self.cyl((0, 0, z + length / 2), "z", radius * 0.7, 1.2, DARK, sides=sides)

    def bands(self, zs, radius, color, sides=8, wide=1.4):
        for z in zs:
            self.cyl((0, 0, z), "z", radius, wide, color, sides=sides)

    def fin(self, z, y, high, long, color, sweep=0.6):
        """A fin in the pod's middle plane, its root from z - long / 2 to z + long / 2 at height y, swept back."""
        s = 1 if high > 0 else -1
        del s
        self.plate([(0, y, z + long / 2), (0, y + high, z - long / 2 * sweep), (0, y + high, z - long / 2),
                    (0, y, z - long / 2)], 0.9, color)

    def wing(self, x, y, z, span, chord, color, drop=0.0):
        """A flat wing on each side from x out by span, its back edge straight and its front swept."""
        for s in (-1, 1):
            self.plate([(s * x, y, z + chord / 2), (s * (x + span), y + drop, z - chord * 0.1),
                        (s * (x + span), y + drop, z - chord / 2), (s * x, y, z - chord / 2)], 0.9, color)

    def skids(self, y, wide, long, color=None, lamp=None):
        """Two hover pads under a cockpit, each with a lamp strip."""
        for s in (-1, 1):
            self.box((s * wide, y, 0), (3.2, 1.6, long), color or DARK, top=0.8)
            self.box((s * wide, y - 0.9, 0), (1.4, 0.5, long * 0.7), lamp or HOVER)

    def hitch(self, z, color=None):
        """The bar at a cockpit's nose that the engines' cables pull on."""
        self.box((0, 0, z), (9, 1.6, 1.6), color or STEEL)
        for s in (-1, 1):
            self.cyl((s * 4.5, 0, z), "z", 1.3, 2.2, DARK, sides=6)

    def shield(self, y, z, wide, high, color=None):
        """A windshield: a glass wedge that leans back."""
        self.plate([(-wide / 2, y, z), (wide / 2, y, z), (wide * 0.36, y + high, z - high * 0.7),
                    (-wide * 0.36, y + high, z - high * 0.7)], 0.6, color or GLASS)


class Far(Mesh):
    """A mesh for a pod far from the camera: the same shapes with fewer sides, without the small ones."""

    @staticmethod
    def small(dims):
        d = sorted(dims)
        return d[2] < 5 or d[1] < 2.4

    def box(self, mid, size, color, top=1.0, front=1.0):
        if not self.small(size):
            Mesh.box(self, mid, size, color, top, front)

    def cyl(self, mid, axis, radius, length, color, sides=8, radius2=None, caps=True, cap_color=None, smooth=True):
        r = max(radius, radius if radius2 is None else radius2)
        if not self.small((2 * r, 2 * r, length)):
            Mesh.cyl(self, mid, axis, radius, length, color, min(sides, 5), radius2, caps, cap_color, smooth)

    def sphere(self, mid, radius, color, rings=4, segs=8, squash=(1.0, 1.0, 1.0), half=False):
        if radius * max(squash) >= 3.2:
            Mesh.sphere(self, mid, radius, color, 2, 5, squash, half)

    def spike(self, base, tip, radius, color, sides=4):
        if radius >= 1.5:
            Mesh.spike(self, base, tip, radius, color, 3)

    def bar(self, a, b, width, color):
        if width >= 1.5:
            Mesh.bar(self, a, b, width, color)

    def plate(self, points, thick, color):
        mid = tuple(sum(q[i] for q in points) / len(points) for i in range(3))
        n = norm(cross(sub(points[1], points[0]), sub(points[2], points[0])))
        for side in (1, -1):
            away = tuple(mid[i] - n[i] * side for i in range(3))
            for k in range(1, len(points) - 1):
                self.tri(points[0], points[k], points[k + 1], color, away)


def shade(color, n, low):
    """The color a vertex gets: its color under the baked light, darker toward the mesh's bottom (low is 0 at the
    bottom and 1 at the top)."""
    if color in GLOW:
        return color
    key = max(0.0, dot(n, L))
    fill = max(0.0, dot(n, L2))
    sky = 0.5 + 0.5 * n[1]
    s = (0.30 + 0.22 * sky + 0.52 * key + 0.12 * fill) * (0.80 + 0.20 * low)
    spec = GLOSS.get(color, 0.0) * max(0.0, dot(n, HALF)) ** 10
    return tuple(max(0, min(255, int(round(ch * s + 230 * spec)))) for ch in color)


def batches(mesh):
    """The mesh as batches of at most BATCH vertices: each a list of vertices and a list of triangles."""
    out, verts, index, tris = [], [], {}, []
    ys = [p[1] for t in mesh.tris for p in t[:3]]
    lo, hi = (min(ys), max(ys)) if ys else (0.0, 1.0)
    for a, b, c, color, ns in mesh.tris:
        face = norm(cross(sub(b, a), sub(c, a)))
        keys = []
        for p, n in zip((a, b, c), ns):
            col = shade(color, n or face, (p[1] - lo) / (hi - lo) if hi > lo else 1.0)
            keys.append((round(p[0] * SCALE), round(p[1] * SCALE), round(p[2] * SCALE)) + col)
        if len(set(k[:3] for k in keys)) < 3:
            continue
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
STEEL = (150, 156, 170)
COPPER = (200, 120, 70)
WOOD = (110, 70, 36)
MOSS = (90, 130, 70)
CREAM = (236, 222, 180)
SHADOW = (14, 14, 18)  # an engine's mouth
# Lamps: drawn as they are.
EMBER = (255, 150, 40)
HOVER = (120, 230, 255)
LAMP = (255, 236, 150)
SPARK = (190, 240, 255)
WITCH = (170, 255, 90)
ROSE = (255, 120, 190)
GLOW = {EMBER, HOVER, LAMP, SPARK, WITCH, ROSE}
# How strong each glossy color's highlight is.
GLOSS = {SILVER: 0.55, STEEL: 0.45, GRAY: 0.3, GOLD: 0.6, COPPER: 0.5, GLASS: 0.7, DARK: 0.2, BLACK: 0.3, RED: 0.2,
         BLUE: 0.2, NAVY: 0.25, WHITE: 0.15, YELLOW: 0.2, CYAN: 0.3, PURPLE: 0.2, ORANGE: 0.2, CORAL: 0.2, GREEN: 0.2}

# ---- Engines: each faces +z, about 12 wide and 36 long, with its mouth at +z and its exhaust at -z. The game draws
# one on each side of the pod, so each is the same on its left and right.

def engine_basic(m, body, trim):
    """A plain turbine: Glover's, and the circus's."""
    m.cyl((0, 0, 0), "z", 6, 26, body)
    m.intake(14, 6.6, trim, STEEL)
    m.bands((-6, 6), 6.4, trim)
    m.nozzle(-15, 5.4, STEEL)
    m.fin(-6, 5.5, 5, 12, trim)
    m.fin(-6, -5.5, -4, 10, trim)
    m.bar((4.6, 3, -10), (4.6, 3, 10), 1.2, STEEL)
    m.bar((-4.6, 3, -10), (-4.6, 3, 10), 1.2, STEEL)


def engine_bowl(m, body, trim):
    """A water jet: a glass tank between a scoop and a brass spout."""
    m.sphere((0, 0, 3), 7, trim, squash=(1, 1, 1.5))
    m.sphere((0, -1.5, 3), 4.5, BLUE, rings=3, segs=6, squash=(1, 0.7, 1.6))
    m.intake(14, 5.4, body, COPPER)
    m.bands((-4, 10), 6.6, COPPER, wide=1.2)
    m.nozzle(-13, 5.5, COPPER, glow=HOVER, length=8)
    m.fin(-10, 3, 6, 9, body)


def engine_claw(m, body, trim):
    """A crab's claw that opens to the front."""
    m.box((0, 0, -2), (10, 9, 22), body, top=0.8)
    m.box((0, 5, -2), (6, 2, 16), trim, top=0.7)
    m.plate([(-5, 1.5, 9), (-2, 1.5, 20), (-0.6, 1.5, 12), (-0.6, 1.5, 9)], 6, trim)
    m.plate([(5, 1.5, 9), (2, 1.5, 20), (0.6, 1.5, 12), (0.6, 1.5, 9)], 6, trim)
    m.box((0, -3.5, 12), (9, 2.5, 8), body, front=0.3)
    m.nozzle(-15, 4.6, DARK, sides=6)
    for s in (-1, 1):
        m.bar((s * 5, -2, -8), (s * 8, -5, -2), 1.4, trim)
        m.bar((s * 5, -2, 0), (s * 8, -5, 6), 1.4, trim)


def engine_tin_duck(m, body, trim):
    """A shooting gallery's tin duck on a rocket."""
    m.cyl((0, -2, -2), "z", 5, 24, body)
    m.intake(11, 5.4, trim, DARK)
    m.nozzle(-15.5, 4.6, STEEL)
    m.sphere((0, 5, -2), 5, trim, rings=3, squash=(0.8, 0.9, 1.5))
    m.sphere((0, 9.5, 4), 3.4, trim, rings=3)
    m.box((0, 9, 8.5), (2.6, 1.4, 4), ORANGE, front=0.5)
    m.plate([(0, 7, -8), (0, 11, -11), (0, 5, -10)], 3, trim)
    for s in (-1, 1):
        m.box((s * 1.6, 10.4, 6.2), (0.8, 0.9, 0.8), BLACK)
    m.cyl((0, -2, 2), "z", 5.4, 3, RED)
    m.cyl((0, -2, 2), "z", 5.5, 1, WHITE)


def engine_cannon(m, body, trim):
    """A ship's cannon on its wooden carriage."""
    m.cyl((0, 1, 1), "z", 5.2, 30, body, radius2=4.2)
    m.cyl((0, 1, 16.5), "z", 5.2, 3, trim, cap_color=(trim, SHADOW))
    m.bands((-10, -2, 8), 5.6, trim, wide=1.6)
    m.sphere((0, 1, -15), 3, trim, rings=3, segs=6)
    m.nozzle(-13.5, 4.4, body, length=4)
    m.box((0, -5, -2), (9, 3, 18), WOOD, top=0.8)
    for s in (-1, 1):
        for z in (-8, 4):
            m.cyl((s * 5.5, -6, z), "x", 3.2, 1.6, BROWN, cap_color=WOOD)


def engine_sail(m, body, trim):
    """A mast with a full sail over a wooden hull."""
    m.box((0, -2, 0), (7, 5, 28), body, top=0.75, front=0.6)
    m.plate([(0, -4.5, 18), (0, 0.5, 12), (0, -4.5, 10)], 5, WOOD)
    m.cyl((0, 6, 0), "y", 0.8, 16, WOOD, sides=4)
    m.plate([(0.4, 12.5, 2), (5.5, 7, -1), (0.4, 1.5, 2)], 0.6, trim)
    m.plate([(-0.4, 12.5, 2), (-5.5, 7, -1), (-0.4, 1.5, 2)], 0.6, trim)
    m.plate([(0, 14.5, 0), (0, 13, -5), (0, 12, 0)], 0.5, RED)
    m.bar((0, 12, 0), (0, -1, -12), 0.5, TAN)
    m.nozzle(-15, 3.6, DARK, sides=6, length=4)


def engine_bone(m, body, trim):
    """A thigh bone with a hide strap and a tusk."""
    m.cyl((0, 0, 0), "z", 3.6, 26, body)
    for z in (-14, 14):
        for s in (-1, 1):
            m.sphere((s * 3.2, 0, z), 4.4, body, rings=3, segs=6)
    m.cyl((0, 0, 2), "z", 4.2, 5, trim)
    m.cyl((0, 0, -6), "z", 4.2, 2, trim)
    m.spike((0, 3, 4), (0, 8, 12), 1.6, CREAM)
    m.spike((0, -3, 4), (0, -8, 12), 1.6, CREAM)
    m.nozzle(-17.5, 3.2, DARK, sides=6, length=3)


def engine_stone(m, body, trim):
    """A boulder in a rope sling, with a chimney of flint."""
    m.sphere((0, 0, 4), 8, body, rings=4, segs=7, squash=(1, 0.95, 1.2))
    m.sphere((3, 3, 10), 3.4, STONE if body != STONE else GRAY, rings=2, segs=5)
    m.cyl((0, 0, 4), "z", 8.3, 1.4, TAN, sides=7)
    m.cyl((0, 0, 4), "x", 8.3, 1.4, TAN, sides=7)
    m.cyl((0, 0, -9), "z", 5, 8, trim, sides=6, radius2=6.5)
    m.nozzle(-15, 4.4, trim, sides=6, length=4)
    m.box((0, -7.5, 0), (5, 1.5, 16), MOSS)


def engine_candle(m, body, trim):
    """A candle in a holder, its wick alight at the nose."""
    m.cyl((0, 0, -1), "z", 4.6, 26, body)
    for k, z in enumerate((9, 5, 0)):
        m.sphere((3.4 * (1 if k % 2 else -1), -3.6, z), 1.8, body, rings=2, segs=5, squash=(1, 1.6, 1))
    m.cyl((0, 0, 12.5), "z", 4.6, 1.5, body, radius2=3)
    m.cyl((0, 0, 14.5), "z", 0.7, 3, BLACK, sides=4)
    m.sphere((0, 0, 17.5), 2.2, LAMP, rings=3, segs=6, squash=(0.8, 0.8, 1.7))
    m.cyl((0, 0, -12), "z", 7.5, 2, trim, radius2=5.5)
    m.cyl((0, 0, -14), "z", 5, 3, trim)
    m.nozzle(-16.5, 3.6, trim, glow=LAMP, sides=6, length=3)
    m.cyl((7.5, 0, -12), "y", 2.4, 1.2, trim, sides=6)


def engine_broom(m, body, trim):
    """A witch's broom: the twigs are the exhaust."""
    m.cyl((0, 0, 5), "z", 1.5, 28, WOOD, sides=6)
    m.sphere((0, 0, 19), 2.2, body, rings=3, segs=6)
    m.cyl((0, 0, -7), "z", 3.2, 4, body)
    m.cyl((0, 0, -12), "z", 7, 10, trim, radius2=3)
    for k in range(6):
        t = 2 * math.pi * k / 6
        m.spike((5 * math.cos(t), 5 * math.sin(t), -15), (7.5 * math.cos(t), 7.5 * math.sin(t), -21), 1.3, trim, sides=3)
    m.cyl((0, 0, -17.2), "z", 5, 0.6, WITCH, sides=6)
    m.bands((-8.5,), 3.6, BLACK, wide=1)
    m.box((0, 2.6, 8), (2.4, 2.4, 5), BLACK, top=0.6)


def engine_dish(m, body, trim):
    """A radar dish on a reactor."""
    m.cyl((0, 0, -2), "z", 5, 22, body)
    m.bands((-8, -2, 4), 5.5, DARK, wide=1)
    m.cyl((0, 0, 12.5), "z", 3, 7, trim, radius2=10, cap_color=(trim, SILVER))
    m.cyl((0, 0, 17), "z", 0.6, 4, STEEL, sides=4)
    m.sphere((0, 0, 19.5), 1.4, HOVER, rings=2, segs=5)
    m.nozzle(-15, 4.6, STEEL, glow=HOVER)
    for s in (-1, 1):
        m.plate([(s * 5, 0, -2), (s * 9.5, 0, -6), (s * 9.5, 0, -12), (s * 5, 0, -12)], 0.9, trim)
        m.box((s * 9.5, 0, -9), (1, 3.2, 7), DARK)


def engine_coil(m, body, trim):
    """A tin can wound with a heating coil."""
    m.cyl((0, 0, 0), "z", 5.4, 28, body)
    m.bands((-13.3, 13.3), 6, STEEL, wide=1.4)
    for z in (-9, -5, -1, 3, 7):
        m.cyl((0, 0, z), "z", 6.3, 1.6, trim)
    m.intake(14, 5.6, STEEL, DARK)
    m.nozzle(-16, 4.6, STEEL)
    m.box((0, 6.5, 9), (3, 2, 5), RED)
    m.bar((0, 6.5, 6), (0, 6.5, -9), 0.9, COPPER)


def engine_needle(m, body, trim):
    """A sewing needle with a thread through its eye."""
    m.cyl((0, 0, -2), "z", 2.6, 26, body)
    m.cyl((0, 0, 16), "z", 2.6, 12, body, radius2=0)
    m.box((0, 0, -13.5), (1.6, 7, 6), body)
    m.box((0, 0, -13.5), (1.8, 3.6, 2.6), SHADOW)
    m.bar((0, 0, -13.5), (5, 2, -8), 1.0, trim)
    m.bar((5, 2, -8), (4, -2, 0), 1.0, trim)
    m.bar((4, -2, 0), (-4, 2, 6), 1.0, trim)
    m.bar((-4, 2, 6), (-3, -1, 11), 1.0, trim)
    m.sphere((0, 0, -8), 3.4, trim, rings=3, segs=6)
    m.nozzle(-17.5, 2.6, STEEL, glow=ROSE, sides=6, length=3)


def engine_bobbin(m, body, trim):
    """A bobbin of thread that spins round a steel pin."""
    m.cyl((0, 0, 0), "z", 5.6, 20, trim)
    for z in (-6, -2, 2, 6):
        m.cyl((0, 0, z), "z", 5.75, 0.5, NAVY)
    m.cyl((0, 0, 11), "z", 8, 2.4, body, cap_color=(body, WOOD))
    m.cyl((0, 0, -11), "z", 8, 2.4, body)
    m.cyl((0, 0, 14), "z", 1.6, 5, STEEL, sides=6, radius2=0.6)
    m.nozzle(-14.5, 3.6, STEEL, sides=6, length=4)
    m.bar((5.6, 0, 6), (8, 3, 11.5), 0.7, trim)


def engine_button(m, body, trim):
    """A coat button for a fan, on a brass shank."""
    m.cyl((0, 0, 10), "z", 8, 3, body, cap_color=(body, body))
    m.cyl((0, 0, 11.8), "z", 6, 0.8, trim, radius2=5)
    for x, y in ((-2.2, -2.2), (2.2, -2.2), (-2.2, 2.2), (2.2, 2.2)):
        m.cyl((x, y, 12.3), "z", 1.1, 0.6, SHADOW, sides=6)
    m.bar((-2.2, -2.2, 12.5), (2.2, 2.2, 12.5), 0.6, RED)
    m.bar((-2.2, 2.2, 12.6), (2.2, -2.2, 12.6), 0.6, RED)
    m.cyl((0, 0, -3), "z", 3.6, 24, trim)
    m.bands((-10, -4, 2), 4.1, GOLD, wide=1.2)
    m.nozzle(-16.5, 4.4, GOLD, sides=8, length=4)
    m.fin(-9, 3.4, 4, 9, body)
    m.fin(-9, -3.4, -4, 9, body)


def engine_wool(m, body, trim):
    """A knitted mitten's cuff over a warm stove."""
    m.sphere((0, 0, 3), 7, body, squash=(1, 1, 1.9))
    for z in (-4, 0, 4, 8):
        m.cyl((0, 0, z), "z", 7.1 - abs(z - 3) * 0.16, 0.7, trim)
    m.cyl((0, 0, -11), "z", 6.4, 5, trim)
    for k in range(8):
        t = 2 * math.pi * (k + 0.5) / 8
        m.box((6.5 * math.cos(t), 6.5 * math.sin(t), -11), (1.1, 1.1, 5.2), CREAM)
    m.nozzle(-15.5, 4.8, DARK, sides=8, length=4)
    m.sphere((0, 0, 16.5), 2.6, trim, rings=3, segs=6)


def engine_yarn(m, body, trim):
    """A ball of yarn with two knitting needles through it."""
    m.sphere((0, 0, 3), 8, body, rings=4, segs=8)
    m.cyl((0, 0, 3), "x", 8.25, 1.6, trim)
    m.cyl((0, 0, 3), "y", 8.25, 1.6, trim)
    m.cyl((0, 0, 3), "z", 8.25, 1.6, trim)
    m.bar((-3, -4, -15), (3, 5, 17), 1.2, SILVER)
    m.bar((3, -4, -15), (-3, 5, 17), 1.2, SILVER)
    m.sphere((3, 5, 17.5), 1.6, GOLD, rings=2, segs=5)
    m.sphere((-3, 5, 17.5), 1.6, GOLD, rings=2, segs=5)
    m.bar((0, -7, -1), (0, -9, -12), 1.0, trim)
    m.nozzle(-9, 4, DARK, glow=ROSE, sides=6, length=5)


def engine_shoe(m, body, trim):
    """A leather boot, its sole thick and its laces tight."""
    m.box((0, -2, 3), (9, 7, 26), body, front=0.55)
    m.box((0, 4, -8), (8.4, 8, 9), body, top=0.9)
    m.cyl((0, 8.2, -8), "y", 4.6, 1.2, CREAM, sides=6)
    m.box((0, -6, 3), (10.4, 2, 28), trim)
    m.box((0, -7.6, -8), (10.4, 2, 7), trim)
    for z in (0, 4, 8):
        m.bar((-3, 1.4 - (z * 0.28), z), (3, 1.4 - (z * 0.28), z), 0.7, CREAM)
    m.sphere((0, -1.5, 15), 4.4, body, rings=3, segs=6, squash=(1, 0.75, 1))
    m.nozzle(-13, 3.6, DARK, sides=6, length=4)


def engine_card(m, body, trim):
    """A playing card on a gold rod, with a star on each face."""
    m.cyl((0, 0, 0), "z", 2.6, 30, trim)
    m.box((0, 0, 0), (1.2, 17, 24), body)
    for s in (-1, 1):
        m.plate([(s * 0.9, 5, 0), (s * 0.9, 1.5, 1.5), (s * 0.9, 1.5, 5), (s * 0.9, -1, 2.4), (s * 0.9, -4.5, 3.6),
                 (s * 0.9, -2.4, 0), (s * 0.9, -4.5, -3.6), (s * 0.9, -1, -2.4), (s * 0.9, 1.5, -5),
                 (s * 0.9, 1.5, -1.5)], 0.5, trim)
        m.box((s * 0.9, 6.6, 9.5), (0.5, 2, 2), RED)
        m.box((s * 0.9, -6.6, -9.5), (0.5, 2, 2), RED)
    m.cyl((0, 0, 16), "z", 2.6, 4, trim, radius2=0)
    m.nozzle(-16.5, 3.4, trim, glow=LAMP, sides=6, length=3)


def engine_rod(m, body, trim):
    """A lightning rod over a humming transformer."""
    m.box((0, -1, -1), (9, 8, 22), body, top=0.85)
    for z in (-7, -3, 1, 5):
        m.box((0, -1, z), (10, 6, 1.2), trim)
    m.intake(12, 4.6, trim, DARK, sides=6)
    m.cyl((0, 6, 6), "y", 1.6, 4, COPPER, sides=6)
    m.cyl((0, 12, 6), "y", 0.6, 10, STEEL, sides=4)
    m.sphere((0, 17.5, 6), 2.2, SPARK, rings=3, segs=6)
    for y in (9, 11.5, 14):
        m.cyl((0, y, 6), "y", 1.7, 0.7, COPPER, sides=6)
    m.nozzle(-14, 4.2, STEEL, glow=SPARK, sides=6, length=5)
    m.bar((0, 6, 4), (0, 3.5, -9), 0.8, COPPER)


def engine_spike(m, body, trim):
    """A spiked mace."""
    m.cyl((0, 0, -2), "z", 5.6, 24, body)
    m.cyl((0, 0, 15), "z", 5.6, 10, trim, radius2=0)
    m.bands((-10, 8), 6.1, trim, wide=1.8)
    for z in (-5, 3):
        for k in range(4):
            t = math.pi / 2 * k + (math.pi / 4 if z > 0 else 0)
            m.spike((5 * math.cos(t), 5 * math.sin(t), z), (10 * math.cos(t), 10 * math.sin(t), z), 1.5, trim)
    m.nozzle(-16, 4.8, DARK, sides=8, length=5)


def engine_star(m, body, trim):
    """A wand: a star at the nose of a dark staff."""
    m.cyl((0, 0, -3), "z", 3.4, 26, body)
    m.bands((-12, -6, 6), 3.9, trim, wide=1.2)
    mid = (0, 0, 13)
    m.sphere(mid, 3, trim, rings=3, segs=6)
    for k in range(5):
        t = 2 * math.pi * k / 5
        m.spike(mid, (8.5 * math.sin(t), 8.5 * math.cos(t), 13), 2.6, trim)
    m.sphere((0, 0, 16.4), 1.6, LAMP, rings=2, segs=5)
    m.nozzle(-17.5, 3.6, trim, glow=LAMP, sides=6, length=3)
    m.sphere((0, 0, -8), 4.2, PURPLE, rings=3, segs=6, squash=(1, 1, 0.8))


def engine_plain(m, body, trim):
    """A bouncy ball's pump."""
    m.box((0, 0, -2), (9, 9, 24), body, top=0.85)
    m.box((0, 0, -2), (9.6, 3, 24.4), trim)
    m.sphere((0, 0, 12), 5.4, trim, rings=3, segs=8)
    m.cyl((0, 0, 12), "z", 5.6, 1.2, body)
    m.cyl((0, 6, -4), "y", 2.2, 4, STEEL, sides=6)
    m.box((0, 9, -4), (6, 1.2, 1.6), DARK)
    m.nozzle(-16, 4.2, STEEL, sides=6, length=4)


# ---- Cockpits: about 20 wide, 14 high and 30 long, facing +z. The pilot sits on the seat, whose top is 3.5 above
# the cockpit's middle (higher in a closed cockpit). The cables to the engines start at the nose, 12 ahead.

def seat(m, color, z=-2, back=True):
    m.box((0, 2, z), (10, 3, 10), color)
    if back:
        m.box((0, 5.5, z - 5.6), (9, 8, 1.6), color, top=0.8)


def cockpit_palm(m):
    """An open white glove: the palm is the floor and the fingers point ahead."""
    m.box((0, -1.5, -1), (18, 6, 26), WHITE, top=0.9)
    for k, x in enumerate((-6.6, -2.2, 2.2, 6.6)):
        m.box((x, -0.5, 15 + (1.5 if k in (1, 2) else 0)), (3.6, 4.4, 9), WHITE, front=0.55)
        m.box((x, -0.4, 11.5), (3.8, 4.6, 0.6), GRAY)
    m.box((11, -1, 3), (5, 4.4, 9), WHITE, top=0.8)
    m.box((0, -3, -14.5), (19, 4, 3), RED)
    m.box((0, -3, -14.5), (19.4, 1.2, 3.4), GOLD)
    seat(m, RED)
    m.shield(1.5, 9, 13, 5)
    m.skids(-5.4, 6, 20)
    m.hitch(13.5)
    m.fin(-10, 1.5, 6, 8, RED)


def cockpit_bowl(m):
    """A fish bowl on a coral sled."""
    m.sphere((0, 2, 0), 10, GLASS, rings=4, segs=8, squash=(1, 0.85, 1.25))
    m.cyl((0, 10, 0), "y", 5.5, 1.4, GLASS, radius2=6.5)
    m.box((0, -6.5, 0), (15, 3, 22), CORAL, top=0.85)
    for s in (-1, 1):
        m.spike((s * 7, -5.5, -8), (s * 11, 1, -12), 1.6, CORAL)
        m.spike((s * 7, -5.5, 2), (s * 12, -1, 2), 1.4, PINK)
    m.sphere((0, -4.4, 6), 2.6, ORANGE, rings=3, segs=6, squash=(1, 0.5, 1))
    m.plate([(0, -1, -13), (0, 7, -19), (0, -1, -17)], 0.8, ORANGE)
    m.skids(-8.4, 5, 16, color=NAVY)
    m.hitch(13, COPPER)


def cockpit_crab(m):
    """A crab's shell with eyes on stalks and three legs a side."""
    m.sphere((0, -1, 0), 11, CORAL, rings=4, segs=8, squash=(1.2, 0.55, 1.05))
    m.sphere((0, 1.5, -3), 7, RED, rings=3, segs=8, squash=(1.2, 0.5, 1))
    for s in (-1, 1):
        m.cyl((s * 4, 5, 8), "y", 0.9, 6, CORAL, sides=5)
        m.sphere((s * 4, 8.6, 8), 1.9, WHITE, rings=3, segs=6)
        m.box((s * 4, 8.8, 9.7), (1.2, 1.2, 0.6), BLACK)
        for z in (-6, 0, 6):
            m.bar((s * 10, -2, z), (s * 15, 0.5, z + 1), 1.6, CORAL)
            m.bar((s * 15, 0.5, z + 1), (s * 17, -6, z + 2), 1.3, RED)
    seat(m, NAVY, back=False)
    m.skids(-6.6, 5, 16)
    m.hitch(12.5)


def cockpit_tent(m):
    """A circus tent in red and white, with a flag at its top."""
    m.box((0, -3.5, 0), (18, 5, 26), RED, top=0.92)
    m.box((0, -3.5, 0), (18.4, 1.4, 26.4), GOLD)
    for k in range(8):
        t0, t1 = 2 * math.pi * (k + 0.5) / 8, 2 * math.pi * (k + 1.5) / 8
        a = (9.5 * math.cos(t0), 5.5, -3 + 9.5 * math.sin(t0))
        b = (9.5 * math.cos(t1), 5.5, -3 + 9.5 * math.sin(t1))
        m.tri(a, b, (0, 13.5, -3), RED if k % 2 else WHITE, (0, 0, -3))
    for x, z in ((-8, -10), (8, -10), (-8, 4), (8, 4)):
        m.cyl((x, 2.2, z), "y", 0.7, 7, GOLD, sides=4)
    m.cyl((0, 15, -3), "y", 0.5, 4, DARK, sides=4)
    m.plate([(0, 17, -3), (0, 16, -7), (0, 15, -3)], 0.5, YELLOW)
    seat(m, YELLOW, back=False)
    m.skids(-6.8, 6, 20)
    m.hitch(13.5, GOLD)
    for s in (-1, 1):
        m.sphere((s * 9.2, -1.2, 11), 1.6, LAMP, rings=2, segs=5)


def cockpit_gallery(m):
    """A shooting gallery's booth: a counter, a striped awning and a target."""
    m.box((0, -2, 0), (18, 7, 26), YELLOW, top=0.95)
    m.box((0, -2, 0), (18.4, 2, 26.4), RED)
    m.box((0, 2.5, 10), (18, 2, 5), WOOD)
    for k, x in enumerate((-7.5, -4.5, -1.5, 1.5, 4.5, 7.5)):
        m.plate([(x - 1.5, 9.5, -12), (x + 1.5, 9.5, -12), (x + 1.5, 8, -3), (x - 1.5, 8, -3)], 0.6,
                RED if k % 2 else WHITE)
    for x in (-8.5, 8.5):
        m.cyl((x, 5, -12), "y", 0.6, 8.5, STEEL, sides=4)
    m.cyl((0, 6, -13), "z", 3.6, 0.8, WHITE)
    m.cyl((0, 6, -12.5), "z", 2.3, 0.6, RED)
    m.cyl((0, 6, -12.1), "z", 1.0, 0.5, WHITE)
    seat(m, RED, back=False)
    m.skids(-6.4, 6, 20)
    m.hitch(13.5)


def cockpit_barrel(m):
    """A rum barrel on its side, cut open at the top, with a ship's wheel."""
    m.cyl((0, 0, 0), "z", 9, 26, BROWN, radius2=8.4)
    for z in (-9, 0, 9):
        m.cyl((0, 0, z), "z", 9.5, 1.6, DARK)
    m.cyl((0, 0, 13.3), "z", 7.4, 0.8, WOOD)
    m.box((0, 7.6, -2), (10, 3, 12), TAN)
    m.cyl((0, 10, 5), "z", 3.6, 0.8, WOOD, cap_color=TAN)
    for k in range(4):
        t = math.pi / 4 * k
        m.bar((4.4 * math.cos(t), 10 + 4.4 * math.sin(t), 5), (-4.4 * math.cos(t), 10 - 4.4 * math.sin(t), 5), 0.6, WOOD)
    m.plate([(0, 2, -13), (0, 13, -17), (0, 2, -17)], 0.8, BLACK)
    m.skids(-8.8, 5, 18, color=WOOD, lamp=LAMP)
    m.hitch(14, GOLD)


def cockpit_basket(m):
    """A crow's nest: a wicker basket with a mast stub and a spyglass."""
    m.cyl((0, -1, 0), "y", 10, 10, TAN, radius2=8.5)
    for y in (-4, -1, 2):
        m.cyl((0, y, 0), "y", 10.2 - (y + 4) * 0.25, 0.8, BROWN)
    m.cyl((0, 4.4, 0), "y", 10.6, 1.2, WOOD)
    m.cyl((0, 9, -8), "y", 1, 18, WOOD, sides=6)
    m.plate([(0.6, 17.5, -8), (0.6, 14.5, -15), (0.6, 12.5, -8)], 0.5, BLACK)
    m.cyl((0, 6.2, 8.6), "z", 1.1, 6, GOLD, sides=6, radius2=1.5)
    m.box((0, -6.6, 0), (14, 2, 22), WOOD, top=0.8)
    m.skids(-8, 5, 16, color=WOOD, lamp=LAMP)
    m.hitch(12.5, GOLD)


def cockpit_fossil(m):
    """A dinosaur's skull and ribs."""
    m.box((0, -2, -2), (14, 6, 24), BONE, top=0.8)
    m.sphere((0, 0, 14), 6, BONE, rings=3, segs=8, squash=(1, 0.8, 1.3))
    for s in (-1, 1):
        m.sphere((s * 3, 1.6, 16), 1.7, SHADOW, rings=2, segs=5)
        m.spike((s * 2.2, -3.5, 19), (s * 2.2, -7, 20), 0.9, CREAM, sides=3)
        m.spike((s * 4.2, -3.5, 16), (s * 4.2, -6.5, 16.5), 0.9, CREAM, sides=3)
        for z in (-10, -5, 0, 5):
            m.bar((s * 6, 0, z), (s * 10.5, 4.5, z), 1.3, BONE)
            m.bar((s * 10.5, 4.5, z), (s * 8, 9, z), 1.1, BONE)
    for z in (-13, -16, -19):
        m.sphere((0, 0, z), 2.4 + (z + 19) * 0.15, BONE, rings=2, segs=6)
    seat(m, BROWN)
    m.skids(-5.8, 5, 18, color=BROWN, lamp=EMBER)


def cockpit_stone(m):
    """A slab of rock on two stone rollers."""
    m.box((0, -0.5, 0), (18, 6, 26), STONE, top=0.85)
    m.box((0, 2.6, 9), (16, 4, 5), GRAY, top=0.7, front=0.5)
    for z in (-9, 9):
        m.cyl((0, -5, z), "x", 4.6, 21, STONE, cap_color=GRAY)
        m.cyl((0, -5, z), "x", 1.2, 22.5, WOOD, sides=6)
    for x, z in ((-7, -10), (7.5, -4), (-8, 3)):
        m.sphere((x, 2.6, z), 2.6, MOSS, rings=2, segs=5, squash=(1, 0.5, 1))
    m.box((0, 5.5, -12), (14, 7, 2.4), STONE, top=0.7)
    seat(m, BROWN, back=False)
    m.hitch(13.5, WOOD)
    m.box((0, -9.4, 0), (6, 0.5, 14), EMBER)


def cockpit_lantern(m):
    """A lantern: four posts, panes that glow and a hood with a ring."""
    m.box((0, -6, 0), (16, 2.4, 24), DARK, top=0.9)
    m.cyl((0, 1.5, 0), "y", 7.4, 12, LAMP, sides=6, smooth=False)
    for k in range(6):
        t = 2 * math.pi * (k + 0.5) / 6
        m.cyl((7.6 * math.cos(t), 1.5, 7.6 * math.sin(t)), "y", 0.7, 12.4, DARK, sides=4)
    m.cyl((0, -4.6, 0), "y", 8.6, 1.4, DARK, sides=6)
    m.cyl((0, 8.4, 0), "y", 8.8, 1.4, DARK, sides=6)
    m.cyl((0, 11, 0), "y", 8, 4, DARK, sides=6, radius2=2.6)
    m.cyl((0, 14.2, 0), "x", 2.2, 0.8, GOLD, sides=6)
    m.skids(-7.8, 5, 18, lamp=LAMP)
    m.hitch(12.5, GOLD)
    m.plate([(0, -5, -12), (0, 3, -17), (0, -5, -16)], 0.8, DARK)


def cockpit_cauldron(m):
    """A witch's cauldron on three legs, its brew bubbling."""
    m.sphere((0, 0, 0), 10, DARK, rings=4, segs=8, squash=(1, 0.82, 1))
    m.cyl((0, 6.6, 0), "y", 9.6, 1.8, BLACK)
    m.cyl((0, 7, 0), "y", 8.2, 1.4, WITCH)
    for x, z, r in ((-3, 2, 1.8), (3.5, -2, 1.4), (0.5, 4.5, 1.1)):
        m.sphere((x, 7.8, z), r, WITCH, rings=2, segs=5)
    for k in range(3):
        t = 2 * math.pi * k / 3 + math.pi / 6
        m.spike((6 * math.cos(t), -6, 6 * math.sin(t)), (8.5 * math.cos(t), -10.5, 8.5 * math.sin(t)), 1.6, BLACK)
    for s in (-1, 1):
        m.cyl((s * 10.4, 4, 0), "z", 2, 1, STEEL, sides=6)
    m.plate([(0, 2, -9.5), (0, 9, -16), (0, 0, -14)], 0.8, PURPLE)
    m.hitch(11, STEEL)
    m.box((0, -8.6, 0), (5, 0.5, 5), WITCH)


def cockpit_saucer(m):
    """A flying saucer: a disc with lamps round its rim and a glass dome."""
    m.cyl((0, -1.5, 0), "y", 14, 3, STEEL, radius2=9)
    m.cyl((0, -4, 0), "y", 9, 2.4, GRAY, radius2=14)
    m.cyl((0, -6, 0), "y", 5, 2, DARK, radius2=8)
    m.cyl((0, -7.2, 0), "y", 4, 0.5, HOVER)
    for k in range(8):
        t = 2 * math.pi * k / 8
        m.sphere((12.6 * math.cos(t), -2.6, 12.6 * math.sin(t)), 1.3, HOVER if k % 2 else LAMP, rings=2, segs=5)
    m.sphere((0, 0, 0), 8, GLASS, rings=3, segs=8, half=True)
    m.cyl((0, 9.5, 0), "y", 0.4, 4, STEEL, sides=4)
    m.sphere((0, 12, 0), 1, ROSE, rings=2, segs=5)
    m.hitch(13.5)
    m.plate([(0, -1, -11), (0, 6, -17), (0, -1, -16)], 0.8, CYAN)


def cockpit_can(m):
    """A tin can on its side with a peeled lid, a label and rivets."""
    m.cyl((0, 0, 0), "z", 9, 26, STEEL)
    for z in (-12, 12):
        m.cyl((0, 0, z), "z", 9.6, 2, GRAY)
    m.cyl((0, 0, 0), "z", 9.15, 12, ORANGE)
    m.cyl((0, 0, 0), "z", 9.25, 3, CREAM)
    m.plate([(-6, 7, 13.2), (6, 7, 13.2), (5, 14, 16), (-5, 14, 16)], 0.6, SILVER)
    m.box((0, 8, -2), (10, 3, 11), CYAN)
    for s in (-1, 1):
        m.wing(8.5, -2, -6, 6, 9, GRAY, drop=-2)
    m.fin(-10, 8.5, 6, 8, ORANGE)
    m.skids(-8.8, 5, 18)
    m.hitch(14.2)


def cockpit_thimble(m):
    """A thimble with dimples, on a pin cushion."""
    m.cyl((0, 0.5, 0), "y", 10, 14, SILVER, radius2=8.2)
    m.sphere((0, 7.5, 0), 8.2, SILVER, rings=3, segs=8, half=True, squash=(1, 0.5, 1))
    m.cyl((0, -6, 0), "y", 10.8, 1.6, STEEL)
    for y, r in ((-2, 9.9), (1.5, 9.4), (5, 8.9)):
        for k in range(8):
            t = 2 * math.pi * (k + (0.5 if y == 1.5 else 0)) / 8
            m.box((r * math.cos(t), y, r * math.sin(t)), (1.1, 1.1, 1.1), GRAY)
    m.sphere((0, -8, 0), 11, PINK, rings=3, segs=8, squash=(1, 0.3, 1.2))
    for x, z in ((-7, -9), (8, -7), (6, 10)):
        m.bar((x, -7, z), (x * 1.2, -1, z * 1.2), 0.5, STEEL)
        m.sphere((x * 1.2, -0.6, z * 1.2), 1, RED, rings=2, segs=5)
    m.hitch(12.5)


def cockpit_spool(m):
    """A spool of red thread across the pod, a seat cut into it."""
    m.cyl((0, 0, 0), "x", 6.4, 17, RED)
    for x in (-6, -3, 0, 3, 6):
        m.cyl((x, 0, 0), "x", 6.55, 0.5, WOOL)
    for s in (-1, 1):
        m.cyl((s * 9.5, 0, 0), "x", 10, 2, TAN, cap_color=CREAM)
        m.cyl((s * 10.7, 0, 0), "x", 2.2, 0.6, WOOD, sides=6)
    m.box((0, 5.6, -1), (9, 3, 9), BLUE)
    m.bar((6, 4, 5), (9, 2, 13), 0.8, RED)
    m.box((0, -7.4, 0), (15, 1.6, 12), WOOD)
    m.skids(-8.6, 5, 12, color=WOOD, lamp=ROSE)
    m.hitch(12.5, WOOD)


def cockpit_button(m):
    """A coat button lying flat, with a raised rim and four holes."""
    m.cyl((0, -2, 0), "y", 13, 3.4, NAVY)
    m.cyl((0, 0, 0), "y", 13.4, 1.4, BLUE)
    m.cyl((0, 0.2, 0), "y", 11, 1.2, NAVY)
    for x, z in ((-3.4, -3.4), (3.4, -3.4), (-3.4, 3.4), (3.4, 3.4)):
        m.cyl((x, 0.9, z), "y", 1.5, 0.4, SHADOW, sides=6)
    m.bar((-3.4, 1.2, -3.4), (3.4, 1.2, 3.4), 0.8, GOLD)
    m.bar((-3.4, 1.3, 3.4), (3.4, 1.3, -3.4), 0.8, GOLD)
    m.cyl((0, -4.6, 0), "y", 5, 2, STEEL, sides=6)
    m.cyl((0, -5.8, 0), "y", 3.4, 0.5, HOVER, sides=6)
    m.hitch(13)
    m.plate([(0, 1, -9), (0, 7, -14), (0, 1, -13)], 0.8, GOLD)


def cockpit_mitten(m):
    """A red wool mitten with a white cuff and a snowflake."""
    m.box((0, 0, 0), (16, 9, 22), WOOL, top=0.85)
    m.sphere((0, 0, 11), 8, WOOL, rings=3, segs=8, squash=(1, 0.56, 0.8))
    m.box((10, 0, 3), (5, 7, 9), WOOL, top=0.8)
    m.sphere((10, 0, 7.5), 2.6, WOOL, rings=2, segs=6, squash=(1, 1.2, 1))
    m.box((0, 0, -13), (17.5, 10.5, 5), WHITE, top=0.95)
    for x in (-6, -2, 2, 6):
        m.box((x, 0, -13), (1.2, 10.9, 5.2), CREAM)
    for k in range(3):
        t = math.pi / 3 * k
        m.bar((3.4 * math.cos(t), 4.9, 2 + 3.4 * math.sin(t)), (-3.4 * math.cos(t), 4.9, 2 - 3.4 * math.sin(t)), 0.7, WHITE)
    m.skids(-5.6, 5, 18, lamp=HOVER)
    m.hitch(18)


def cockpit_yarn(m):
    """A ball of purple yarn with a loose end that trails behind."""
    m.sphere((0, 1, 0), 10, PURPLE, rings=4, segs=8)
    m.cyl((0, 1, 0), "x", 10.4, 2, PINK)
    m.cyl((0, 1, 0), "z", 10.4, 2, PINK)
    m.cyl((0, 1, 0), "y", 10.4, 2, ROSE)
    m.bar((7, -5, -6), (4, -8, -14), 1.1, PINK)
    m.bar((4, -8, -14), (-3, -7, -19), 1.1, PINK)
    m.bar((-3, -7, -19), (0, -4, -24), 1.1, PINK)
    m.bar((-6, 2, 6), (-9, 12, -6), 0.8, SILVER)
    m.sphere((-9.2, 12.6, -6.6), 1.4, GOLD, rings=2, segs=5)
    m.skids(-9.4, 4.5, 14, lamp=ROSE)
    m.hitch(11.5)


def cockpit_sock(m):
    """A striped sock: the foot ahead, the leg up behind."""
    m.box((0, 0, 3), (14, 9, 20), GREEN)
    m.sphere((0, 0, 13), 7, WHITE, rings=3, segs=8, squash=(1, 0.64, 0.8))
    m.box((0, 8, -9), (13, 16, 10), GREEN)
    m.sphere((0, -2.5, -11), 6, WHITE, rings=3, segs=6, squash=(1.05, 0.8, 0.9))
    for y in (4, 8, 12):
        m.box((0, y, -9), (13.4, 1.6, 10.4), CREAM)
    m.box((0, 16.5, -9), (14, 2, 11), WHITE)
    for z in (0, 5):
        m.box((0, 0, z), (14.4, 9.4, 1.6), CREAM)
    m.skids(-5.6, 5, 18)
    m.hitch(18.5)


def cockpit_garib(m):
    """A gold star card: a five-sided coin with a star standing on it."""
    m.cyl((0, -1, 0), "y", 12, 4, GOLD, sides=5)
    m.cyl((0, 1.2, 0), "y", 10.4, 0.8, YELLOW, sides=5)
    mid = (0, 7, -9)
    m.sphere(mid, 2.4, YELLOW, rings=2, segs=6)
    for k in range(5):
        t = 2 * math.pi * k / 5
        m.spike(mid, (6 * math.sin(t), 7 + 6 * math.cos(t), -9), 2.2, YELLOW)
    m.cyl((0, -4, 0), "y", 6, 2, STEEL, sides=5)
    m.cyl((0, -5.2, 0), "y", 4, 0.5, LAMP, sides=5)
    for k in range(5):
        t = 2 * math.pi * (k + 0.5) / 5
        m.sphere((10.6 * math.cos(t), 1, 10.6 * math.sin(t)), 1.2, LAMP, rings=2, segs=5)
    m.hitch(11.5, GOLD)


def cockpit_monster(m):
    """A green monster's head: a brow, bolts and a mouth of teeth."""
    m.box((0, 0, 0), (18, 10, 26), GREEN, top=0.9)
    m.box((0, 4.4, 11), (18.6, 2.4, 5), MOSS)
    for s in (-1, 1):
        m.cyl((s * 10, 2, 2), "x", 1.8, 4, STEEL, sides=6)
        m.cyl((s * 12.4, 2, 2), "x", 2.8, 1.2, GRAY, sides=6)
        m.sphere((s * 4.4, 1.6, 13.2), 2.2, LAMP, rings=2, segs=6)
        m.box((s * 4.4, 1.6, 15.2), (1.2, 1.6, 0.6), BLACK)
    m.box((0, -2.8, 13.2), (12, 2.6, 0.8), SHADOW)
    for x in (-4.5, -1.5, 1.5, 4.5):
        m.spike((x, -1.6, 13.6), (x, -3.8, 14.2), 1.0, WHITE, sides=3)
    m.bar((-6, 5.2, -9), (6, 5.2, -9), 0.8, BLACK)
    for x in (-4, 0, 4):
        m.bar((x, 4.4, -9), (x, 6, -9), 0.6, BLACK)
    m.box((0, 6, -3), (12, 2, 12), DARK)
    m.skids(-6, 6, 20, lamp=SPARK)
    m.hitch(14)


def cockpit_fist(m):
    """A black glove closed in a fist, with red stitches across its knuckles."""
    m.box((0, 0, -1), (18, 10, 24), BLACK, top=0.88)
    for x in (-6.6, -2.2, 2.2, 6.6):
        m.box((x, 2.4, 12), (4, 6, 6), BLACK, top=0.8)
        m.sphere((x, 5.2, 11), 2.3, DARK, rings=2, segs=6, squash=(1, 0.6, 1.2))
        m.bar((x - 1.4, 6.6, 10), (x + 1.4, 6.6, 12), 0.6, RED)
        m.bar((x + 1.4, 6.6, 10), (x - 1.4, 6.6, 12), 0.6, RED)
    m.box((-10.5, -1, 5), (4.4, 6, 10), BLACK, top=0.8)
    m.box((0, 0, -14), (19, 11, 3), DARK)
    m.box((0, 0, -14), (19.4, 2, 3.4), RED)
    for s in (-1, 1):
        m.spike((s * 5, 5, -13), (s * 6, 10.5, -17), 1.4, RED)
    m.skids(-6, 6, 20, lamp=ROSE)
    m.hitch(15.6, RED)


def cockpit_ball(m):
    """The red rubber ball, with its white stripe and a star."""
    m.sphere((0, 2, 0), 11, RED, rings=5, segs=10)
    m.cyl((0, 2, 0), "y", 11.25, 2.4, WHITE, sides=10)
    m.cyl((0, 2, 0), "y", 11.35, 0.8, BLUE, sides=10)
    mid = (0, 11.4, 0)
    for k in range(5):
        t = 2 * math.pi * k / 5
        m.plate([(0, 13.2, 0), (3.6 * math.sin(t - 0.5), 12.6, 3.6 * math.cos(t - 0.5)),
                 (6 * math.sin(t), 11.6, 6 * math.cos(t)), (3.6 * math.sin(t + 0.5), 12.6, 3.6 * math.cos(t + 0.5))],
                0.4, YELLOW)
    del mid
    m.cyl((0, -9.4, 0), "y", 6, 1.6, DARK)
    m.cyl((0, -10.4, 0), "y", 4, 0.5, HOVER)
    m.hitch(11.6)


def cockpit_book(m):
    """A spell book: a navy cover with gold corners, its pages and a crystal ball."""
    m.box((0, -3.4, 0), (20, 1.6, 27), NAVY)
    m.box((0, -0.4, 0.6), (18.4, 4.6, 25), CREAM)
    for y in (-1.6, -0.2, 1.2):
        m.box((0, y, 0.7), (18.6, 0.3, 25.2), TAN)
    m.box((0, 2.6, 0), (20, 1.6, 27), NAVY)
    m.box((-10, -0.4, 0), (1.6, 7.6, 27), NAVY)
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.plate([(sx * 10.1, 3.5, sz * 13.6), (sx * 5.6, 3.5, sz * 13.6), (sx * 10.1, 3.5, sz * 9)], 0.5, GOLD)
    m.cyl((0, 4, 8), "y", 2.6, 1.6, GOLD, sides=6)
    m.sphere((0, 7.4, 8), 3, HOVER, rings=3, segs=8)
    m.plate([(9, 3.5, -4), (12, 3.5, -4), (12, -9, -6), (9, -9, -6)], 0.5, RED)
    m.skids(-5, 6, 20, color=NAVY, lamp=LAMP)
    m.hitch(14.4, GOLD)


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



# ---- The effects' shapes, after the pods: a flame, a puff and a ground shadow. They are white, and the game
# draws each in the color it needs.

LIT = (255, 255, 255)
GLOW.add(LIT)


def effect_flame(m):
    """A flame that starts at z 0 and ends in a point at z -100, 100 wide at its widest: the game scales it."""
    ring = []
    for k in range(6):
        t = 2 * math.pi * (k + 0.5) / 6
        ring.append((50 * math.cos(t), 50 * math.sin(t), -22))
    for k in range(6):
        j = (k + 1) % 6
        m.tri((0, 0, 0), ring[k], ring[j], LIT, (0, 0, -30))
        m.tri(ring[k], ring[j], (0, 0, -100), LIT, (0, 0, -30))


def effect_puff(m):
    """A puff of smoke or dust, 100 across."""
    m.sphere((0, 0, 0), 50, LIT, rings=4, segs=7)


def effect_shadow(m):
    """A pod's shadow on the ground: a flat disc, 100 across."""
    rim = [(50 * math.cos(2 * math.pi * k / 8), 0, 50 * math.sin(2 * math.pi * k / 8)) for k in range(8)]
    for k in range(8):
        m.tri((0, 0, 0), rim[k], rim[(k + 1) % 8], LIT, (0, -10, 0))


# ---- The pods, in the roster's order: cockpit, engine, the engine's body and trim colors, and the pilot (None for one
# from the game). The effects' shapes come last.

PODS = [
    ("Palm Rocket", cockpit_palm, engine_basic, RED, WHITE, None),
    ("Bubbler", cockpit_bowl, engine_bowl, CORAL, GLASS, None),
    ("Clawbarge", cockpit_crab, engine_claw, CORAL, RED, None),
    ("Big Top", cockpit_tent, engine_basic, YELLOW, RED, None),
    ("Shooting Gallery", cockpit_gallery, engine_tin_duck, STEEL, YELLOW, None),
    ("Plank Runner", cockpit_barrel, engine_cannon, DARK, GOLD, None),
    ("Crow's Nest", cockpit_basket, engine_sail, BROWN, WHITE, None),
    ("Fossil Fury", cockpit_fossil, engine_bone, BONE, BROWN, None),
    ("Stone Roller", cockpit_stone, engine_stone, STONE, DARK, None),
    ("Lantern", cockpit_lantern, engine_candle, CREAM, DARK, None),
    ("Cauldron", cockpit_cauldron, engine_broom, PURPLE, YELLOW, None),
    ("Saucer Sled", cockpit_saucer, engine_dish, GRAY, CYAN, None),
    ("Tin Can", cockpit_can, engine_coil, STEEL, ORANGE, None),
    ("Sewing Kit", cockpit_thimble, engine_needle, SILVER, PINK, pilot_thimble),
    ("Bobbin", cockpit_spool, engine_bobbin, TAN, BLUE, pilot_spool),
    ("Four Holes", cockpit_button, engine_button, NAVY, STEEL, pilot_button),
    ("Snowdrift", cockpit_mitten, engine_wool, WOOL, WHITE, pilot_mitten),
    ("Tangle", cockpit_yarn, engine_yarn, PINK, PURPLE, pilot_yarn),
    ("Heel Toe", cockpit_sock, engine_shoe, BROWN, BLACK, pilot_sock),
    ("Star Card", cockpit_garib, engine_card, WHITE, GOLD, pilot_star),
    ("Spark Coil", cockpit_monster, engine_rod, DARK, STEEL, pilot_spark),
    ("Fist", cockpit_fist, engine_spike, BLACK, RED, pilot_stitch),
    ("Bounce", cockpit_ball, engine_plain, WHITE, RED, None),
    ("Spellbook", cockpit_book, engine_star, NAVY, GOLD, pilot_wizard),
]
EFFECTS = (effect_flame, effect_puff, effect_shadow)


def meshes(k):
    """Set k's three meshes: a pod's cockpit, engine and pilot; the effects' shapes after the last pod; then each
    pod again for the far view."""
    if k == len(PODS):
        out = [Mesh(), Mesh(), Mesh()]
        for m, f in zip(out, EFFECTS):
            f(m)
        return out
    out = [Mesh(), Mesh(), Mesh()] if k < len(PODS) else [Far(), Far(), Far()]
    _, cockpit, engine, body, trim, pilot = PODS[k % (len(PODS) + 1)]
    cockpit(out[0])
    engine(out[1], body, trim)
    if pilot is not None:
        pilot(out[2])
    return out


def main():
    verts, tris, batch_rows, mesh_rows = [], [], [], []
    report = []
    for k in range(2 * len(PODS) + 1):
        counts = []
        for m in meshes(k):
            first = len(batch_rows)
            for bv, bt in batches(m):
                batch_rows.append((len(verts), len(bv), len(tris), len(bt)))
                verts.extend(bv)
                tris.extend(bt)
            mesh_rows.append((first, len(batch_rows) - first))
            counts.append(len(m.tris))
        report.append("%s: %d, %d and %d triangles" % ("Effects" if k == len(PODS) else PODS[k % (len(PODS) + 1)][0] + (" far" if k > len(PODS) else ""), counts[0],
                                                       counts[1], counts[2]))
    lines = [
        "/* g64coopdx: Glod's pods, written by packs-extra/glod/models/make_pods.py. Do not edit: change the script and run",
        "   it again. Each pod has a cockpit, an engine and a pilot mesh (G64PodMesh), each in batches of at most",
        "   %d vertices. After the pods come the effects' shapes (a flame, a puff and a ground shadow), then each pod" % BATCH,
        "   again with fewer triangles, for a pod far from the camera. A vertex is x, y, z in quarters of a unit, then",
        "   its color. */",
        "#ifndef G64PODMODELS_H",
        "#define G64PODMODELS_H",
        "",
        "#define G64_POD_MODELS %d" % len(PODS),
        "#define G64_POD_EFFECTS %d /* the set of the effects' shapes */" % len(PODS),
        "#define G64_POD_FAR %d     /* the first pod's set for the far view */" % (len(PODS) + 1),
        "#define G64_POD_SETS %d" % (2 * len(PODS) + 1),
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
        "/* Each set's three meshes: a pod's cockpit, its engine, then its pilot (empty for a pilot from the game). */",
        "static const G64PodMesh g64PodMeshes[G64_POD_SETS * 3] = {",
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
