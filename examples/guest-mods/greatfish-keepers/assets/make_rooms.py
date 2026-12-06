#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Write the room models of the Keepers of Greatfish (docs/greatfish-isle.md); no external assets.

Units: metres, 1 m = 100 game units, y up. Rooms share the stage's coordinates and must not overlap.
Materials: floor, wall, ceiling, beam, stone, trim, emblem; the manifest maps them to Greatfish Isle's own kit
materials (sea room 23). Collision: col_wood floors, col_wall walls, col_stone stone.

Rooms:
  elders_house (R0): x -5..5, z -4..4, floor y 0, 3.5 m high. The north wall's crawl gap (x -1..1) leads into
  a low alcove (z 4..5.5) under fallen beams: its floor is the exit back out to the island. The hearth on the
  east wall (x 4..5, z -1..1) carries the Keepers' spiral on its front (clue 1). In the south-west the floor has
  given way (x -4.5..-2.5, z -3..-1): an open shaft down to R1's ceiling; Link falls through into the cellar
  (the two rooms are joined; an exit to a spawn of the same stage reloads it, which crashes the game).
  storehouse_cellar (R1): x -8..4, z -5..5, floor y -8, 4 m high, rock walls (wall/ceiling map to rock), the shaft's
  opening in the ceiling. A
  ladder on the west wall that ends at the ceiling. The door to R2 is in the east wall (x 4, z -4.5..-1.5).
  drying_loft (R2): x 4..14, z -5..5, floor y -8, 7 m high. The loft is a 3 m ledge (x 11..14); a push block
  (1.5 m) shoved against it is the step up. Above the ledge a crack in the east wall (z 1..3) opens into a short
  passage (x 14..15.5) whose floor (trim) is the exit out to the island. Empty drying poles across the room.

Island models (static world objects on sea room 23, drawn with Greatfish's own materials by name, so the
manifest declares them "kind": "kit" with the kit room sea 23):
  house_front: what is left outside of the Elder's House, which was dug into the island's south hill: a stone
  threshold, plank walls, two posts and a lintel round a doorway 1.2 m wide that opens on darkness (our own
  black texture). Origin at the middle of the threshold's front foot; it faces -z. The way in is an entry box
  in the doorway.
