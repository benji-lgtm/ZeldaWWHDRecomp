#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Write the room models of the Ghost Ship dungeon (docs/ghost-ship-dungeon.md); no external assets.

Units: metres in this file, 1 m = 100 game units. x runs along the ship (stern -x, bow +x), z across it, y up.
Each room is drawn with the materials floor, wall, ceiling, beam and trim, which the manifest maps to the
Ghost Ship hold's own kit materials (PShip room 2), and has a collision mesh "<room>_col" with the surfaces
col_wood (decks) and col_wall (walls, ceiling).

Rooms so far (milestone 5, Act 1), in the stage's coordinates (the rooms share them and must not overlap):
  gun_deck (R0): x -15..15, z -7..7, floor y 0, 6 m high, crossbeams under the ceiling; the sounding well
  (x 3..7, z -2..2, 4 m deep) with a net; an alcove in the north wall (x -1.5..1.5, z 7..8.5), whose floor is
  the exit back up into the hold; a doorway in the bow wall (the small-key door to R1) and one in the south
  wall to the stairwell, which runs down along -x (z -10..-7) to a landing at y -8 and the door into R2.
  crew_quarters (R1): x 15..31, z -6..6, floor y 0, bunks along both long walls, a well (x 21..25, z -2..2).
  cargo_hold (R2): x -17..15, z -30..-10, floor y -14, ceiling 6; four galleries at y -8 (N, W, S, E), each
  with a kerb 1 m wide at y -8.4 on its water side (the hold's water stands at y -8.3); nets from the N and W
  kerbs down to the floor; the crane platform (x -17..-9, z -30..-22, top y -2).
  pump_room (R3): x -29..-17, z -26..-14, floor y -8, 4 m high; the sump (x -27..-18, z -26..-23, bottom y
  -12) with a ramp down along +x; an alcove (x -29..-27, z -26..-23) at y -8.4 that only the water reaches.
  hold_water: the hold's water sheet, with the galleries and the crane platform cut out."""
import json
import math
import struct
from pathlib import Path

PLANK = 2.0   # floor: one plank band across 2 m (u 0..1), repeating every 2 m along it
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

    def ceiling(self, x0, x1, z0, z1, y):
        self.quad('ceiling', (x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1),
                  [(x0 / WALL_TILE, 0.02), (x1 / WALL_TILE, 0.02), (x1 / WALL_TILE, 0.98), (x0 / WALL_TILE, 0.98)], 'col_wall')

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
        surface = 'col_wood' if solid else None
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

    def net(self, a, b, y0, y1):
        """a cargo net (col_climb) between the (x, z) points a and b, from y0 to y1, its side ropes at both ends;
        it faces (and Link climbs it from) the side to the right of a -> b seen from above, i.e. (b - a) x up"""
        self.quad('beam', (a[0], y0, a[1]), (b[0], y0, b[1]), (b[0], y1, b[1]), (a[0], y1, a[1]),
                  [(0, 0), (1, 0), (1, (y1 - y0) / 2), (0, (y1 - y0) / 2)], 'col_climb')
        for x, z in (a, b):
            self.box(x - 0.05, x + 0.05, y0, y1 + 0.3, z - 0.05, z + 0.05)

    def well(self, x0, x1, z0, z1, bottom):
        """a well cut into a deck at y 0 (the deck around it is drawn by the caller), a net on its north wall"""
        self.floor(x0, x1, z0, z1, bottom)
        self.wall((x0, z1), (x1, z1), bottom, 0.0, (0, -1), [(1.0, x1 - x0 - 1.0, 0.0)])  # open behind the net
        self.wall((x1, z0), (x0, z0), bottom, 0.0, (0, 1))
        self.wall((x0, z0), (x0, z1), bottom, 0.0, (1, 0))
        self.wall((x1, z1), (x1, z0), bottom, 0.0, (-1, 0))
        self.net((x1 - 1, z1), (x0 + 1, z1), bottom, 0.0)  # facing into the well: collision is one-sided
        # a closed recess 1 m deep behind the net (the deck covers it), as the hollow kerbs of the hold
        self.wall((x0 + 1, z1 + 1), (x1 - 1, z1 + 1), bottom, 0.0, (0, -1))
        self.wall((x0 + 1, z1), (x0 + 1, z1 + 1), bottom, 0.0, (1, 0))
        self.wall((x1 - 1, z1 + 1), (x1 - 1, z1), bottom, 0.0, (-1, 0))
        self.floor(x0 + 1, x1 - 1, z1, z1 + 1, bottom)


def gun_deck():
    r = Room()
    X0, X1, Z0, Z1, H = -15.0, 15.0, -7.0, 7.0, 6.0
    # the sounding well (x 3..7, z -2..2, 4 m deep: a chest needs about 3 m clear above it, water included): it fills and empties with the hold (the Tide); a net on its
    # north wall climbs out when it is dry
    WX0, WX1, WZ0, WZ1, WY = 3.0, 7.0, -2.0, 2.0, -4.0
    for x0, x1, z0, z1 in ((X0, WX0, Z0, Z1), (WX1, X1, Z0, Z1), (WX0, WX1, Z0, WZ0), (WX0, WX1, WZ1, Z1)):
        r.floor(x0, x1, z0, z1, 0.0)
    r.well(WX0, WX1, WZ0, WZ1, WY)
    r.ceiling(X0, X1, Z0, Z1, H)
    r.wall((X0, Z0), (X0, Z1), 0.0, H, (1, 0))            # stern
    r.wall((X1, Z1), (X1, Z0), 0.0, H, (-1, 0), [(5.5, 8.5, 3.0)])  # bow, the small-key door to R1
    r.wall((X1, Z0), (X0, Z0), 0.0, H, (0, 1), [(3.0, 6.0, 3.0)])  # south, the way to the stairs (x 9..12)
    # the stairwell (z -10..-7): a landing at y 0 (x 9..12), stairs down along -x to x -4, a landing at y -8
    # (x -7..-4) and the doorway into R2 in its south wall
    SZ0, SZ1 = -10.0, Z0
    r.floor(9.0, 12.0, SZ0, SZ1, 0.0)
    ramp(r, -4.0, -8.0, 9.0, 0.0, SZ0, SZ1, 26)
    r.floor(-7.0, -4.0, SZ0, SZ1, -8.0)
    r.ceiling(-7.0, 12.0, SZ0, SZ1, 3.0)
    r.wall((-7.0, SZ1), (9.0, SZ1), -8.0, 3.0, (0, -1))
    r.wall((12.0, SZ0), (-7.0, SZ0), -8.0, 3.0, (0, 1), [(16.0, 19.0, -5.0)])
    r.wall((12.0, SZ1), (12.0, SZ0), 0.0, 3.0, (-1, 0))
    r.wall((-7.0, SZ0), (-7.0, SZ1), -8.0, 3.0, (1, 0))
    r.wall((X0, Z1), (X1, Z1), 0.0, H, (0, -1), [((X1 - X0) / 2 - 1.5, (X1 - X0) / 2 + 1.5, 3.0)])  # north, alcove
    # the alcove (x -1.5..1.5, z 7..8.5): its floor is the exit, a rope ladder of two posts at its back
    r.floor(-1.5, 1.5, Z1, 8.5, 0.0, 'trim')
    r.ceiling(-1.5, 1.5, Z1, 8.5, 3.0)
    r.wall((-1.5, Z1), (-1.5, 8.5), 0.0, 3.0, (1, 0))
    r.wall((1.5, 8.5), (1.5, Z1), 0.0, 3.0, (-1, 0))
    r.wall((-1.5, 8.5), (1.5, 8.5), 0.0, 3.0, (0, -1))
    for x in (-0.6, 0.6):
        r.box(x - 0.08, x + 0.08, 0.0, 3.0, 8.2, 8.36)
    # crossbeams under the ceiling and their posts along the walls
    for x in (-10.0, -5.0, 0.0, 5.0, 10.0):
        r.box(x - 0.25, x + 0.25, H - 0.5, H, Z0, Z1)
        for z in (Z0 + 0.25, Z1 - 0.25):
            if x == 0.0 and z > 0:
                continue  # the alcove
            r.box(x - 0.25, x + 0.25, 0.0, H - 0.5, z - 0.25, z + 0.25, solid=True)
    return r


def ramp(r, x_low, y_low, x_high, y_high, z0, z1, steps):
    """stairs climbing along +x: visible treads and risers, a smooth ramp as collision"""
    run, rise = (x_high - x_low) / steps, (y_high - y_low) / steps
    for i in range(steps):
        x, y = x_low + i * run, y_low + i * rise
        r.quad('floor', (x, y + rise, z0), (x, y + rise, z1), (x + run, y + rise, z1), (x + run, y + rise, z0),
               [(0, 0), (1, 0), (1, run / PLANK), (0, run / PLANK)])
        r.quad('trim', (x, y, z0), (x, y, z1), (x, y + rise, z1), (x, y + rise, z0), [(0, 0), (1, 0), (1, 0.1), (0, 0.1)])
    r.quad(None, (x_low, y_low, z0), (x_low, y_low, z1), (x_high, y_high, z1), (x_high, y_high, z0),
           [(0, 0)] * 4, 'col_wood')


def crew_quarters():
    r = Room()
    X0, X1, Z0, Z1, H = 15.0, 31.0, -6.0, 6.0, 6.0
    # the other well (x 21..25, z -2..2, 4 m deep): it joins the bow, so it is full when the hold is dry
    WX0, WX1, WZ0, WZ1 = 21.0, 25.0, -2.0, 2.0
    for x0, x1, z0, z1 in ((X0, WX0, Z0, Z1), (WX1, X1, Z0, Z1), (WX0, WX1, Z0, WZ0), (WX0, WX1, WZ1, Z1)):
        r.floor(x0, x1, z0, z1, 0.0)
    r.well(WX0, WX1, WZ0, WZ1, -4.0)
    r.ceiling(X0, X1, Z0, Z1, H)
    r.wall((X0, Z0), (X0, Z1), 0.0, H, (1, 0), [(4.5, 7.5, 3.0)])  # the door to R0
    r.wall((X1, Z1), (X1, Z0), 0.0, H, (-1, 0))
    r.wall((X1, Z0), (X0, Z0), 0.0, H, (0, 1))
    r.wall((X0, Z1), (X1, Z1), 0.0, H, (0, -1))
    # bunks: a base, four posts and an upper bunk, along both long walls
    for x in (17.5, 23.0):
        for z0, z1 in ((Z0, Z0 + 1.5), (Z1 - 1.5, Z1)):
            r.box(x, x + 3.0, 0.0, 0.6, z0, z1, 'trim', solid=True)
            r.box(x, x + 3.0, 1.6, 1.8, z0, z1, 'trim', solid=True)
            for px in (x, x + 2.85):
                for pz in (z0, z1 - 0.15):
                    r.box(px, px + 0.15, 0.6, 2.2, pz, pz + 0.15, solid=True)
    for x in (20.0, 26.0):
        r.box(x - 0.25, x + 0.25, H - 0.5, H, Z0, Z1)
    return r


HOLD = (-17.0, 15.0, -30.0, -10.0)   # x0, x1, z0, z1
HOLD_FLOOR, GALLERY, KERB, FLOOD = -14.0, -8.0, -8.4, -8.3
# the hold's galleries (x0, x1, z0, z1) at y -8 and their kerbs at y -8.4, and the crane platform (top y -2)
GALLERIES = {'N': (-7.0, 1.0, -13.0, -10.0), 'W': (-17.0, -14.0, -21.0, -15.0),
             'S': (-3.0, 5.0, -30.0, -27.0), 'E': (12.0, 15.0, -24.0, -16.0)}
KERBS = {'N': (-7.0, 1.0, -14.0, -13.0), 'W': (-14.0, -13.0, -21.0, -15.0),
         'S': (-3.0, 5.0, -27.0, -26.0), 'E': (11.0, 12.0, -24.0, -16.0)}
# the kerb sides left open for the nets (Link climbs over a net's top only with no wall behind it)
NET_GAPS = {'N': {'-z': [(3.0, 5.0)]}, 'W': {'+x': [(2.0, 4.0)]}}
CRANE = (-17.0, -9.0, -30.0, -22.0)
DAIS, DAIS_TOP = (1.5, 5.0, -22.0, -19.0), -11.0   # x0 on the block grid: 4 pushes east from the lane end it touch
LANE_CRATES, LANE_Z = ((-7.0, -6.0), (-4.5, -3.5)), (-19.0, -15.5)   # the block (1.5 m) starts between them
VESTIBULE_X, VESTIBULE_Z = (-0.65, 2.65), -28.0
CRANE_TOP = -2.0


def cargo_hold():
    r = Room()
    X0, X1, Z0, Z1 = HOLD
    Y0, Y1 = HOLD_FLOOR, 6.0
    r.floor(X0, X1, Z0, Z1, Y0)
    r.ceiling(X0, X1, Z0, Z1, Y1)
    # walls: solid below the galleries, doorways at gallery height (y -8..-5)
    r.wall((X0, Z1), (X1, Z1), Y0, GALLERY, (0, -1))
    r.wall((X0, Z1), (X1, Z1), GALLERY, Y1, (0, -1), [(10.0, 13.0, GALLERY + 3.0)])  # from the stairwell (x -7..-4)
    r.wall((X0, Z0), (X0, Z1), Y0, GALLERY, (1, 0))
    r.wall((X0, Z0), (X0, Z1), GALLERY, Y1, (1, 0), [(10.5, 13.5, GALLERY + 3.0)])  # to R3 (z -19.5..-16.5)
    r.wall((X1, Z0), (X0, Z0), Y0, GALLERY, (0, 1))
    r.wall((X1, Z0), (X0, Z0), GALLERY, Y1, (0, 1), [(12.5, 15.5, GALLERY + 3.0)])  # to R4 (x -0.5..2.5)
    r.wall((X1, Z1), (X1, Z0), Y0, Y1, (-1, 0))
    for name, (x0, x1, z0, z1) in GALLERIES.items():
        r.pier(x0, x1, z0, z1, Y0, GALLERY)
        kx0, kx1, kz0, kz1 = KERBS[name]
        r.pier(kx0, kx1, kz0, kz1, Y0, KERB, 'beam', NET_GAPS.get(name))
    r.pier(*CRANE, Y0, CRANE_TOP)
    # nets from the floor up the water side of the N and W kerbs: the way down at ebb
    r.net((-2.0, -14.0), (-4.0, -14.0), Y0, KERB)
    r.net((-13.0, -17.0), (-13.0, -19.0), Y0, KERB)
    for x in (-3.0, 9.0):
        r.box(x - 0.25, x + 0.25, Y1 - 0.5, Y1, Z0, Z1)
    # crates on the floor, under water at flood
    for x0, x1, y1, z0, z1 in ((6.0, 9.0, -12.0, -15.0, -12.0), (-8.0, -6.0, -12.5, -29.0, -26.0)):
        r.box(x0, x1, Y0, y1, z0, z1, 'beam', solid=True)
    # P4: the dais (3 m high) for the floor switch, and the crate lane the stone block starts in (open to the
    # north and south only, so the block leaves it southwards before it can be pushed east to the dais)
    r.pier(*DAIS, Y0, DAIS_TOP)
    for x0, x1 in LANE_CRATES:
        r.box(x0, x1, Y0, Y0 + 2.0, LANE_Z[0], LANE_Z[1], 'beam', solid=True)
    # P7: three hatch covers under the E gallery, north to south with 2, 3 and 1 iron studs
    for (z0, z1), studs in zip(((-17.0, -15.5), (-20.0, -18.5), (-23.0, -21.5)), (2, 3, 1)):
        r.box(8.5, 10.0, Y0, Y0 + 0.08, z0, z1, 'beam', solid=True)
        for k in range(studs):
            x = 9.25 + (k - (studs - 1) / 2) * 0.4
            r.box(x - 0.08, x + 0.08, Y0 + 0.08, Y0 + 0.2, (z0 + z1) / 2 - 0.08, (z0 + z1) / 2 + 0.08, 'trim')
    # the S gallery's vestibule before the door to R4: two walls to the ceiling, the gate across its mouth
    for x in VESTIBULE_X:
        r.box(x - 0.15, x + 0.15, GALLERY, Y1, Z0, VESTIBULE_Z, 'wall', solid=True)
    return r


PUMP = (-29.0, -17.0, -26.0, -14.0)
SUMP = (-27.0, -18.0, -26.0, -23.0)
SUMP_BOTTOM = -12.0
ALCOVE = (-29.0, -27.0, -26.0, -23.0)


def pump_room():
    r = Room()
    X0, X1, Z0, Z1 = PUMP
    Y0, H = -8.0, 4.0
    SX0, SX1, SZ0, SZ1 = SUMP
    r.floor(X0, X1, SZ1, Z1, Y0)            # the room's deck, north of the sump
    r.floor(SX1, X1, Z0, SZ1, Y0)           # beside the sump's high end
    r.ceiling(X0, X1, Z0, Z1, Y0 + H)
    r.wall((X0, Z1), (X1, Z1), Y0, Y0 + H, (0, -1))
    r.wall((X1, Z0), (X0, Z0), SUMP_BOTTOM, Y0 + H, (0, 1))
    r.wall((X0, Z0), (X0, Z1), SUMP_BOTTOM, Y0 + H, (1, 0))
    r.wall((X1, Z1), (X1, Z0), Y0, Y0 + H, (-1, 0), [(4.5, 7.5, Y0 + 3.0)])  # the door to R2 (z -19.5..-16.5)
    # the sump: its bottom (x -27..-24), a ramp up along +x to the deck at x -18, its north wall
    r.floor(SX0, -24.0, SZ0, SZ1, SUMP_BOTTOM)
    ramp(r, -24.0, SUMP_BOTTOM, SX1, Y0, SZ0, SZ1, 12)
    r.wall((SX1, SZ1), (SX0, SZ1), SUMP_BOTTOM, Y0, (0, -1))
    r.wall((SX1, SZ0), (SX1, SZ1), SUMP_BOTTOM, Y0, (-1, 0))
    # the alcove beyond the sump's west end: a ledge at y -8.4, walled off from the deck to the north
    AX0, AX1, AZ0, AZ1 = ALCOVE
    r.pier(AX0, AX1, AZ0, AZ1, SUMP_BOTTOM, KERB, 'beam')
    r.wall((AX0, AZ1), (AX1, AZ1), KERB, Y0 + H, (0, -1))
    r.wall((AX1, AZ1), (AX0, AZ1), Y0, Y0 + H, (0, 1))
    return r


def bosun_store():
    """R4: a dry deck (x -6..8, z -44..-30, floor -8, 5 m high), the door to R2 in its north wall, a ring of crates"""
    r = Room()
    X0, X1, Z0, Z1, Y0, H = -6.0, 8.0, -44.0, -30.0, -8.0, 5.0
    r.floor(X0, X1, Z0, Z1, Y0)
    r.ceiling(X0, X1, Z0, Z1, Y0 + H)
    r.wall((X0, Z1), (X1, Z1), Y0, Y0 + H, (0, -1), [(5.5, 8.5, Y0 + 3.0)])  # the door to R2 (x -0.5..2.5)
    r.wall((X1, Z0), (X0, Z0), Y0, Y0 + H, (0, 1))
    r.wall((X0, Z0), (X0, Z1), Y0, Y0 + H, (1, 0))
    r.wall((X1, Z1), (X1, Z0), Y0, Y0 + H, (-1, 0))
    for x0, x1, z0, z1, h in ((-5.5, -3.5, -36.0, -34.0, 1.2), (5.5, 7.5, -36.5, -34.5, 1.5), (-5.0, -3.0, -41.0, -39.0, 1.5),
                              (5.0, 7.0, -41.5, -39.5, 1.2), (-1.0, 0.5, -43.5, -42.5, 1.0), (2.5, 4.0, -43.5, -42.5, 1.0)):
        r.box(x0, x1, Y0, Y0 + h, z0, z1, 'beam', solid=True)
    for z in (-34.0, -40.0):
        r.box(X0, X1, Y0 + H - 0.5, Y0 + H, z - 0.25, z + 0.25)
    return r


def water_sheet(rects, centre):
    """a water sheet over the (x0, x1, z0, z1) rectangles, in metres around centre (x, z), and its col_water"""
    r = Room()
    cx, cz = centre
    for x0, x1, z0, z1 in rects:
        a, b = (x0 - cx, z0 - cz), (x1 - cx, z1 - cz)
        r.quad('water', (a[0], 0.0, a[1]), (a[0], 0.0, b[1]), (b[0], 0.0, b[1]), (b[0], 0.0, a[1]),
               [(x0 / 4, z0 / 4), (x0 / 4, z1 / 4), (x1 / 4, z1 / 4), (x1 / 4, z0 / 4)], 'col_water')
    return r


def cut(area, holes):
    """the rectangle area less the holes, as rectangles (a grid along every hole's edges)"""
    x0, x1, z0, z1 = area
    xs = sorted({x0, x1, *(h[k] for h in holes for k in (0, 1) if x0 < h[k] < x1)})
    zs = sorted({z0, z1, *(h[k] for h in holes for k in (2, 3) if z0 < h[k] < z1)})
    out = []
    for i in range(len(xs) - 1):
        for j in range(len(zs) - 1):
            mx, mz = (xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2
            if not any(h[0] < mx < h[1] and h[2] < mz < h[3] for h in holes):
                out.append((xs[i], xs[i + 1], zs[j], zs[j + 1]))
    return out


HOLD_WATER_CENTRE = (-1.0, -20.0)


def hold_water():
    return water_sheet(cut(HOLD, list(GALLERIES.values()) + [CRANE]), HOLD_WATER_CENTRE)


def texture(kind):
    """a 64 x 64 PNG of our own: 'water' dark sea-green with faint ripples, 'wood' brown staves"""
    import zlib
    rows = []
    for y in range(64):
        row = bytearray([0])
        for x in range(64):
            if kind == 'water':
                v = 0.5 + 0.5 * math.sin(x * 0.4 + math.sin(y * 0.3) * 2.0)
                row += bytes((int(8 + 10 * v), int(28 + 16 * v), int(30 + 16 * v)))
            else:
                stave = (x // 8) % 2
                grain = 0.5 + 0.5 * math.sin(y * 0.9 + x * 0.2)
                row += bytes((int(92 + 20 * stave + 14 * grain), int(60 + 12 * stave + 8 * grain), int(34 + 6 * grain)))
        rows.append(bytes(row))
    raw = b''.join(rows)

    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 64, 64, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def water():
    """the Tide's water: a 2 x 2 m sheet (scaled to each pool; a scale is at most 10) and its col_water collision"""
    r = Room()
    r.quad('water', (-1.0, 0.0, -1.0), (-1.0, 0.0, 1.0), (1.0, 0.0, 1.0), (1.0, 0.0, -1.0),
           [(0, 0), (1, 0), (1, 1), (0, 1)], 'col_water')
    return r


def capstan(bars=False):
    """a capstan: a drum on a foot, 0.9 m high; bare (the Capstan Bar is the item), or with four bars (the Main Pump)"""
    r = Room()
    if bars:
        for k in range(4):
            a = k * math.pi / 2
            ca, sa = math.cos(a), math.sin(a)
            # a bar 0.9 m long out of the drum at 0.7 m, as two boxes along x or z
            x0, x1 = (0.3, 1.2) if ca > 0.5 else (-1.2, -0.3) if ca < -0.5 else (-0.04, 0.04)
            z0, z1 = (0.3, 1.2) if sa > 0.5 else (-1.2, -0.3) if sa < -0.5 else (-0.04, 0.04)
            r.box(x0, x1, 0.66, 0.74, z0, z1, 'wood')
    n = 16
    for y0, y1, rad in ((0.0, 0.15, 0.45), (0.15, 0.85, 0.32), (0.85, 0.95, 0.42)):
        for i in range(n):
            a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            p = lambda a, y: (rad * math.sin(a), y, rad * math.cos(a))
            r.quad('wood', p(a0, y0), p(a1, y0), p(a1, y1), p(a0, y1),
                   [(i / n, 1), ((i + 1) / n, 1), ((i + 1) / n, 0), (i / n, 0)])
            c = (0.0, y1, 0.0)
            r.quad('wood', c, p(a0, y1), p(a1, y1), p(a1, y1), [(0.5, 0.5), (0.5 + 0.5 * math.sin(a0), 0.5 + 0.5 * math.cos(a0)),
                                                               (0.5 + 0.5 * math.sin(a1), 0.5 + 0.5 * math.cos(a1))])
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
    doc = {'asset': {'version': '2.0', 'generator': 'Ghost Ship dungeon rooms, MPL-2.0'}, 'scene': 0, 'scenes': [{'nodes': list(range(len(nodes)))}],
           'nodes': nodes, 'meshes': meshes, 'materials': materials,
           'buffers': [{'byteLength': len(binary)}], 'bufferViews': views, 'accessors': accessors}
    if images:
        doc.update(images=images, textures=tex, samplers=[{'magFilter': 9729, 'minFilter': 9729, 'wrapS': 10497, 'wrapT': 10497}])
    text = json.dumps(doc, separators=(',', ':')).encode()
    text += b' ' * (-len(text) % 4)
    binary.extend(b'\0' * (-len(binary) % 4))
    body = struct.pack('<I4s', len(text), b'JSON') + text + struct.pack('<I4s', len(binary), b'BIN\0') + bytes(binary)
    return b'glTF' + struct.pack('<II', 2, 12 + len(body)) + body


def capstan_bars():
    return capstan(bars=True)


def capstan_bar():
    """the Capstan Bar, held up: a 1.2 m wooden bar along y with its grip at the origin"""
    r = Room()
    r.box(-0.05, 0.05, -0.2, 1.0, -0.05, 0.05, 'wood')
    r.box(-0.07, 0.07, 0.9, 1.0, -0.07, 0.07, 'wood')
    return r


def icon():
    """the Capstan Bar's 128 x 128 icon (RGBA): a wooden bar across, with a dark outline"""
    import zlib
    rows = []
    for y in range(128):
        row = bytearray([0])
        for x in range(128):
            d = abs((x - 64) + (y - 64)) / math.sqrt(2)   # distance from the diagonal
            along = abs((x - 64) - (y - 64)) / math.sqrt(2)
            if d < 9 and along < 52:
                row += bytes((150, 98, 52, 255)) if d < 6.5 else bytes((40, 26, 14, 255))
            else:
                row += bytes((0, 0, 0, 0))
        rows.append(bytes(row))

    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 128, 128, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b''))


ROOMS = {'gun_deck': gun_deck, 'crew_quarters': crew_quarters, 'cargo_hold': cargo_hold, 'pump_room': pump_room, 'bosun_store': bosun_store}

if __name__ == '__main__':
    here = Path(__file__).parent
    for rname, make in ROOMS.items():
        (here / (rname + '.glb')).write_bytes(glb(make(), rname))
    for mname, make, tex_name in (('water', water, 'water'), ('hold_water', hold_water, 'water'), ('capstan', capstan, 'wood'),
                                     ('capstan_bars', capstan_bars, 'wood'), ('capstan_bar', capstan_bar, 'wood')):
        (here / (mname + '.glb')).write_bytes(glb(make(), mname, {tex_name: texture(tex_name)}))
    (here / 'capstan_bar.png').write_bytes(icon())