"""
import json
import math
import struct
import zlib
from pathlib import Path

PLANK = 2.0
WALL_TILE = 3.0
BEAM_TILE = 2.0

class Room:
    def __init__(self):
        self.parts = {}   # visible: material -> (pos, nrm, uv, idx)
        self.col = {}     # collision: surface -> (pos, nrm, uv, idx)

    def quad(self, material, a, b, c, d, uvs, surface=None):
        """a quad a b c d (counter-clockwise seen from the side it faces) with its four uvs"""
        for target, name in ((self.parts, material), (self.col, surface)):
            if name is None:
                continue
            pos, nrm, uv, idx = target.setdefault(name, ([], [], [], []))
            u = [b[k] - a[k] for k in range(3)]
            v = [(c if d == c else d)[k] - a[k] for k in range(3)]
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            ln = math.sqrt(sum(x * x for x in n))
            n = tuple(x / ln for x in n)
            k = len(pos)
            corners = (a, b, c) if d == c else (a, b, c, d)  # d == c: a triangle
            for p, t in zip(corners, uvs):
                pos.append(p)
                nrm.append(n)
                uv.append(t)
            idx.extend((k, k + 1, k + 2) if d == c else (k, k + 1, k + 2, k, k + 2, k + 3))

    # a floor at height y over x0..x1, z0..z1, facing up, in plank bands across z
    def floor(self, x0, x1, z0, z1, y, material='floor'):
        z = z0
        while z < z1 - 1e-6:
            zb = min(z + PLANK, z1)
            u0, u1 = 0.0, (zb - z) / PLANK
            self.quad(material, (x0, y, z), (x0, y, zb), (x1, y, zb), (x1, y, z),
                      [(u0, x0 / PLANK), (u1, x0 / PLANK), (u1, x1 / PLANK), (u0, x1 / PLANK)], 'col_wood')
            z = zb

    def ceiling(self, x0, x1, z0, z1, y, tile=False, size=WALL_TILE):
        # tile: repeat a rock texture across z too, mirrored every WALL_TILE (0 to 1, then 1 to 0) so the
        # texture's top and bottom edges never meet in a seam; otherwise one band across (the house's planks)
        bands = [(z0, z1, 0.02, 0.98)]
        if tile:
            bands, k = [], math.floor(z0 / size)
            while k * size < z1 - 1e-6:
                a, b = max(z0, k * size), min(z1, (k + 1) * size)
                ta, tb = (a - k * size) / size, (b - k * size) / size
                bands.append((a, b, ta, tb) if k % 2 == 0 else (a, b, 1 - ta, 1 - tb))
                k += 1
        for a, b, v0, v1 in bands:
            if b - a < 1e-6:
                continue
            self.quad('ceiling', (x0, y, a), (x1, y, a), (x1, y, b), (x0, y, b),
                      [(x0 / size, v0), (x1 / size, v0), (x1 / size, v1), (x0 / size, v1)], 'col_wall')

    def wall(self, p0, p1, y0, y1, inward, gaps=()):
        """a vertical wall from p0 to p1 (x, z), facing `inward` (a unit (x, z) direction), with doorways
        (s0, s1, top): spans along the wall (metres from p0) open from y0 up to top"""
        length = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
        dx, dz = (p1[0] - p0[0]) / length, (p1[1] - p0[1]) / length

        def at(s):
            return p0[0] + dx * s, p0[1] + dz * s

        pieces, s = [], 0.0
        for g0, g1, top in sorted(gaps):
            pieces.append((s, g0, y0, y1))
            pieces.append((g0, g1, top, y1))
            s = g1
        pieces.append((s, length, y0, y1))
        for s0, s1, ya, yb in pieces:
            if s1 - s0 < 1e-6 or yb - ya < 1e-6:
                continue
            (ax, az), (bx, bz) = at(s0), at(s1)
            q = [(ax, ya, az), (bx, ya, bz), (bx, yb, bz), (ax, yb, az)]
            t = [(s0 / WALL_TILE, 1 - (ya - y0) / (y1 - y0)), (s1 / WALL_TILE, 1 - (ya - y0) / (y1 - y0)),
                 (s1 / WALL_TILE, 1 - (yb - y0) / (y1 - y0)), (s0 / WALL_TILE, 1 - (yb - y0) / (y1 - y0))]
            # the quad's normal is (-dz, 0, dx) in this winding; flip it to face inward
            if -dz * inward[0] + dx * inward[1] < 0:
                q, t = q[::-1], t[::-1]
            self.quad('wall', *q, t, 'col_wall')

    def box(self, x0, x1, y0, y1, z0, z1, material='beam', solid=False):
        """a box seen from outside (a beam, a post); `solid` also makes it collision"""
        surface = solid if isinstance(solid, str) else ('col_wood' if solid else None)
        L = BEAM_TILE
        faces = [
            ((x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0)),  # top
            ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)),  # bottom
            ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)),  # +z
            ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)),  # -z
            ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)),  # +x
            ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)),  # -x
        ]
        for f in faces:
            span = max(abs(f[1][k] - f[0][k]) for k in range(3)) or 1.0
            along = max(abs(f[3][k] - f[0][k]) for k in range(3)) or 1.0
            self.quad(material, *f, [(-0.5, 0), (0.5, 0), (0.5, along / L), (-0.5, along / L)] if along >= span else
                      [(-0.5, 0), (-0.5, span / L), (0.5, span / L), (0.5, 0)], surface)

    def pier(self, x0, x1, z0, z1, y0, top, material='floor', gaps=None):
        """a solid block standing from y0 to top: a deck on top, plank sides facing out; `gaps` opens spans of a
        side ('-z', '+z', '-x', '+x': metres from its x0 or z0 end) for a net, which must not have a wall behind it"""
        g = gaps or {}
        self.floor(x0, x1, z0, z1, top, material)
        self.wall((x0, z0), (x1, z0), y0, top, (0, -1), [(a, b, top) for a, b in g.get('-z', ())])
        self.wall((x1, z1), (x0, z1), y0, top, (0, 1), [(x1 - x0 - b, x1 - x0 - a, top) for a, b in g.get('+z', ())])
        self.wall((x0, z1), (x0, z0), y0, top, (-1, 0), [(z1 - z0 - b, z1 - z0 - a, top) for a, b in g.get('-x', ())])
        self.wall((x1, z0), (x1, z1), y0, top, (1, 0), [(a, b, top) for a, b in g.get('+x', ())])


def elders_house():
    r = Room()
    X0, X1, Z0, Z1, H = -5.0, 5.0, -4.0, 4.0, 3.5
    # the floor, round the hole (x -4.5..-2.5, z -3..-1) where it gave way into the cellar
    HX0, HX1, HZ0, HZ1, HY = -4.5, -2.5, -3.0, -1.0, -4.0
    r.floor(X0, X1, Z0, HZ0, 0.0)
    r.floor(X0, X1, HZ1, Z1, 0.0)
    r.floor(X0, HX0, HZ0, HZ1, 0.0)
    r.floor(HX1, X1, HZ0, HZ1, 0.0)
    r.ceiling(X0, X1, Z0, Z1, H)
    r.wall((X0, Z0), (X0, Z1), 0.0, H, (1, 0))                       # west
    r.wall((X1, Z1), (X1, Z0), 0.0, H, (-1, 0))                      # east (the hearth stands against it)
    r.wall((X1, Z0), (X0, Z0), 0.0, H, (0, 1))                       # south
    r.wall((X0, Z1), (X1, Z1), 0.0, H, (0, -1), [(4.0, 6.0, 1.6)])   # north, the crawl gap x -1..1, 1.6 m high
    # the alcove under the fallen beams: its floor (trim) is the exit
    AZ = 5.5
    r.floor(-1.0, 1.0, Z1, AZ, 0.0, 'trim')
    r.ceiling(-1.0, 1.0, Z1, AZ, 1.6)
    r.wall((-1.0, Z1), (-1.0, AZ), 0.0, 1.6, (1, 0))
    r.wall((1.0, AZ), (1.0, Z1), 0.0, 1.6, (-1, 0))
    r.wall((-1.0, AZ), (1.0, AZ), 0.0, 1.6, (0, -1))
    for x0, x1, y0, y1 in ((-1.2, 1.2, 1.6, 1.9), (-0.9, -0.6, 0.0, 1.6), (0.6, 0.9, 0.0, 1.6)):
        r.box(x0, x1, y0, y1, Z1 - 0.3, Z1)                          # the gap's broken frame
    # crossbeams, one of them fallen across the room's corner
    for x in (-2.5, 2.5):
        r.box(x - 0.2, x + 0.2, H - 0.4, H, Z0, Z1)
    r.box(-4.8, -0.5, 0.0, 0.35, -3.9, -3.5, solid=True)
    # the hearth: a stone block, a chimney breast up to the ceiling, the spiral stone on its front
    r.box(4.0, X1, 0.0, 1.0, -1.0, 1.0, 'stone', solid=True)
    r.box(4.3, X1, 1.0, H, -0.8, 0.8, 'stone')
    r.quad('emblem', (3.99, 0.1, -0.7), (3.99, 0.1, 0.7), (3.99, 0.9, 0.7), (3.99, 0.9, -0.7),
           [(0, 1), (1, 1), (1, 0), (0, 0)])
    # the Elder's shelf, fallen on its face by the west wall: its back board up, two sides, two shelf boards
    r.box(-4.7, -2.9, 0.35, 0.43, 0.2, 1.2, 'beam', solid=True)
    for z in (0.2, 1.15):
        r.box(-4.7, -2.9, 0.0, 0.35, z, z + 0.05, 'beam', solid=True)
    for x in (-4.2, -3.5):
        r.box(x, x + 0.05, 0.0, 0.35, 0.25, 1.15, 'beam')
    # the hole: an open shaft down through the rock into the cellar's ceiling (R1, joined to this room);
    # splintered boards hang over its rim
    r.wall((HX0, HZ0), (HX0, HZ1), HY, 0.0, (1, 0))
    r.wall((HX1, HZ1), (HX1, HZ0), HY, 0.0, (-1, 0))
    r.wall((HX1, HZ0), (HX0, HZ0), HY, 0.0, (0, 1))
    r.wall((HX0, HZ1), (HX1, HZ1), HY, 0.0, (0, -1))
    for x0, x1, z0, z1 in ((-4.7, -3.9, -3.15, -2.85), (-3.1, -2.3, -1.15, -0.85), (-4.65, -4.35, -2.4, -1.6)):
        r.box(x0, x1, -0.12, 0.04, z0, z1, 'beam')
    return r


def storehouse_cellar():
    r = Room()
    X0, X1, Z0, Z1, Y, H = -8.0, 4.0, -5.0, 5.0, -8.0, -4.0
    r.floor(X0, X1, Z0, Z1, Y)
    # the ceiling, open where the shaft from the Elder's House comes down (x -4.5..-2.5, z -3..-1)
    r.ceiling(X0, X1, Z0, -3.0, H, tile=True)
    r.ceiling(X0, X1, -1.0, Z1, H, tile=True)
    r.ceiling(X0, -4.5, -3.0, -1.0, H, tile=True)
    r.ceiling(-2.5, X1, -3.0, -1.0, H, tile=True)
    r.wall((X0, Z0), (X0, Z1), Y, H, (1, 0))
    r.wall((X1, Z1), (X1, Z0), Y, H, (-1, 0), [(6.5, 9.5, Y + 3.0)])   # the door to R2 at z -3
    r.wall((X1, Z0), (X0, Z0), Y, H, (0, 1), [(8.0, 11.0, Y + 3.0)])   # the door to R3 at x -5.5
    r.wall((X0, Z1), (X1, Z1), Y, H, (0, -1))
    # the ladder up to where the house's trapdoor was: two rails and rungs, ending at the rock
    for z in (0.0, 0.55):
        r.box(-7.95, -7.8, Y, H, z, z + 0.08, solid=False)
    for k in range(1, 12):
        y = Y + k * 0.33
        r.box(-7.95, -7.85, y, y + 0.05, 0.0, 0.63)
    # a storage rack against the west wall, its shelves bare: two uprights each end, three boards
    for z in (-2.6, -1.05):
        for x in (-7.95, -7.6):
            r.box(x, x + 0.05, Y, Y + 2.0, z, z + 0.05, solid=True)
    for y in (Y + 0.5, Y + 1.1, Y + 1.7):
        r.box(-7.95, -7.55, y, y + 0.05, -2.6, -1.0, solid=True)
    # a stack of planks and a fallen post by the south wall
    r.box(-2.0, 1.5, Y, Y + 0.3, -4.8, -4.2, 'beam', solid=True)
    r.box(-1.6, 1.0, Y + 0.3, Y + 0.45, -4.75, -4.3, 'beam')
    r.box(1.5, 3.7, Y, Y + 0.3, 3.9, 4.2, 'beam', solid=True)
    return r


def drying_loft():
    r = Room()
    X0, X1, Z0, Z1, Y, H, LX, LY = 4.0, 14.0, -5.0, 5.0, -8.0, -1.0, 11.0, -5.0
    r.floor(X0, LX, Z0, Z1, Y)
    r.ceiling(X0, X1, Z0, Z1, H, tile=True)
    r.wall((X0, Z0), (X0, Z1), Y, H, (1, 0), [(0.5, 3.5, Y + 3.0)])     # the door from R1 at z -3
    r.wall((X1, Z0), (X1, Z1), LY, H, (-1, 0), [(6.0, 8.0, LY + 2.0)])  # the crack, above the loft
    r.wall((X1, Z0), (X0, Z0), Y, H, (0, 1))
    r.wall((X0, Z1), (X1, Z1), Y, H, (0, -1))
    r.pier(LX, X1, Z0, Z1, Y, LY)
    # the crack's passage: its floor (trim) is the exit
    CX = 15.5
    r.floor(X1, CX, 1.0, 3.0, LY, 'trim')
    r.ceiling(X1, CX, 1.0, 3.0, LY + 2.0, tile=True)
    r.wall((X1, 1.0), (CX, 1.0), LY, LY + 2.0, (0, 1))
    r.wall((CX, 3.0), (X1, 3.0), LY, LY + 2.0, (0, -1))
    r.wall((CX, 1.0), (CX, 3.0), LY, LY + 2.0, (-1, 0))
    # drying poles across the room, nothing left on them
    for z in (-3.0, -1.0, 1.0, 3.0):
        r.box(X0, X1, H - 1.2, H - 1.08, z - 0.06, z + 0.06)
    return r


def ramp(r, material, x0, x1, z0, z1, y_low, y_high, rising):
    """a sloped floor over x0..x1, z0..z1 from y_low up to y_high towards `rising` ('+x', '-x', '+z', '-z')"""
    def y(x, z):
        t = {'+x': (x - x0) / (x1 - x0), '-x': (x1 - x) / (x1 - x0),
             '+z': (z - z0) / (z1 - z0), '-z': (z1 - z) / (z1 - z0)}[rising]
        return y_low + (y_high - y_low) * t
    c = [(x0, z0), (x0, z1), (x1, z1), (x1, z0)]
    r.quad(material, *[(x, y(x, z), z) for x, z in c], [(x / PLANK, z / PLANK) for x, z in c], 'col_stone')


def tide_tunnels():
    r = Room()
    POOL, LEDGE, WATER = -10.0, -8.0, -8.3
    # the passage from the cellar's south door (x -7..-4) down to the chamber
    r.floor(-7.0, -4.0, -10.0, -5.0, LEDGE)
    r.ceiling(-7.0, -4.0, -10.0, -5.0, -5.0, tile=True)
    r.wall((-7.0, -10.0), (-7.0, -5.0), LEDGE, -5.0, (1, 0))
    r.wall((-4.0, -5.0), (-4.0, -10.0), LEDGE, -5.0, (-1, 0))
    # the chamber, x -16..4, z -22..-10: a pool (floor -10, water -8.3) under a 5 m roof
    X0, X1, Z0, Z1, H = -16.0, 4.0, -22.0, -10.0, -3.0
    r.floor(X0, X1, Z0, Z1, POOL)
    r.ceiling(X0, X1, Z0, Z1, H, tile=True)
    r.wall((X0, Z1), (X1, Z1), POOL, H, (0, -1), [(9.0, 12.0, -5.0)])   # north: the passage
    r.wall((X1, Z0), (X0, Z0), POOL, H, (0, 1))                          # south
    r.wall((X1, Z1), (X1, Z0), POOL, H, (-1, 0), [(7.0, 10.0, -5.0)])    # east: the boulder tunnel z -20..-17
    r.wall((X0, Z0), (X0, Z1), POOL, H, (1, 0), [(3.0, 7.0, -5.0)])      # west: the channel to the sea z -19..-15
    # the ledge under the passage and the landing in the south-east, each with a ramp under the water
    r.pier(-9.0, -3.0, -12.5, Z1, POOL, LEDGE)
    ramp(r, 'floor', -9.0, -3.0, -14.5, -12.5, POOL, LEDGE, '+z')
    r.pier(0.0, X1, Z0, -15.0, POOL, LEDGE)
    ramp(r, 'floor', -2.0, 0.0, Z0, -15.0, POOL, LEDGE, '+x')
    # the channel out to the sea: the pool floor rises to a shingle (trim, the exit) at the cave's mouth
    CX = -22.0
    ramp(r, 'floor', -18.5, X0, -19.0, -15.0, POOL, LEDGE, '-x')
    r.floor(CX, -20.8, -19.0, -15.0, LEDGE, 'trim')  # the exit strip: the exit box takes floor triangles by their centre
    r.floor(-20.8, -18.5, -19.0, -15.0, LEDGE, 'trim')
    r.ceiling(CX, X0, -19.0, -15.0, -5.0, tile=True)
    r.wall((X0, -15.0), (CX, -15.0), POOL, -5.0, (0, -1))
    r.wall((CX, -19.0), (X0, -19.0), POOL, -5.0, (0, 1))
    r.wall((CX, -15.0), (CX, -19.0), LEDGE, -5.0, (1, 0))
    # the tunnel on, east of the landing (x 4..10, z -20..-17), blocked by the boulder; the door to R4 at its end
    TX = 10.0
    r.floor(X1, TX, -20.0, -17.0, LEDGE)
    r.ceiling(X1, TX, -20.0, -17.0, -5.0, tile=True)
    r.wall((X1, -17.0), (TX, -17.0), LEDGE, -5.0, (0, -1))
    r.wall((TX, -20.0), (X1, -20.0), LEDGE, -5.0, (0, 1))
    r.wall((TX, -17.0), (TX, -20.0), LEDGE, -5.0, (-1, 0), [(0.0, 3.0, -5.0)])   # the door to R4
    # the wreck: a smashed boat's planks against the landing's south wall, its oars, a broken keel on the shingle
    for x0, x1, top in ((1.0, 1.6, -6.6), (1.8, 2.3, -6.9), (2.6, 3.3, -7.1)):
        sloped(r, 'beam', x0, x1, (top, -21.9), (LEDGE, -20.6))
    r.box(0.5, 3.4, LEDGE, LEDGE + 0.12, -16.4, -16.25, 'beam')
    r.box(0.8, 3.0, LEDGE, LEDGE + 0.08, -15.9, -15.8, 'beam')
    r.box(-21.6, -19.4, LEDGE, LEDGE + 0.3, -18.6, -18.2, 'beam', solid=True)
    r.box(-21.2, -20.0, LEDGE + 0.3, LEDGE + 0.4, -18.5, -18.3, 'beam')
    return r


def glb(room, name, textures=None):
    binary = bytearray()
    views, accessors, meshes, materials, nodes = [], [], [], [], []
    mat_index = {}
    images, tex = [], []

    def view(body):
        binary.extend(b'\0' * (-len(binary) % 4))
        views.append({'buffer': 0, 'byteOffset': len(binary), 'byteLength': len(body)})
        binary.extend(body)
        return len(views) - 1

    def floats(rows, width):
        accessors.append({'bufferView': view(struct.pack('<%df' % (len(rows) * width), *(x for r in rows for x in r))), 'componentType': 5126,
                          'count': len(rows), 'type': 'VEC%d' % width, 'min': [min(r[k] for r in rows) for k in range(width)],
                          'max': [max(r[k] for r in rows) for k in range(width)]})
        return len(accessors) - 1

    def mesh(parts, mesh_name):
        prims = []
        for mname, (pos, nrm, uv, idx) in parts.items():
            p, n, t = floats(pos, 3), floats(nrm, 3), floats(uv, 2)
            accessors.append({'bufferView': view(struct.pack('<%dH' % len(idx), *idx)), 'componentType': 5123, 'count': len(idx), 'type': 'SCALAR'})
            if mname not in mat_index:
                mat_index[mname] = len(materials)
                material = {'name': mname}
                if textures and mname in textures:
                    images.append({'bufferView': view(textures[mname]), 'mimeType': 'image/png'})
                    tex.append({'source': len(images) - 1, 'sampler': 0})
                    material['pbrMetallicRoughness'] = {'baseColorTexture': {'index': len(tex) - 1}, 'metallicFactor': 0.0}
                materials.append(material)
            prims.append({'attributes': {'POSITION': p, 'NORMAL': n, 'TEXCOORD_0': t}, 'indices': len(accessors) - 1, 'material': mat_index[mname]})
        meshes.append({'name': mesh_name, 'primitives': prims})
        nodes.append({'mesh': len(meshes) - 1, 'name': mesh_name})

    mesh(room.parts, name)
    if room.col:
        mesh(room.col, name + '_col')
    doc = {'asset': {'version': '2.0', 'generator': 'Keepers of Greatfish rooms, MPL-2.0'}, 'scene': 0, 'scenes': [{'nodes': list(range(len(nodes)))}],
           'nodes': nodes, 'meshes': meshes, 'materials': materials,
           'buffers': [{'byteLength': len(binary)}], 'bufferViews': views, 'accessors': accessors}
    if images:
        doc.update(images=images, textures=tex, samplers=[{'magFilter': 9729, 'minFilter': 9729, 'wrapS': 10497, 'wrapT': 10497}])
    text = json.dumps(doc, separators=(',', ':')).encode()
    text += b' ' * (-len(text) % 4)
    binary.extend(b'\0' * (-len(binary) % 4))
    body = struct.pack('<I4s', len(text), b'JSON') + text + struct.pack('<I4s', len(binary), b'BIN\0') + bytes(binary)
    return b'glTF' + struct.pack('<II', 2, 12 + len(body)) + body



def sloped(r, material, x0, x1, front, back, thickness=0.08):
    """a plank slab from front (y, z) to back (y, z) across x0..x1, its top and bottom faces"""
    (yf, zf), (yb, zb) = front, back
    u = math.hypot(yb - yf, zb - zf) / BEAM_TILE
    r.quad(material, (x0, yf, zf), (x0, yb, zb), (x1, yb, zb), (x1, yf, zf), [(0, 0), (0, u), (1, u), (1, 0)])  # top, facing up
    t = thickness
    r.quad(material, (x0, yf - t, zf), (x1, yf - t, zf), (x1, yb - t, zb), (x0, yb - t, zb), [(0, 0), (1, 0), (1, u), (0, u)])


def house_front():
    r = Room()
    STONE, PLANK_M, BOARD = 'iwa_base_v', 'kowarewd_v', 'kowasare_wd_v'
    T = 0.25  # the threshold's top
    r.box(-1.5, 1.5, 0.0, T, -0.5, 0.45, STONE)
    r.quad(STONE, (-1.5, T, -0.5), (-1.5, T, 0.45), (1.5, T, 0.45), (1.5, T, -0.5), [(0, 0), (0, 1), (2, 1), (2, 0)], 'col_stone')
    r.box(-1.5, -0.7, T, 2.4, 0.0, 0.45, PLANK_M, solid=True)    # the left wall, whole
    r.box(0.7, 1.5, T, 1.7, 0.0, 0.45, PLANK_M, solid=True)      # the right wall, broken off
    r.box(0.9, 1.4, 1.7, 1.9, 0.05, 0.4, BOARD)                  # its splintered top
    for x in (-0.75, 0.6):
        r.box(x, x + 0.15, T, 2.3, -0.17, 0.07, PLANK_M, solid=True)   # the door posts
    r.box(-0.95, 0.75, 2.1, 2.35, -0.2, 0.1, PLANK_M)            # the lintel, its right end gone
    sloped(r, BOARD, -1.5, -0.2, (2.4, -0.35), (2.75, 0.45))      # what is left of the roof
    sloped(r, BOARD, 0.1, 0.9, (2.35, -0.3), (2.15, 0.45))
    # the darkness behind the doorway, and its collision so the hill seems to go on
    r.quad('dark', (0.7, T, 0.4), (-0.7, T, 0.4), (-0.7, 2.1, 0.4), (0.7, 2.1, 0.4), [(0, 0), (1, 0), (1, 1), (0, 1)], 'col_wall')
    r.quad('dark', (-0.7, 2.1, 0.05), (0.7, 2.1, 0.05), (0.7, 2.1, 0.4), (-0.7, 2.1, 0.4), [(0, 0), (1, 0), (1, 1), (0, 1)])  # facing down
    return r


def png(width, height, rgb):
    """a flat-colour RGB PNG"""
    raw = b''.join(b'\0' + bytes(rgb) * width for _ in range(height))

    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def rock(r, material, x0, x1, y0, y1, z0, z1, seed, jitter=0.25, surface='col_stone'):
    """a rough rock: a box whose eight corners are pushed about by up to `jitter` of its size (the same every
    run), textured by its faces' own size so the texture keeps its scale"""
    rnd = (seed * 7919 + 104729) % 2147483647

    def j(span):
        nonlocal rnd
        rnd = (rnd * 48271) % 2147483647
        return (rnd / 2147483647 - 0.5) * 2 * jitter * span

    sx, sy, sz = x1 - x0, y1 - y0, z1 - z0
    c = {(i, k, l): ((x1 if i else x0) + j(sx), (y1 if k else y0) + (j(sy) if k else 0.0), (z1 if l else z0) + j(sz))
         for i in (0, 1) for k in (0, 1) for l in (0, 1)}
    faces = [((0, 1, 0), (0, 1, 1), (1, 1, 1), (1, 1, 0)),   # top
             ((0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)),   # +z
             ((1, 0, 0), (0, 0, 0), (0, 1, 0), (1, 1, 0)),   # -z
             ((1, 0, 1), (1, 0, 0), (1, 1, 0), (1, 1, 1)),   # +x
             ((0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0))]   # -x
    for f in faces:
        p = [c[k] for k in f]
        w = math.dist(p[0], p[1]) / 2.0
        h = math.dist(p[0], p[3]) / 2.0
        r.quad(material, p[0], p[1], p[2], p[3], [(0, h), (w, h), (w, 0), (0, 0)], surface)


def sea_cave_mouth():
    """the sea cave's mouth at a cliff foot: rough rocks heaped round a dark opening 2 m wide, its sill just
    above the water (it must not reach into it, nor stand in the way of the island's walking routes, which run
    along most of the cliff feet: the north-west rock's south face is clear). Origin at the opening's back at
    the sill; it faces +x (out to sea)."""
    r = Room()
    ROCK = 'iwa_base_v'
    # it keeps within 0.6 m of the cliff, 1.7 m to each side and 2.9 m up: the route in front needs the rest
    rock(r, ROCK, 0.05, 0.5, 0.0, 2.3, -1.55, -0.95, 1, 0.2)       # the left side
    rock(r, ROCK, 0.05, 0.45, 0.0, 1.2, -1.2, -0.85, 2, 0.12)       # a stone at its foot
    rock(r, ROCK, 0.05, 0.5, 0.0, 2.4, 0.95, 1.55, 3, 0.2)          # the right side
    rock(r, ROCK, 0.05, 0.45, 0.0, 0.8, 0.85, 1.2, 4, 0.12)
    rock(r, ROCK, 0.05, 0.5, 2.0, 2.6, -1.55, 0.1, 5, 0.15)         # the lintel, in two stones
    rock(r, ROCK, 0.05, 0.5, 2.05, 2.7, -0.1, 1.55, 6, 0.15)
    r.quad('dark', (0.02, 0.0, 1.0), (0.02, 0.0, -1.0), (0.02, 2.1, -1.0), (0.02, 2.1, 1.0),
           [(0, 1), (1, 1), (1, 0), (0, 0)], 'col_wall')
    return r


def water_sheet():
    """the tunnels' sea water: a 4 x 4 m sheet (scaled to the pool, a scale is at most 10) and its col_water"""
    r = Room()
    r.quad('water', (-2.0, 0.0, -2.0), (-2.0, 0.0, 2.0), (2.0, 0.0, 2.0), (2.0, 0.0, -2.0),
           [(0, 0), (0, 8), (8, 8), (8, 0)], 'col_water')
    return r


def water_png():
    """our own sea water: a dark sea green (the cave's blue light turns it to Greatfish's storm teal) with soft
    ripples, 64 x 64"""
    rows = []
    for y in range(64):
        row = bytearray([0])
        for x in range(64):
            a, b = 2 * math.pi * x / 64, 2 * math.pi * y / 64
            v = 0.5 + 0.25 * math.sin(3 * a + math.sin(2 * b) * 1.5) + 0.25 * math.sin(2 * b + math.sin(a) * 2.0)
            row += bytes((int(14 + 14 * v), int(58 + 30 * v), int(46 + 22 * v)))
        rows.append(bytes(row))
    raw = b''.join(rows)

    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 64, 64, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def pool_room(r, X0, X1, Z0, Z1, PX0, PX1, PZ0, PZ1, F, P):
    """a floor at F over X0..X1, Z0..Z1 round a sunken pool PX0..PX1, PZ0..PZ1 (its floor at P)"""
    r.floor(X0, X1, PZ1, Z1, F)
    r.floor(X0, X1, Z0, PZ0, F)
    r.floor(X0, PX0, PZ0, PZ1, F)
    r.floor(PX1, X1, PZ0, PZ1, F)
    r.floor(PX0, PX1, PZ0, PZ1, P)
    r.wall((PX0, PZ1), (PX1, PZ1), P, F, (0, -1))
    r.wall((PX1, PZ0), (PX0, PZ0), P, F, (0, 1))
    r.wall((PX0, PZ0), (PX0, PZ1), P, F, (1, 0))
    r.wall((PX1, PZ1), (PX1, PZ0), P, F, (-1, 0))


def keepers_shrine():
    """R4, x 10..28, z -28..-10, floor -8, 7 m high: a carved hall round Jabun's old pool (x 15..23, z -23..-15,
    water -8.3). Doors: west (z -20..-17) from R3's boulder tunnel, south (x 12.5..15.5) to R5 (small key), east
    (z -20.5..-17.5) to R6, behind the chime's slab. The mural is a model on the north wall."""
    r = Room()
    F, P, C = -8.0, -10.5, -1.0
    X0, X1, Z0, Z1 = 10.0, 28.0, -28.0, -10.0
    pool_room(r, X0, X1, Z0, Z1, 15.0, 23.0, -23.0, -15.0, F, P)
    r.ceiling(X0, X1, Z0, Z1, C, tile=True)
    r.wall((X0, Z1), (X1, Z1), F, C, (0, -1))                              # north: the mural
    r.wall((X1, Z0), (X0, Z0), F, C, (0, 1), [(12.5, 15.5, -5.0)])         # south: the key door at x 14
    r.wall((X0, Z0), (X0, Z1), F, C, (1, 0), [(8.0, 11.0, -5.0)])          # west: from R3
    r.wall((X1, Z1), (X1, Z0), F, C, (-1, 0), [(7.5, 10.5, -5.0)])         # east: to R6
    for x, z in ((12.0, -12.0), (26.0, -12.0), (12.0, -25.0), (26.0, -25.0)):   # carved pillars
        r.box(x - 0.4, x + 0.4, F, C, z - 0.4, z + 0.4, 'carving', solid='col_stone')
        r.box(x - 0.55, x + 0.55, F, F + 0.3, z - 0.55, z + 0.55, 'trim', solid='col_stone')
    for x0, x1, z0, z1 in ((10.0, 10.25, -20.3, -16.7), (27.75, 28.0, -20.8, -17.2)):   # door frames
        r.box(x0, x1, -5.0, -4.6, z0, z1, 'carving')
    r.box(12.2, 15.8, -5.0, -4.6, -28.0, -27.75, 'carving')
    return r


def offering_hall():
    """R5, x 8..20, z -40..-28, floor -8, 5 m high: the basin in the middle, five empty hooks on the east wall,
    and in the south wall an alcove (x 12..16, z -43..-40) that the charm slab closes, with the heart container"""
    r = Room()
    F, C, A = -8.0, -3.0, -4.5
    X0, X1, Z0, Z1 = 8.0, 20.0, -40.0, -28.0
    r.floor(X0, X1, Z0, Z1, F)
    r.ceiling(X0, X1, Z0, Z1, C, tile=True)
    r.wall((X0, Z1), (X1, Z1), F, C, (0, -1), [(4.5, 7.5, -5.0)])          # north: the key door from R4
    r.wall((X1, Z0), (X0, Z0), F, C, (0, 1), [(4.3, 7.7, A)])              # south: the alcove, 3.4 m (the slab is 3.6)
    r.wall((X0, Z0), (X0, Z1), F, C, (1, 0))
    r.wall((X1, Z1), (X1, Z0), F, C, (-1, 0))
    r.floor(12.0, 16.0, -43.0, Z0, F, 'trim')
    r.ceiling(12.0, 16.0, -43.0, Z0, A, tile=True)
    r.wall((12.0, Z0), (12.0, -43.0), F, A, (1, 0))
    r.wall((16.0, -43.0), (16.0, Z0), F, A, (-1, 0))
    r.wall((16.0, -43.0), (12.0, -43.0), F, A, (0, 1))
    for x0, x1 in ((11.9, 12.3), (15.7, 16.1)):                            # the alcove's carved frame
        r.box(x0, x1, F, A, -40.0, -39.75, 'carving')
    r.box(11.9, 16.1, A, A + 0.4, -40.0, -39.75, "carving")
    for k in range(5):                                                     # the hooks, all bare
        z = -31.0 - k * 1.5
        r.box(19.7, 20.0, -6.5, -6.42, z - 0.05, z + 0.05, 'beam')
        r.box(19.7, 19.78, -6.7, -6.42, z - 0.05, z + 0.05, 'beam')
    r.box(19.85, 20.0, -6.2, -6.0, -37.6, -30.4, 'carving')                # the board they hang from
    return r


def jabuns_chamber():
    """R6, x 28..50, z -32..-6, floor -8, 8 m high, in the rock of Jabun's cave: the great pool (x 32..46,
    z -28..-10, water -8.3) worn smooth, the altar and tablet on the east rim, the return warp's pad in the
    north-east corner. The door from R4 is in the west wall (z -20.5..-17.5)."""
    r = Room()
    F, P, C = -8.0, -11.0, 0.0
    X0, X1, Z0, Z1 = 28.0, 50.0, -32.0, -6.0
    pool_room(r, X0, X1, Z0, Z1, 32.0, 46.0, -28.0, -10.0, F, P)
    r.ceiling(X0, X1, Z0, Z1, C, tile=True, size=8.0)   # Jabun's rock repeats its light streaks: tile it large
    r.wall((X0, Z1), (X1, Z1), F, C, (0, -1))
    r.wall((X1, Z0), (X0, Z0), F, C, (0, 1))
    r.wall((X0, Z0), (X0, Z1), F, C, (1, 0), [(11.5, 14.5, -5.0)])
    r.wall((X1, Z1), (X1, Z0), F, C, (-1, 0))
    for k, (x0, x1, z0, z1, top) in enumerate(((28.0, 29.6, -32.0, -29.5, -5.5), (48.3, 50.0, -32.0, -28.8, -4.8),
                                              (28.0, 29.4, -8.2, -6.0, -6.0), (40.0, 43.0, -32.0, -30.6, -6.4),
                                              (33.0, 36.0, -7.3, -6.0, -6.8))):
        rock(r, 'wall', x0, x1, F - 0.1, top, z0, z1, 20 + k, 0.15)          # rock worn smooth along the walls
    r.box(47.0, 49.0, F, F + 0.1, -9.0, -7.0, 'trim', solid='col_stone')   # the warp's pad
    return r


def raster(w, h, f):
    """an RGB or RGBA PNG of w x h whose pixel (x, y) is f(x, y)"""
    rows, alpha = [], len(f(0, 0)) == 4
    for y in range(h):
        row = bytearray([0])
        for x in range(w):
            row += bytes(max(0, min(255, int(c))) for c in f(x, y))
        rows.append(bytes(row))

    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6 if alpha else 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b''))


def grain(x, y, period):
    """a smooth tileable value between 0 and 1"""
    a, b = 2 * math.pi * x / period, 2 * math.pi * y / period
    return 0.5 + 0.2 * math.sin(3 * a + 2 * math.sin(2 * b)) + 0.15 * math.sin(5 * b + math.sin(3 * a)) \
        + 0.15 * math.sin(7 * a + 11 * b)


def stone_rgb(x, y, period=64):
    g = grain(x, y, period)
    return (78 + 50 * g, 84 + 50 * g, 92 + 46 * g)


def fish_shape(u, v):
    """inside a fish (body an ellipse, a forked tail) in a unit box: 2 for the outline, 1 inside, 0 outside"""
    d = ((u - 0.42) / 0.3) ** 2 + ((v - 0.5) / 0.24) ** 2
    t = u > 0.68 and abs(v - 0.5) < (u - 0.68) * 1.3 and u < 0.92
    if 0.8 < d < 1.0 or (t and (abs(abs(v - 0.5) - (u - 0.68) * 1.3) < 0.03 or u > 0.89)):
        return 2
    if d <= 0.8 or t:
        return 1
    return 0


def carved_png():
    """a standing stone's face, 64 x 128: a fish cut into the stone above three wave lines"""
    def f(x, y):
        c = stone_rgb(x, y)
        u, v = x / 64, y / 128
        k = fish_shape((u - 0.1) / 0.8, (v - 0.12) / 0.4) if 0.1 <= u <= 0.9 and 0.12 <= v <= 0.52 else 0
        wave = any(abs(v - (0.64 + 0.09 * i) - 0.02 * math.sin(u * 2 * math.pi * 2)) < 0.012 for i in range(3))
        eye = (u - 0.33) ** 2 + ((v - 0.31) * 0.5) ** 2 < 0.0012
        if k == 2 or wave or eye:
            return tuple(0.45 * a for a in c)
        if k == 1:
            return tuple(0.8 * a for a in c)
        return c
    return raster(64, 128, f)


def mural_png():
    """the shrine's mural, 512 x 256, painted on plaster: three fish with the rising, the high and the setting
    sun; under them the Great Fish swims through a tunnel under the sea to a small island with one tree"""
    sky, sea, deep, ink, sun = (196, 184, 150), (70, 112, 120), (40, 72, 84), (36, 30, 26), (206, 132, 52)

    def f(x, y):
        u, v = x / 512, y / 256
        g = grain(x, y, 128)
        base = sky if v < 0.5 else (sea if v < 0.62 else deep)
        c = [a * (0.9 + 0.15 * g) for a in base]
        if abs(v - 0.5) < 0.006 or u < 0.012 or u > 0.988 or v < 0.02 or v > 0.98:
            return ink
        for i in range(3):                                    # dawn, noon, dusk: a fish and its sun
            cx = 0.15 + 0.25 * i
            sx, sy = (cx, 0.1) if i == 1 else (cx + (-0.05 if i == 0 else 0.05), 0.5)
            if (u - sx) ** 2 * 4 + (v - sy) ** 2 < 0.006 and v < 0.495:
                return sun
            fu, fv = (u - cx + 0.08) / 0.16, (v - 0.2) / 0.2
            if 0 <= fu <= 1 and 0 <= fv <= 1:
                k = fish_shape(fu if i < 2 else 1 - fu, fv)
                if k == 2:
                    return ink
                if k == 1:
                    return (120, 140, 150)
        if 0.5 < v < 0.98:                                    # the tunnel under the sea and the Great Fish in it
            t = abs(v - 0.8 - 0.05 * math.sin(u * 6)) < 0.07 and 0.08 < u < 0.86
            if t and abs(abs(v - 0.8 - 0.05 * math.sin(u * 6)) - 0.07) < 0.008:
                return ink
            fu, fv = (u - 0.22) / 0.42, (v - 0.68) / 0.24
            if 0 <= fu <= 1 and 0 <= fv <= 1:
                k = fish_shape(fu, fv)
                if k == 2:
                    return ink
                if k == 1:
                    return (150, 120, 96)
            if t:
                return [a * 0.7 for a in c]
        isl = (u - 0.88) ** 2 / 0.004 + (v - 0.52) ** 2 / 0.002 < 1 and v < 0.53
        trunk = abs(u - 0.88) < 0.004 and 0.36 < v < 0.5
        crown = (u - 0.88) ** 2 * 4 + (v - 0.34) ** 2 < 0.0016
        if isl:
            return (150, 130, 90)
        if trunk:
            return ink
        if crown:
            return (70, 110, 60)
        return c
    return raster(512, 256, f)


def seal_png():
    """the Keeper's Seal's face, 64 x 64: a ring and the Great Fish on sea-green stone"""
    def f(x, y):
        u, v = x / 64, y / 64
        r = math.hypot(u - 0.5, v - 0.5)
        c = (60 + 40 * grain(x, y, 64), 120 + 40 * grain(x, y, 64), 110 + 30 * grain(x, y, 64))
        if 0.4 < r < 0.46:
            return (200, 170, 80)
        k = fish_shape((u - 0.15) / 0.7, (v - 0.25) / 0.5) if 0.15 <= u <= 0.85 and 0.25 <= v <= 0.75 else 0
        if k:
            return (200, 170, 80) if k == 2 else (230, 210, 140)
        return c
    return raster(64, 64, f)


def charm_icon():
    """the Keeper's Charm's 128 x 128 icon (RGBA): a small blue-green stone fish on a cord"""
    def f(x, y):
        u, v = x / 128, y / 128
        if abs(u - 0.5) < 0.012 and v < 0.32 or abs(math.hypot(u - 0.5, v - 0.3) - 0.04) < 0.01:
            return (120, 80, 40, 255)
        k = fish_shape((u - 0.12) / 0.76, (v - 0.32) / 0.5) if 0.12 <= u <= 0.88 and 0.32 <= v <= 0.82 else 0
        if k == 2:
            return (20, 40, 44, 255)
        if k == 1:
            g = grain(x, y, 128)
            return (70 + 40 * g, 150 + 40 * g, 140 + 30 * g, 255)
        return (0, 0, 0, 0)
    return raster(128, 128, f)


def seal_icon():
    """the Keeper's Seal's 128 x 128 icon (RGBA): its face, round"""
    def f(x, y):
        u, v = x / 128, y / 128
        r = math.hypot(u - 0.5, v - 0.5)
        if r > 0.47:
            return (0, 0, 0, 0)
        if r > 0.44:
            return (40, 60, 56, 255)
        g = grain(x, y, 128)
        if 0.36 < r < 0.41:
            return (200, 170, 80, 255)
        k = fish_shape((u - 0.18) / 0.64, (v - 0.28) / 0.44) if 0.18 <= u <= 0.82 and 0.28 <= v <= 0.72 else 0
        if k:
            return (170, 140, 60, 255) if k == 2 else (230, 210, 140, 255)
        return (60 + 40 * g, 120 + 40 * g, 110 + 30 * g, 255)
    return raster(128, 128, f)


def standing_stone():
    """a Keeper's standing stone, 0.7 m wide, 1.3 m high: a grave, a chime stone, the tablet. The fish is cut
    in its +z face; origin at its foot"""
    r = Room()
    w, h, d, top = 0.35, 1.3, 0.18, 0.28
    r.box(-w, w, 0.0, h - 0.12, -d, d, 'stone', solid='col_stone')
    for i in range(6):                                                    # a rounded top
        a0, a1 = math.pi * i / 6, math.pi * (i + 1) / 6
        p = lambda a, z: (w * math.cos(a), h - 0.12 + 0.12 * math.sin(a) * 1.0 + 0.0, z)
        r.quad('stone', p(a1, -d), p(a1, d), p(a0, d), p(a0, -d), [(0, 0), (0, 1), (1, 1), (1, 0)])
    r.quad('carved', (-w, 0.05, d + 0.005), (w, 0.05, d + 0.005), (w, h - 0.15, d + 0.005), (-w, h - 0.15, d + 0.005),
           [(0, 1), (1, 1), (1, 0), (0, 0)])
    return r


def slab():
    """the slab that closes a way (the chime's door, the heart container's alcove): 3.6 x 3.6 m, 0.4 m thick,
    origin at its foot; its own collision"""
    r = Room()
    r.box(-1.8, 1.8, 0.0, 3.6, -0.2, 0.2, 'stone', solid='col_stone')
    for x in (-1.0, 0.0, 1.0):                                            # the carved fish on both faces
        for z in (0.205, -0.205):
            q = [(x - 0.4, 1.4, z), (x + 0.4, 1.4, z), (x + 0.4, 2.2, z), (x - 0.4, 2.2, z)]
            uv = [(0, 0.52), (1, 0.52), (1, 0.12), (0, 0.12)]
            if z < 0:
                q, uv = q[::-1], uv[::-1]
            r.quad('carved', *q, uv)
    return r


def altar():
    """an altar or a basin: a stone block 1.2 x 0.9 m with a wider top, origin at its foot"""
    r = Room()
    r.box(-0.55, 0.55, 0.0, 0.85, -0.4, 0.4, 'stone', solid='col_stone')
    r.box(-0.7, 0.7, 0.85, 1.0, -0.5, 0.5, 'stone', solid='col_stone')
    r.box(-0.62, 0.62, 1.0, 1.05, -0.42, -0.36, 'stone')
    r.box(-0.62, 0.62, 1.0, 1.05, 0.36, 0.42, 'stone')
    return r


def seal_model():
    """the Keeper's Seal, held up: a stone disc 0.34 m across, upright, its grip (the origin) under it"""
    r = Room()
    n, rad, t, cy = 16, 0.17, 0.03, 0.2
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        p = lambda a, z: (rad * math.sin(a), cy + rad * math.cos(a), z)
        r.quad('seal', (0, cy, t), p(a0, t), p(a1, t), p(a1, t),
               [(0.5, 0.5), (0.5 + 0.5 * math.sin(a0), 0.5 - 0.5 * math.cos(a0)), (0.5 + 0.5 * math.sin(a1), 0.5 - 0.5 * math.cos(a1))] * 1 + [(0, 0)])
        r.quad('seal', (0, cy, -t), p(a1, -t), p(a0, -t), p(a0, -t),
               [(0.5, 0.5), (0.5 + 0.5 * math.sin(a1), 0.5 - 0.5 * math.cos(a1)), (0.5 + 0.5 * math.sin(a0), 0.5 - 0.5 * math.cos(a0))] + [(0, 0)])
        r.quad('stone', p(a0, -t), p(a0, t), p(a1, t), p(a1, -t), [(0, 0), (0, 0.1), (0.1, 0.1), (0.1, 0)])
    return r


def mural():
    """the shrine's mural, 6 x 3 m, in a stone frame on the wall it hangs on; it faces -z, origin at its
    foot's middle on the wall"""
    r = Room()
    z = -0.06
    r.quad('mural', (3.0, 1.2, z), (-3.0, 1.2, z), (-3.0, 4.2, z), (3.0, 4.2, z), [(0, 1), (1, 1), (1, 0), (0, 0)])
    for x0, x1, y0, y1 in ((-3.2, 3.2, 1.0, 1.2), (-3.2, 3.2, 4.2, 4.4), (-3.2, -3.0, 1.2, 4.2), (3.0, 3.2, 1.2, 4.2)):
        r.box(x0, x1, y0, y1, -0.15, 0.0, 'stone')
    return r


ROOMS = {'elders_house': elders_house, 'storehouse_cellar': storehouse_cellar, 'drying_loft': drying_loft,
         'tide_tunnels': tide_tunnels, 'keepers_shrine': keepers_shrine, 'offering_hall': offering_hall,
         'jabuns_chamber': jabuns_chamber}

if __name__ == '__main__':
    here = Path(__file__).parent
    for rname, make in ROOMS.items():
        (here / (rname + '.glb')).write_bytes(glb(make(), rname))
    (here / 'house_front.glb').write_bytes(glb(house_front(), 'house_front', {'dark': png(64, 8, (8, 8, 10))}))
    (here / 'sea_cave_mouth.glb').write_bytes(glb(sea_cave_mouth(), 'sea_cave_mouth', {'dark': png(64, 8, (8, 8, 10))}))
    (here / 'water.glb').write_bytes(glb(water_sheet(), 'water', {'water': water_png()}))
    stone = raster(64, 64, stone_rgb)
    (here / 'stone.glb').write_bytes(glb(standing_stone(), 'stone', {'stone': stone, 'carved': carved_png()}))
    (here / 'slab.glb').write_bytes(glb(slab(), 'slab', {'stone': stone, 'carved': carved_png()}))
    (here / 'altar.glb').write_bytes(glb(altar(), 'altar', {'stone': stone}))
    (here / 'seal.glb').write_bytes(glb(seal_model(), 'seal', {'seal': seal_png(), 'stone': stone}))
    (here / 'mural.glb').write_bytes(glb(mural(), 'mural', {'mural': mural_png(), 'stone': stone}))
    (here / 'keeper_charm.png').write_bytes(charm_icon())
    (here / 'keeper_seal.png').write_bytes(seal_icon())
