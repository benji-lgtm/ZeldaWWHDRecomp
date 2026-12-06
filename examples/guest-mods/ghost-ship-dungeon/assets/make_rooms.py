#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Write the room models of the Ghost Ship dungeon (docs/ghost-ship-dungeon.md); no external assets.

Units: metres in this file, 1 m = 100 game units. x runs along the ship (stern -x, bow +x), z across it, y up.
Each room is drawn with the materials floor, wall, ceiling, beam and trim, which the manifest maps to the
Ghost Ship hold's own kit materials (PShip room 2), and has a collision mesh "<room>_col" with the surfaces
col_wood (decks) and col_wall (walls, ceiling).

Rooms (milestones 5 to 8, Acts 1 to 3 and the end), in the stage's coordinates (the rooms share them and must not overlap):
  gun_deck (R0): x -15..15, z -7..7, floor y 0, 6 m high, crossbeams under the ceiling; the sounding well
  (x 3..7, z -2..2, 4 m deep) with a net; an alcove in the north wall (x -1.5..1.5, z 7..8.5), whose floor is
  the exit back up into the hold; a doorway in the bow wall (the small-key door to R1) and one in the south
  wall to the stairwell, which runs down along -x (z -10..-7) to a landing at y -8 and the door into R2.
  crew_quarters (R1): x 15..31, z -6..6, floor y 0, bunks along both long walls, a well (x 21..25, z -2..2).
  cargo_hold (R2): x -17..15, z -30..-10, floor y -14, ceiling 6; four galleries at y -8 (N, W, S, E), each
  with a kerb 1 m wide at y -8.4 on its water side (the hold's water stands at y -8.3); nets from the N and W
  kerbs down to the floor; the crane platform (x -17..-9, z -30..-22, top y -2); on the floor the dais
  (x 1.5..5, z -22..-19, top y -11, too high to climb from the floor), the block lane between two 2 m crates
  and three hatch covers; the S gallery's doorway to R4 behind a walled vestibule (z -30..-28); the lift shaft
  (x -9..-5, z -28..-23, crate walls, its door at z -27..-25) with a net from the kerb up to the crane top; the
  E gallery's doorway to R5 (z -21.5..-18.5); the doorway to R6 at the floor in the west wall (z -14..-11).
  pump_room (R3): x -29..-17, z -26..-14, floor y -8, 4 m high; the sump (x -27..-18, z -26..-23, bottom y
  -12) with a ramp down along +x; an alcove (x -29..-27, z -26..-23) at y -8.4 that only the water reaches.
  bosun_store (R4): x -6..8, z -44..-30, floor y -8, 5 m high, crates; its doorway north into R2's S gallery.
  bow_tank (R5): x 15..37, z -33..-11, floor y -14, ceiling 0; the landing (x 15..18) at the door from R2 with a
  kerb and a net down; the island (x 24.5..27.5) and the chain well beside it (bottom y -11.5, its exit east);
  a U of ledges at y -8 (N, E, S arms) with the three bell plates; the Boss Key's niche east of the E arm
  (x 37..40.5); the stairwell from the N arm up to y 0 and the doorway into R1's south wall.
  bilge (R6): x -41..-17, z -16..-8, under R3's deck, ceiling -9; east to west: the landing (-14) by the door from
  R2, chamber A (floor -17.5), the weir (a kerb at -14.4), chamber B (floor -19.5, 5.5 m across) and the boss
  door's ledge (-14); nets from A up to the landing and from B up to the weir. Its water stands at -14.3.
  strongroom (R7): x -59..-41, z -27..-9, floor -19, ceiling -10; the balcony (-14) by the boss door with a net
  down, the far gallery (-14, no net), the island and walled well in the middle, an alcove at floor level in the
  south wall, and the treasure nook (x -52.5..-47.5, z -9..-5) behind the grating, with the warp's pad.
  hold_water: the hold's water sheet, with the galleries and the crane platform cut out.
  capstan, capstan_bars and capstan_bar: the pumps and the mod item (capstan_bar.png is its icon).
  bell (frame and iron bell, one model for all three) and grate (the iron cage before the niche, its bars solid)."""
import json
import math
import struct
from pathlib import Path

PLANK = 2.0   # floor: one plank band across 2 m (u 0..1), repeating every 2 m along it
WALL_TILE = 3.0
BEAM_TILE = 2.0


class Room:
    def __init__(self, ribs=False):
        self.parts = {}   # visible: material -> (pos, nrm, uv, idx, shade)
        self.col = {}     # collision: surface -> (pos, nrm, uv, idx, shade)
        self.ribs = ribs  # hull ribs on tall walls and joists under ceilings
        self.tint = 1.0   # vertex colour of what is drawn next: the kit's wood darkened to read as iron, say

    def quad(self, material, a, b, c, d, uvs, surface=None, shade=None):
        """a quad a b c d (counter-clockwise seen from the side it faces) with its four uvs; `shade` darkens its
        corners (vertex colours, which the kit materials multiply their texture by), undersides always"""
        for target, name in ((self.parts, material), (self.col, surface)):
            if name is None:
                continue
            pos, nrm, uv, idx, col = target.setdefault(name, ([], [], [], [], []))
            u = [b[k] - a[k] for k in range(3)]
            v = [(c if d == c else d)[k] - a[k] for k in range(3)]
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            ln = math.sqrt(sum(x * x for x in n))
            n = tuple(x / ln for x in n)
            k = len(pos)
            corners = (a, b, c) if d == c else (a, b, c, d)  # d == c: a triangle
            for i, (p, t) in enumerate(zip(corners, uvs)):
                pos.append(p)
                nrm.append(n)
                uv.append(t)
                col.append(self.tint * (shade[i] if shade else 1.0) * (0.6 if n[1] < -0.5 else 1.0))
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
        if self.ribs and min(x1 - x0, z1 - z0) >= 3.0:   # joists across the short way, every 2 m
            along_x = x1 - x0 <= z1 - z0
            a0, a1 = (z0, z1) if along_x else (x0, x1)
            k = a0 + 1.0
            while k < a1 - 0.5:
                if along_x:
                    self.box(x0, x1, y - 0.22, y, k - 0.1, k + 0.1)
                else:
                    self.box(k - 0.1, k + 0.1, y - 0.22, y, z0, z1)
                k += 2.0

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
            self.quad('wall', *q, t, 'col_wall', [0.68 + 0.3 * min(1.0, (p[1] - y0) / 3.0) for p in q])  # dark at its foot
        # hull ribs: a post every 3 m, clear of the ends and of the doorways (drawn only: 15 cm never reaches Link)
        if self.ribs and y1 - y0 >= 3.0:
            s = 1.5
            while s < length - 1.0:
                if all(s < g0 - 0.7 or s > g1 + 0.7 for g0, g1, _ in gaps):
                    (ax, az), (bx, bz) = at(s - 0.15), at(s + 0.15)
                    ix, iz = ax + inward[0] * 0.15, az + inward[1] * 0.15
                    self.box(min(ax, bx, ix), max(ax, bx, ix), y0, y1, min(az, bz, iz), max(az, bz, iz))
                s += 3.0
        # a frame round each doorway (3 m and wider), on this room's side only: the wall is a plane, so seen at a slant
        # the hole's edge shows the next room (not drawn while its door is shut) as a black sliver beside the door
        for g0, g1, top in gaps:
            if g1 - g0 < 2.9:
                continue
            # flush with the opening: the door is exactly 3 m by 3 m, and a frame reaching into the opening cut the
            # sliding door's edges (they flickered where they met)
            for s0, s1, ya, yb in ((g0 - 0.35, g0, y0, top + 0.25), (g1, g1 + 0.35, y0, top + 0.25),
                                   (g0 - 0.35, g1 + 0.35, top, top + 0.25)):
                (ax, az), (bx, bz) = at(s0), at(s1)
                ix, iz = ax + inward[0] * 0.3, az + inward[1] * 0.3
                jx, jz = bx - inward[0] * 0.02, bz - inward[1] * 0.02
                self.box(min(ax, bx, ix, jx), max(ax, bx, ix, jx), ya, min(yb, y1), min(az, bz, iz, jz), max(az, bz, iz, jz), 'beam')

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
                      [(-0.5, 0), (-0.5, span / L), (0.5, span / L), (0.5, 0)], surface,
                      [0.72 + 0.28 * min(1.0, (p[1] - y0) / max(0.5, y1 - y0)) for p in f])

    def tquad(self, material, pts, uvs, out):
        """a quad facing the direction `out`, whichever way its corners were listed"""
        u = [pts[1][k] - pts[0][k] for k in range(3)]
        v = [pts[3][k] - pts[0][k] for k in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        if sum(n[k] * out[k] for k in range(3)) < 0:
            pts, uvs = pts[::-1], uvs[::-1]
        self.quad(material, *pts, uvs)

    def lathe(self, material, cx, cz, profile, n=16, ribs=0.0, cap=True):
        """a turned shape about the vertical line through (cx, cz): profile [(y, radius)] from the bottom up;
        `ribs` pulls every other vertex in by that fraction (staves, a capstan's whelps); a cap closes the top"""
        def p(i, y, rad):
            a = 2 * math.pi * i / n
            k = 1.0 - ribs * (i % 2)
            return (cx + rad * k * math.sin(a), y, cz + rad * k * math.cos(a))
        for (y0, r0), (y1, r1) in zip(profile, profile[1:]):
            for i in range(n):
                a = 2 * math.pi * (i + 0.5) / n
                self.tquad(material, [p(i, y0, r0), p(i + 1, y0, r0), p(i + 1, y1, r1), p(i, y1, r1)],
                           [(i / n * 2, 0), ((i + 1) / n * 2, 0), ((i + 1) / n * 2, (y1 - y0) / BEAM_TILE), (i / n * 2, (y1 - y0) / BEAM_TILE)],
                           (math.sin(a), (r0 - r1) / max(1e-6, y1 - y0) * 0, math.cos(a)))
        if cap:
            y, rad = profile[-1]
            for i in range(n):
                self.tquad(material, [(cx, y, cz), p(i, y, rad), p(i + 1, y, rad), p(i + 1, y, rad)],
                           [(0.5, 0.5), (0.5, 0), (0.6, 0), (0.6, 0)], (0, 1, 0))

    def pipe(self, material, a, b, rad, n=10):
        """a round bar from a to b (points on the x, y or z axis's direction only), open at its ends"""
        axis = max(range(3), key=lambda k: abs(b[k] - a[k]))
        e1, e2 = [k for k in range(3) if k != axis]
        length = abs(b[axis] - a[axis])
        for i in range(n):
            c = []
            for j in (i, i + 1, i + 0.5):
                ang = 2 * math.pi * j / n
                o = [0.0, 0.0, 0.0]
                o[e1], o[e2] = math.cos(ang), math.sin(ang)
                c.append(o)
            pts = []
            for end, o in ((a, c[0]), (a, c[1]), (b, c[1]), (b, c[0])):
                pts.append(tuple(end[k] + rad * o[k] for k in range(3)))
            self.tquad(material, pts, [(i / n, 0), ((i + 1) / n, 0), ((i + 1) / n, length / BEAM_TILE), (i / n, length / BEAM_TILE)], c[2])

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


IRON = 0.3   # the kit's wood darkened this far reads as black iron


def barrel(r, x, z, y, h=0.9):
    """a barrel standing at (x, y, z): bulging staves and two dark hoops, solid"""
    r.lathe('beam', x, z, [(y, 0.28), (y + h * 0.2, 0.34), (y + h * 0.5, 0.37), (y + h * 0.8, 0.34), (y + h, 0.28)], 14, 0.04)
    r.tint = IRON
    for t in (0.14, 0.86):
        rad = 0.335 if t < 0.5 else 0.335
        r.lathe('trim', x, z, [(y + h * t - 0.03, rad + 0.015), (y + h * t + 0.03, rad + 0.015)], 14, 0.0, cap=False)
    r.tint = 1.0
    r.box(x - 0.3, x + 0.3, y, y + h, z - 0.3, z + 0.3, None, solid=True)


def crate(r, x0, x1, z0, z1, y, h):
    """a crate with battens round its edges, solid"""
    r.box(x0, x1, y, y + h, z0, z1, 'beam', solid=True)
    e = 0.06
    r.tint = 0.75
    for yy in (y, y + h - 0.12):
        r.box(x0 - e, x1 + e, yy, yy + 0.12, z0 - e, z0 + 0.02)
        r.box(x0 - e, x1 + e, yy, yy + 0.12, z1 - 0.02, z1 + e)
        r.box(x0 - e, x0 + 0.02, yy, yy + 0.12, z0, z1)
        r.box(x1 - 0.02, x1 + e, yy, yy + 0.12, z0, z1)
    r.tint = 1.0


def obox(r, material, cx, cz, y0, y1, hx, hz, deg, solid=False):
    """a box turned `deg` about the vertical (a plank or crate lying askew); `solid` gives it upright box collision"""
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    c = [(cx + ca * dx - sa * dz, cz + sa * dx + ca * dz) for dx, dz in ((-hx, -hz), (hx, -hz), (hx, hz), (-hx, hz))]
    r.tquad(material, [(x, y1, z) for x, z in c], [(0, 0), (1, 0), (1, 1), (0, 1)], (0, 1, 0))
    for i in range(4):
        (ax, az), (bx, bz) = c[i], c[(i + 1) % 4]
        mx, mz = (ax + bx) / 2 - cx, (az + bz) / 2 - cz
        r.tquad(material, [(ax, y0, az), (bx, y0, bz), (bx, y1, bz), (ax, y1, az)],
                [(0, 0), (math.hypot(bx - ax, bz - az) / BEAM_TILE, 0), (math.hypot(bx - ax, bz - az) / BEAM_TILE, 0.3), (0, 0.3)], (mx, 0, mz))
    if solid:
        e = max(hx, hz)
        r.box(cx - e, cx + e, y0, y1, cz - e, cz + e, None, solid=True)


def debris(r, x, z, y, seed):
    """a few broken planks lying askew on a floor"""
    for k in range(4):
        t = (seed * 7 + k * 13) % 17 / 17.0
        obox(r, 'floor', x + (k - 1.5) * 0.45, z + (t - 0.5) * 0.8, y, y + 0.05 + 0.03 * (k % 2), 0.6 + 0.4 * t, 0.1, 25 + 110 * t)


def chain(r, x, z, y_top, y_bot):
    """an iron chain hanging from y_top to y_bot, links alternately across x and z (drawn only)"""
    r.tint = IRON
    y, k = y_top, 0
    while y - 0.2 > y_bot:
        if k % 2:
            r.box(x - 0.09, x + 0.09, y - 0.22, y, z - 0.02, z + 0.02, 'trim')
        else:
            r.box(x - 0.02, x + 0.02, y - 0.22, y, z - 0.09, z + 0.09, 'trim')
        y -= 0.18
        k += 1
    r.tint = 1.0


def lantern(r, x, z, y_top, drop):
    """an unlit ship's lantern on a chain `drop` below y_top: a hood, four corner posts and a dark pane box"""
    chain(r, x, z, y_top, y_top - drop)
    y = y_top - drop
    r.tint = IRON
    r.lathe('trim', x, z, [(y - 0.06, 0.2), (y + 0.02, 0.12), (y + 0.06, 0.03)], 8)
    for dx, dz in ((-0.13, -0.13), (0.13, -0.13), (0.13, 0.13), (-0.13, 0.13)):
        r.box(x + dx - 0.02, x + dx + 0.02, y - 0.5, y - 0.06, z + dz - 0.02, z + dz + 0.02, 'trim')
    r.box(x - 0.16, x + 0.16, y - 0.56, y - 0.5, z - 0.16, z + 0.16, 'trim')
    r.tint = 0.55
    r.box(x - 0.11, x + 0.11, y - 0.48, y - 0.08, z - 0.11, z + 0.11, 'beam')
    r.tint = 1.0


def strongbox(r, x0, x1, z0, z1, y, h=0.6):
    """an iron-bound chest: a wooden box, a lid, two iron straps over it and a lock plate on its +z or -z face"""
    r.box(x0, x1, y, y + h, z0, z1, 'beam', solid=True)
    r.tint = 0.85
    r.box(x0 - 0.02, x1 + 0.02, y + h, y + h + 0.12, z0 - 0.02, z1 + 0.02, 'trim')
    r.tint = IRON
    for t in (0.25, 0.75):
        xm = x0 + (x1 - x0) * t
        r.box(xm - 0.04, xm + 0.04, y - 0.01, y + h + 0.14, z0 - 0.03, z1 + 0.03, 'trim')
    xm = (x0 + x1) / 2
    r.box(xm - 0.07, xm + 0.07, y + h - 0.2, y + h + 0.02, z0 - 0.04, z1 + 0.04, 'trim')
    r.tint = 1.0


def sack(r, x, z, y, h=0.6):
    """a grain sack: a squat rounded lathe, tied at its neck"""
    r.tint = 0.9
    r.lathe('floor', x, z, [(y, 0.2), (y + h * 0.15, 0.3), (y + h * 0.6, 0.27), (y + h * 0.85, 0.12), (y + h, 0.06), (y + h * 1.12, 0.1)], 10, 0.08)
    r.tint = 1.0
    r.box(x - 0.25, x + 0.25, y, y + h, z - 0.25, z + 0.25, None, solid=True)


def coil(r, x, z, y):
    """a coil of rope on the deck: three stacked turns, the middle dark"""
    r.tint = 0.85
    for k in range(3):
        r.lathe('trim', x, z, [(y + k * 0.07, 0.42 - k * 0.02), (y + k * 0.07 + 0.07, 0.4 - k * 0.02)], 14, 0.06, cap=False)
    r.tint = 0.3
    r.lathe('trim', x, z, [(y + 0.19, 0.3)], 14)
    r.tint = 1.0


def shot(r, x, z, y):
    """a pyramid of cannonballs: three on the deck, one on top"""
    r.tint = IRON
    for dx, dz, dy in ((-0.12, -0.07, 0), (0.12, -0.07, 0), (0, 0.14, 0), (0, 0.0, 0.19)):
        cy = y + 0.12 + dy
        r.lathe('trim', x + dx, z + dz, [(cy - 0.12, 0.01), (cy - 0.08, 0.09), (cy, 0.12), (cy + 0.08, 0.09), (cy + 0.12, 0.01)], 8, cap=False)
    r.tint = 1.0


def anchor(r, x, z, y_top, drop):
    """a spare anchor hung on its chain: shank, stock across the top, arms and upturned flukes along x"""
    chain(r, x, z, y_top, y_top - drop)
    y = y_top - drop
    r.tint = IRON
    r.box(x - 0.13, x + 0.13, y - 2.6, y, z - 0.13, z + 0.13, 'trim')
    r.box(x - 0.1, x + 0.1, y - 0.35, y - 0.18, z - 1.1, z + 1.1, 'trim')
    r.box(x - 1.0, x + 1.0, y - 2.75, y - 2.5, z - 0.12, z + 0.12, 'trim')
    for ex in (-1.0, 1.0):
        r.box(x + ex - 0.14, x + ex + 0.14, y - 2.75, y - 1.9, z - 0.12, z + 0.12, 'trim')
        r.box(x + ex - 0.24, x + ex + 0.24, y - 2.3, y - 1.95, z - 0.04, z + 0.04, 'trim')
    r.tint = 1.0


def cannon(r, x, z, y, facing):
    """a cannon on its carriage, its muzzle towards the wall at z + 1.5 * facing (facing +1 or -1), and the
    gunport behind it: a dark square on the wall"""
    r.tint = 0.8
    r.box(x - 0.4, x + 0.4, y + 0.15, y + 0.42, z - 0.6, z + 0.6, 'trim', solid=True)
    r.tint = 0.5
    for wx in (x - 0.46, x + 0.34):
        for wz in (z - 0.4, z + 0.4):
            r.pipe('trim', (wx, y + 0.17, wz), (wx + 0.12, y + 0.17, wz), 0.17, 8)
    r.tint = IRON
    r.pipe('trim', (x, y + 0.6, z - 0.75 * facing), (x, y + 0.6, z + 1.25 * facing), 0.15, 12)
    r.pipe('trim', (x, y + 0.6, z + 1.05 * facing), (x, y + 0.6, z + 1.25 * facing), 0.19, 12)   # the muzzle's swell
    r.pipe('trim', (x, y + 0.6, z - 0.95 * facing), (x, y + 0.6, z - 0.75 * facing), 0.2, 12)    # the breech
    wz = z + 1.48 * facing
    r.tint = 0.12
    r.tquad('wall', [(x - 0.45, y + 0.25, wz), (x + 0.45, y + 0.25, wz), (x + 0.45, y + 1.0, wz), (x - 0.45, y + 1.0, wz)],
            [(0, 0), (1, 0), (1, 1), (0, 1)], (0, 0, -facing))
    r.tint = 1.0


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
    # the guns: four along the north wall, two along the south, between the posts and clear of the sign and pots
    for x in (-12.5, -7.5, 2.5, 7.5):
        cannon(r, x, Z1 - 1.5, 0.0, 1)
    for x in (-2.5, 2.5):
        cannon(r, x, Z0 + 1.5, 0.0, -1)
    # powder barrels at the stern, a stack of shot crates in the bow corner
    for x, z in ((-14.4, -1.0), (-14.4, -0.25), (-13.7, -0.6), (-14.4, 1.6)):
        barrel(r, x, z, 0.0)
    crate(r, 13.2, 14.8, 2.7, 4.3, 0.0, 1.0)
    crate(r, 13.5, 14.6, 3.0, 4.0, 1.0, 0.7)
    for x, z in ((-10.0, 5.9), (5.0, 5.9), (0.0, -5.9), (-5.0, 5.9)):
        shot(r, x, z, 0.0)
    coil(r, -14.2, 5.8, 0.0)
    for x in (-5.0, 5.0):
        lantern(r, x, 0.0, H - 0.5, 1.2)
    return r


def ramp(r, x_low, y_low, x_high, y_high, z0, z1, steps):
    """stairs climbing along +x: visible treads and risers, a smooth ramp as collision"""
    if x_high < x_low:   # climbing along -x: build it climbing +x, mirrored about the middle
        mid = (x_low + x_high) / 2
        m = Room()
        ramp(m, x_high, y_low, x_low, y_high, z0, z1, steps)
        for target_src, target in ((m.parts, r.parts), (m.col, r.col)):
            for name, (pos, nrm, uv, idx, sh) in target_src.items():
                tp, tn, tu, ti, ts = target.setdefault(name, ([], [], [], [], []))
                ts.extend(sh)
                k = len(tp)
                tp.extend((2 * mid - x, y, z) for x, y, z in pos)
                tn.extend((-a, b, c) for a, b, c in nrm)
                tu.extend(uv)
                ti.extend(k + i for t in range(0, len(idx), 3) for i in (idx[t], idx[t + 2], idx[t + 1]))
        return
    run, rise = (x_high - x_low) / steps, (y_high - y_low) / steps
    for i in range(steps):
        x, y = x_low + i * run, y_low + i * rise
        r.quad('floor', (x, y + rise, z0), (x, y + rise, z1), (x + run, y + rise, z1), (x + run, y + rise, z0),
               [(0, 0), (1, 0), (1, run / PLANK), (0, run / PLANK)])
        r.quad('trim', (x, y, z0), (x, y, z1), (x, y + rise, z1), (x, y + rise, z0), [(0, 0), (1, 0), (1, 0.1), (0, 0.1)])
    r.quad(None, (x_low, y_low, z0), (x_low, y_low, z1), (x_high, y_high, z1), (x_high, y_high, z0),
           [(0, 0)] * 4, 'col_wood')


def crew_quarters():
    r = Room(ribs=True)
    X0, X1, Z0, Z1, H = 15.0, 31.0, -6.0, 6.0, 6.0
    # the other well (x 21..25, z -2..2, 4 m deep): it joins the bow, so it is full when the hold is dry
    WX0, WX1, WZ0, WZ1 = 21.0, 25.0, -2.0, 2.0
    for x0, x1, z0, z1 in ((X0, WX0, Z0, Z1), (WX1, X1, Z0, Z1), (WX0, WX1, Z0, WZ0), (WX0, WX1, WZ1, Z1)):
        r.floor(x0, x1, z0, z1, 0.0)
    r.well(WX0, WX1, WZ0, WZ1, -4.0)
    r.ceiling(X0, X1, Z0, Z1, H)
    r.wall((X0, Z0), (X0, Z1), 0.0, H, (1, 0), [(4.5, 7.5, 3.0)])  # the door to R0
    r.wall((X1, Z1), (X1, Z0), 0.0, H, (-1, 0))
    r.wall((X1, Z0), (X0, Z0), 0.0, H, (0, 1), [(0.0, 3.0, 3.0)])  # the back door to R5's stairs (x 28..31)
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
    # the mess table and its benches by the bow wall, barrels in the corner
    r.box(27.6, 29.8, 0.75, 0.85, 1.6, 3.2, 'trim', solid=True)
    for px in (27.8, 29.5):
        for pz in (1.8, 2.9):
            r.box(px, px + 0.12, 0.0, 0.75, pz, pz + 0.12)
    for bz in (1.0, 3.8):
        r.box(27.8, 29.6, 0.4, 0.48, bz - 0.2, bz + 0.2, 'trim', solid=True)
        for px in (27.9, 29.4):
            r.box(px, px + 0.1, 0.0, 0.4, bz - 0.05, bz + 0.05)
    for x, z in ((30.4, 5.4), (30.4, 4.7), (29.7, 5.4)):
        barrel(r, x, z, 0.0)
    # sea chests between the bunks, a lantern over each well end, sacks by the bow wall
    strongbox(r, 21.35, 22.15, -5.95, -5.4, 0.0, 0.45)
    strongbox(r, 26.6, 27.4, 5.4, 5.95, 0.0, 0.45)
    for x in (20.0, 26.0):
        lantern(r, x, 0.0, H - 0.5, 1.4)
    for x, z in ((30.4, -1.8), (30.5, -2.5)):
        sack(r, x, z, 0.0)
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
DAIS, DAIS_TOP = (1.5, 5.0, -22.0, -19.0), -11.0   # x0 on the block grid: 2 pushes south, 4 east and the block touches it
LANE_CRATES, LANE_Z = ((-7.0, -6.0), (-4.5, -3.5)), (-19.0, -15.5)   # the block (1.5 m) starts between them
VESTIBULE_X, VESTIBULE_Z = (-0.65, 2.65), -26.0   # out over the kerb: the gate (a world object) must stand 3 m from R4's door
CRANE_TOP = -2.0
SHAFT, SHAFT_TOP = (-9.0, -5.0, -28.0, -23.0), -5.0   # the lift (P6), against the crane platform's east face
SHAFT_DOOR = (-27.0, -25.0)                            # its doorway (z) in the east wall, 2.5 m high
SHAFT_NET = (-26.5, -24.5)                             # z span of the net up the crane platform's face


def cargo_hold():
    r = Room(ribs=True)
    X0, X1, Z0, Z1 = HOLD
    Y0, Y1 = HOLD_FLOOR, 6.0
    r.floor(X0, X1, Z0, Z1, Y0)
    r.ceiling(X0, X1, Z0, Z1, Y1)
    # walls: solid below the galleries, doorways at gallery height (y -8..-5)
    r.wall((X0, Z1), (X1, Z1), Y0, GALLERY, (0, -1))
    r.wall((X0, Z1), (X1, Z1), GALLERY, Y1, (0, -1), [(10.0, 13.0, GALLERY + 3.0)])  # from the stairwell (x -7..-4)
    r.wall((X0, Z0), (X0, Z1), Y0, GALLERY, (1, 0), [(16.0, 19.0, Y0 + 3.0)])  # to R6, at the floor (z -14..-11)
    r.wall((X0, Z0), (X0, Z1), GALLERY, Y1, (1, 0), [(10.5, 13.5, GALLERY + 3.0)])  # to R3 (z -19.5..-16.5)
    r.wall((X1, Z0), (X0, Z0), Y0, GALLERY, (0, 1))
    r.wall((X1, Z0), (X0, Z0), GALLERY, Y1, (0, 1), [(12.5, 15.5, GALLERY + 3.0)])  # to R4 (x -0.5..2.5)
    r.wall((X1, Z1), (X1, Z0), Y0, GALLERY, (-1, 0))
    r.wall((X1, Z1), (X1, Z0), GALLERY, Y1, (-1, 0), [(8.5, 11.5, GALLERY + 3.0)])  # to R5 (z -21.5..-18.5)
    for name, (x0, x1, z0, z1) in GALLERIES.items():
        r.pier(x0, x1, z0, z1, Y0, GALLERY)
        kx0, kx1, kz0, kz1 = KERBS[name]
        r.pier(kx0, kx1, kz0, kz1, Y0, KERB, 'beam', NET_GAPS.get(name))
    r.pier(*CRANE, Y0, CRANE_TOP, gaps={'+x': [(SHAFT_NET[0] - CRANE[2], SHAFT_NET[1] - CRANE[2])]})
    # P6: the lift shaft against the crane platform's east face: crate walls from the floor to y -5 (above the
    # flood line), a doorway at the floor in the east wall, a kerb inside at the flood line and a net from it
    # up the crane platform's face (the platform's hollow inside is the closed space behind the net)
    SX0, SX1, SZ0, SZ1 = SHAFT
    T = 0.3
    r.box(SX0, SX1, Y0, SHAFT_TOP, SZ1 - T, SZ1, 'beam', solid=True)                       # north
    r.box(SX0, SX1, Y0, SHAFT_TOP, SZ0, SZ0 + T, 'beam', solid=True)                       # south
    DZ0, DZ1 = SHAFT_DOOR
    r.box(SX1 - T, SX1, Y0, SHAFT_TOP, SZ0 + T, DZ0, 'beam', solid=True)                    # east, beside the doorway
    r.box(SX1 - T, SX1, Y0, SHAFT_TOP, DZ1, SZ1 - T, 'beam', solid=True)
    r.box(SX1 - T, SX1, Y0 + 2.5, SHAFT_TOP, DZ0, DZ1, 'beam', solid=True)                  # over the doorway
    r.pier(SX0, SX0 + 1.0, SZ0 + T, SZ1 - T, Y0, KERB, 'beam')
    r.net((SX0, SHAFT_NET[1]), (SX0, SHAFT_NET[0]), KERB, CRANE_TOP)
    # nets from the floor up the water side of the N and W kerbs: the way down at ebb
    r.net((-2.0, -14.0), (-4.0, -14.0), Y0, KERB)
    r.net((-13.0, -17.0), (-13.0, -19.0), Y0, KERB)
    for x in (-3.0, 9.0):
        r.box(x - 0.25, x + 0.25, Y1 - 0.5, Y1, Z0, Z1)
    # low cross-beams the Keese hang from (hold-keese-a z -18, b z -23.5); no collision, so the crane swing is clear
    for z in (-18.0, -23.5):
        r.box(X0, X1, -4.3, -3.8, z - 0.25, z + 0.25)
    # crates on the floor, under water at flood
    for x0, x1, y1, z0, z1 in ((6.0, 9.0, -12.0, -15.0, -12.0), (-12.0, -10.0, -12.5, -21.5, -19.0)):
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
    # the S gallery's vestibule before the door to R4: two walls to the ceiling, the gate across its mouth on the kerb
    for x in VESTIBULE_X:
        r.box(x - 0.15, x + 0.15, KERB, Y1, Z0, VESTIBULE_Z, 'wall', solid=True)
    # dressing: chains and lanterns from the ceiling (high above every path), stores against the galleries' walls,
    # crates on the crane platform's far corner, and wreckage on the floor that the ebb uncovers
    chain(r, 12.5, -11.0, Y1, -2.0)
    chain(r, 6.0, -28.8, Y1, -1.0)
    chain(r, -15.8, -11.2, Y1, -4.0)
    for x, z in ((9.0, -13.0), (9.0, -27.0), (-3.0, -27.5), (-3.0, -12.5)):
        lantern(r, x, z, Y1 - 0.5, 3.5)
    for x, z in ((-2.5, -29.5), (4.5, -29.5), (14.5, -23.5), (14.5, -16.5), (-16.5, -15.5)):
        barrel(r, x, z, GALLERY)
    sack(r, 13.9, -16.4, GALLERY)
    crate(r, -16.7, -15.2, -29.7, -28.2, CRANE_TOP, 1.1)
    crate(r, -16.5, -15.4, -29.5, -28.4, CRANE_TOP + 1.1, 0.7)
    coil(r, -16.2, -22.7, CRANE_TOP)
    r.pipe('beam', (6.4, Y0 + 0.35, -29.4), (7.4, Y0 + 0.35, -29.4), 0.35, 12)    # barrels rolled on their sides
    r.pipe('beam', (8.6, Y0 + 0.35, -28.6), (9.6, Y0 + 0.35, -28.6), 0.35, 12)
    r.box(6.4, 9.6, Y0, Y0 + 0.7, -29.8, -28.2, None, solid=True)
    obox(r, 'beam', 10.6, -28.9, Y0, Y0 + 1.1, 0.55, 0.55, 22, solid=True)
    debris(r, 8.0, -27.4, Y0, 1)
    for x, z in ((-11.0, -10.6), (-10.3, -10.6)):
        barrel(r, x, z, Y0)
    debris(r, -10.5, -12.0, Y0, 2)
    debris(r, -1.0, -16.5, Y0, 3)
    return r


PUMP = (-29.0, -17.0, -26.0, -14.0)
SUMP = (-27.0, -18.0, -26.0, -23.0)
SUMP_BOTTOM = -12.0
ALCOVE = (-29.0, -27.0, -26.0, -23.0)


def pump_room():
    r = Room(ribs=True)
    X0, X1, Z0, Z1 = PUMP
    Y0, H = -8.0, 4.0
    SX0, SX1, SZ0, SZ1 = SUMP
    r.floor(X0, X1, SZ1, Z1, Y0)            # the room's deck, north of the sump
    r.floor(SX1, X1, Z0, SZ1, Y0)           # beside the sump's high end
    r.ceiling(X0, X1, Z0, Z1, Y0 + H)
    r.wall((X0, Z1), (X1, Z1), Y0, Y0 + H, (0, -1))
    r.wall((X1, Z0), (X0, Z0), SUMP_BOTTOM, Y0 + H, (0, 1))
    r.wall((X0, Z0), (X0, Z1), SUMP_BOTTOM, Y0 + H, (1, 0))
    r.wall((X1, Z1), (X1, Z0), Y0, Y0 + H, (-1, 0), [(2.5, 5.5, Y0 + 3.0)])  # the door to R2 (z -19.5..-16.5; from Z1 -14 along -z)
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
    # the pump the Main Pump's capstan (x -23, z -19) drives: a hooped barrel of a cylinder west of it by the
    # sump, a suction pipe down the sump's wall, and the delivery pipe up and along under the ceiling to the hold
    PX, PZ = -25.5, -21.0   # west of the capstan: the tide scene looks from the capstan over the sump
    r.lathe('beam', PX, PZ, [(Y0, 0.55), (Y0 + 1.9, 0.55)], 16, 0.05, cap=False)
    r.tint = IRON
    for y in (Y0 + 0.1, Y0 + 0.9, Y0 + 1.7):
        r.lathe('trim', PX, PZ, [(y, 0.58), (y + 0.1, 0.58)], 16, 0.0, cap=False)
    r.lathe('trim', PX, PZ, [(Y0 + 1.9, 0.6), (Y0 + 2.0, 0.6), (Y0 + 2.15, 0.32), (Y0 + 2.2, 0.16)], 16)
    r.pipe('trim', (PX, Y0 + 2.2, PZ), (PX, Y0 + H - 0.45, PZ), 0.14)
    r.pipe('trim', (PX, Y0 + H - 0.45, PZ), (X1, Y0 + H - 0.45, PZ), 0.14)
    for x in (PX, -21.0, -19.0, X1 - 0.05):
        r.pipe('trim', (x - 0.05, Y0 + H - 0.45, PZ), (x + 0.05, Y0 + H - 0.45, PZ), 0.2)
    r.pipe('trim', (PX, Y0 + 0.5, PZ - 0.55), (PX, Y0 + 0.5, SZ1 - 0.12), 0.12)
    r.pipe('trim', (PX, Y0 + 0.5, SZ1 - 0.12), (PX, SUMP_BOTTOM + 0.3, SZ1 - 0.12), 0.12)
    r.pipe('trim', (PX, SUMP_BOTTOM + 0.3, SZ1 - 0.12), (PX, SUMP_BOTTOM + 0.5, SZ1 - 0.12), 0.2)   # the strainer
    # the rocker: a post by the cylinder and a beam from its head over the pump rod
    r.tint = 0.8
    r.box(PX + 0.75, PX + 0.95, Y0, Y0 + 2.9, PZ - 0.1, PZ + 0.1)
    r.box(PX - 0.2, PX + 1.0, Y0 + 2.9, Y0 + 3.05, PZ - 0.08, PZ + 0.08)
    r.tint = 1.0
    r.box(PX - 0.62, PX + 0.62, Y0, Y0 + 2.2, PZ - 0.62, PZ + 0.62, None, solid=True)
    # stores along the north wall, clear of the pots in the west corner
    for x in (-20.6, -19.9):
        barrel(r, x, -14.45, Y0)
    crate(r, -18.9, -17.4, -15.4, -14.1, Y0, 1.1)
    lantern(r, -21.0, -16.0, Y0 + H, 0.8)
    coil(r, -18.0, -22.4, Y0)
    debris(r, -25.5, -24.5, SUMP_BOTTOM, 4)
    return r


def bosun_store():
    """R4: a dry deck (x -6..8, z -44..-30, floor -8, 5 m high), the door to R2 in its north wall, a ring of crates"""
    r = Room(ribs=True)
    X0, X1, Z0, Z1, Y0, H = -6.0, 8.0, -44.0, -30.0, -8.0, 5.0
    r.floor(X0, X1, Z0, Z1, Y0)
    r.ceiling(X0, X1, Z0, Z1, Y0 + H)
    r.wall((X0, Z1), (X1, Z1), Y0, Y0 + H, (0, -1), [(5.5, 8.5, Y0 + 3.0)])  # the door to R2 (x -0.5..2.5)
    r.wall((X1, Z0), (X0, Z0), Y0, Y0 + H, (0, 1))
    r.wall((X0, Z0), (X0, Z1), Y0, Y0 + H, (1, 0))
    r.wall((X1, Z1), (X1, Z0), Y0, Y0 + H, (-1, 0))
    for x0, x1, z0, z1, h in ((-5.5, -3.5, -36.0, -34.0, 1.2), (5.5, 7.5, -36.5, -34.5, 1.5), (-5.0, -3.0, -41.0, -39.0, 1.5),
                              (5.0, 7.0, -41.5, -39.5, 1.2), (-1.0, 0.5, -43.5, -42.5, 1.0), (2.5, 4.0, -43.5, -42.5, 1.0)):
        crate(r, x0, x1, z0, z1, Y0, h)
    for x, z in ((-5.4, -37.5), (7.4, -38.0), (7.4, -37.3), (-1.8, -43.4)):
        barrel(r, x, z, Y0)
    crate(r, -5.3, -3.7, -35.8, -34.2, Y0 + 1.2, 0.8)
    coil(r, 4.5, -30.7, Y0)
    for x, z in ((5.2, -43.4), (4.7, -43.5), (5.0, -42.9)):
        sack(r, x, z, Y0)
    strongbox(r, 6.6, 7.6, -37.0, -36.6, Y0, 0.5)
    for z in (-34.0, -40.0):
        lantern(r, 1.0, z, Y0 + H - 0.5, 0.9)
    for z in (-34.0, -40.0):
        r.box(X0, X1, Y0 + H - 0.5, Y0 + H, z - 0.25, z + 0.25)
    return r


BOW = (15.0, 37.0, -33.0, -11.0)             # R5, floor -14, ledges -8, ceiling 0
LANDING, LANDING_KERB = (15.0, 18.0, -23.0, -17.0), (18.0, 19.0, -23.0, -17.0)
ISLAND = (24.5, 27.5, -23.5, -20.25)          # at kerb height: Link wades out onto it
WELL, WELL_TOP, WELL_FLOOR = (24.5, 27.5, -20.25, -16.5), -9.5, -11.5
LEDGE_ARMS = ((31.0, 37.0, -14.0, -11.0), (34.0, 37.0, -30.0, -14.0), (31.0, 37.0, -33.0, -30.0))   # N, E, S
LEDGE_KERBS = ((31.0, 34.0, -15.0, -14.0), (33.0, 34.0, -29.0, -15.0), (31.0, 34.0, -30.0, -29.0))
BOW_WATER = (18.0, 34.0, -30.0, -14.0)        # the bow's water sheet (x0, x1, z0, z1)
BELL_PLATES = ((32.0, -8.0, -13.4), (25.9, -11.5, -18.4), (33.0, -8.0, -30.6))   # before the N, well and S bells


def bow_tank():
    """R5: a tank (floor -14) with a landing by the door from R2's E gallery, an island with the chain well
    beside it, a U of ledges (N, E, S) at y -8, and the stairs up to R1 behind the gate in the north wall"""
    r = Room(ribs=True)
    X0, X1, Z0, Z1 = BOW
    Y0, Y1 = HOLD_FLOOR, 0.0
    r.floor(X0, X1, Z0, Z1, Y0)
    r.ceiling(X0, X1, Z0, Z1, Y1)
    r.wall((X0, Z0), (X0, Z1), Y0, GALLERY, (1, 0))
    r.wall((X0, Z0), (X0, Z1), GALLERY, Y1, (1, 0), [(11.5, 14.5, GALLERY + 3.0)])   # from R2 (z -21.5..-18.5)
    r.wall((X0, Z1), (X1, Z1), Y0, GALLERY, (0, -1))
    r.wall((X0, Z1), (X1, Z1), GALLERY, Y1, (0, -1), [(19.0, 22.0, GALLERY + 3.0)])  # the gate to the stairs (x 34..37)
    r.wall((X1, Z1), (X1, Z0), Y0, GALLERY, (-1, 0))
    r.wall((X1, Z1), (X1, Z0), GALLERY, Y1, (-1, 0), [(10.1, 12.1, GALLERY + 3.0)])   # the Boss Key's niche
    r.wall((X1, Z0), (X0, Z0), Y0, Y1, (0, 1))
    # the niche behind the grating (x 37..40.5, z -23.1..-20.9): a chest a model may not stand over or near
    NX1, NZ0, NZ1 = 40.5, -23.1, -20.9
    r.floor(X1, NX1, NZ0, NZ1, GALLERY)
    r.ceiling(X1, NX1, NZ0, NZ1, GALLERY + 3.0)
    r.wall((X1, NZ1), (NX1, NZ1), GALLERY, GALLERY + 3.0, (0, -1))
    r.wall((NX1, NZ0), (X1, NZ0), GALLERY, GALLERY + 3.0, (0, 1))
    r.wall((NX1, NZ1), (NX1, NZ0), GALLERY, GALLERY + 3.0, (-1, 0))
    # the landing, its kerb and the net down to the tank floor
    r.pier(*LANDING, Y0, GALLERY)
    r.pier(*LANDING_KERB, Y0, KERB, 'beam', {'+x': [(2.0, 4.0)]})
    r.net((19.0, -19.0), (19.0, -21.0), Y0, KERB)
    # the island, and the chain well north of it: walls to 1.2 m under the flood line, its floor 2.5 m up,
    # a gap in its east wall to drop out (never in); the island's edge is the well's south wall
    r.pier(*ISLAND, Y0, KERB, 'beam')
    wx0, wx1, wz0, wz1 = WELL
    T = 0.25
    r.pier(wx0 + T, wx1 - T, wz0, wz1 - T, Y0, WELL_FLOOR)
    r.box(wx0, wx0 + T, Y0, WELL_TOP, wz0, wz1, 'beam', solid=True)
    r.box(wx0 + T, wx1 - T, Y0, WELL_TOP, wz1 - T, wz1, 'beam', solid=True)
    GZ0, GZ1 = -20.0, -18.5     # the way out: a gap in the east wall above the well's floor
    r.box(wx1 - T, wx1, Y0, WELL_TOP, wz0, GZ0, 'beam', solid=True)
    r.box(wx1 - T, wx1, Y0, WELL_TOP, GZ1, wz1, 'beam', solid=True)
    r.box(wx1 - T, wx1, Y0, WELL_FLOOR, GZ0, GZ1, 'beam', solid=True)
    for arm in LEDGE_ARMS:
        r.pier(*arm, Y0, GALLERY)
    for kerb in LEDGE_KERBS:
        r.pier(*kerb, Y0, KERB, 'beam')
    for x in (22.0, 30.0):
        r.box(x - 0.25, x + 0.25, Y1 - 0.5, Y1, Z0, Z1)
    # P9: a plate of iron studs before each bell, as on the hatch covers: north two, the well three, south one
    for (x, y, z), n in zip(BELL_PLATES, (2, 3, 1)):
        r.box(x - 0.5, x + 0.5, y, y + 0.06, z - 0.3, z + 0.3, 'beam', solid=True)
        for k in range(n):
            sx = x + (k - (n - 1) / 2) * 0.3
            r.box(sx - 0.07, sx + 0.07, y + 0.06, y + 0.16, z - 0.07, z + 0.07, 'trim')
    # dressing: a spare anchor on its chain over the south floor, lanterns from the beams, chains by the walls,
    # stores on the E ledge clear of the switch and the grating, wreckage on the floor
    anchor(r, 21.0, -28.0, Y1, 4.0)   # its flukes 1.5 m over the flood line
    for x, z in ((22.0, -14.0), (30.0, -31.0), (30.0, -16.0)):
        lantern(r, x, z, Y1 - 0.5, 2.5)
    chain(r, 36.6, -33.0 + 0.4, Y1, -6.0)
    chain(r, 15.4, -12.0, Y1, -9.0)
    for x, z in ((36.5, -15.5), (36.5, -28.4)):
        barrel(r, x, z, GALLERY)
    sack(r, 36.4, -27.6, GALLERY)
    debris(r, 21.5, -12.5, Y0, 5)
    debris(r, 30.0, -32.2, Y0, 6)
    r.pipe('beam', (32.0, Y0 + 0.35, -12.0), (33.0, Y0 + 0.35, -12.0), 0.35, 12)
    r.box(32.0, 33.0, Y0, Y0 + 0.7, -12.4, -11.6, None, solid=True)
    # the stairs to R1, outside the tank (z -11..-6): flight 1 (z -11..-9) climbs west from the bottom landing
    # behind the gate (x 34..37, y -8) to a turn (x 15..18, y -3); flight 2 (z -9..-7) climbs east to the top
    # landing (x 28..31, y 0) and the back door in R1's south wall (z -6)
    SC = 3.0
    r.floor(34.0, 37.0, -11.0, -9.0, GALLERY)
    ramp(r, 34.0, GALLERY, 18.0, -3.0, -11.0, -9.0, 20)
    r.floor(15.0, 18.0, -11.0, -7.0, -3.0)
    ramp(r, 18.0, -3.0, 28.0, 0.0, -9.0, -7.0, 12)
    r.floor(28.0, 31.0, -9.0, -6.0, 0.0)
    r.ceiling(15.0, 37.0, -11.0, -7.0, SC)
    r.ceiling(28.0, 31.0, -7.0, -6.0, SC)
    r.wall((37.0, -11.0), (15.0, -11.0), GALLERY, SC, (0, 1), [(0.0, 3.0, GALLERY + 3.0)])
    r.wall((15.0, -11.0), (15.0, -7.0), -3.0, SC, (1, 0))
    r.wall((15.0, -7.0), (28.0, -7.0), -3.0, SC, (0, -1))
    r.wall((28.0, -7.0), (28.0, -6.0), 0.0, SC, (1, 0))
    r.wall((31.0, -6.0), (31.0, -9.0), 0.0, SC, (-1, 0))
    r.wall((37.0, -9.0), (37.0, -11.0), GALLERY, SC, (-1, 0))
    r.wall((18.0, -9.0), (37.0, -9.0), GALLERY, SC, (0, -1))   # the divider, flight 1's side
    r.wall((31.0, -9.0), (18.0, -9.0), -3.0, SC, (0, 1))       # and flight 2's
    return r


def bell():
    """a watch bell (iron) in a wooden frame, 2.2 m high, its rim at 1.1 m (its studs are plates in the room)"""
    r = Room()
    for x in (-0.7, 0.7):
        r.box(x - 0.07, x + 0.07, 0.0, 2.2, -0.07, 0.07, 'wood')
    r.box(-0.8, 0.8, 2.1, 2.25, -0.09, 0.09, 'wood')
    r.box(-0.03, 0.03, 1.8, 2.1, -0.03, 0.03, 'iron')
    n = 16
    for y0, y1, r0, r1 in ((1.1, 1.25, 0.42, 0.40), (1.25, 1.7, 0.40, 0.26), (1.7, 1.82, 0.26, 0.0)):
        for i in range(n):
            a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            p = lambda a, y, rad: (rad * math.sin(a), y, rad * math.cos(a))
            r.quad('iron', p(a0, y0, r0), p(a1, y0, r0), p(a1, y1, r1), p(a0, y1, r1),
                   [(i / n, 1), ((i + 1) / n, 1), ((i + 1) / n, 0), (i / n, 0)])
    return r


def grate():
    """the grating before the Boss Key's niche: a cage of iron bars, 2.4 x 2.4 m and 2.6 m high (wider than the niche's mouth, 30 cm clear of the walls)"""
    r = Room()
    h, e = 2.6, 1.2
    k = 0
    while k <= 10:
        t = -e + k * 0.24
        for x0, z0 in ((t, -e), (t, e), (-e, t), (e, t)):
            r.box(x0 - 0.04, x0 + 0.04, 0.0, h, z0 - 0.04, z0 + 0.04, 'iron', solid=True)   # its own collision: 16 cm gaps
        k += 1
    for y in (0.1, h - 0.1):
        for a, b, c, d in ((-e, e, -e - 0.06, -e + 0.06), (-e, e, e - 0.06, e + 0.06)):
            r.box(a, b, y - 0.06, y + 0.06, c, d, 'iron')
            r.box(c, d, y - 0.06, y + 0.06, a, b, 'iron')
    return r


BILGE = (-41.0, -17.0, -16.0, -8.0)            # R6, under R3's deck; ceiling -9
BILGE_LEDGE, BILGE_LEDGE_KERB = (-41.0, -39.5), (-39.5, -38.5)   # the boss door's ledge (x) at -14, its kerb
BILGE_B, BILGE_WEIR, BILGE_A = (-38.5, -33.0), (-33.0, -31.0), (-31.0, -21.0)
BILGE_LANDING_KERB, BILGE_LANDING = (-21.0, -20.0), (-20.0, -17.0)
BILGE_A_FLOOR, BILGE_B_FLOOR, BILGE_KERB = -17.5, -19.5, -14.4   # the Bilge's water stands at -14.3


def bilge():
    """R6: the landing by the door from R2's floor (y -14), chamber A (floor -17.5, 3 m down), the weir (a kerb),
    chamber B (floor -19.5, 5.5 m across, too wide to jump) and the boss door's ledge; nets from A up to the
    landing and from B up to the weir, so a fall into a dry pit never strands Link"""
    r = Room(ribs=True)
    X0, X1, Z0, Z1 = BILGE
    Y1, TOP = -9.0, HOLD_FLOOR
    r.ceiling(X0, X1, Z0, Z1, Y1)
    r.wall((X0, Z1), (X1, Z1), BILGE_B_FLOOR, Y1, (0, -1))
    r.wall((X1, Z0), (X0, Z0), BILGE_B_FLOOR, Y1, (0, 1))
    r.wall((X0, Z0), (X0, Z1), TOP, Y1, (1, 0), [(2.0, 5.0, TOP + 3.0)])     # the boss door to R7 (z -14..-11)
    r.wall((X1, Z1), (X1, Z0), TOP, Y1, (-1, 0), [(3.0, 6.0, TOP + 3.0)])    # from R2 (z -14..-11)
    r.pier(*BILGE_LEDGE, Z0, Z1, BILGE_B_FLOOR, TOP)
    r.pier(*BILGE_LEDGE_KERB, Z0, Z1, BILGE_B_FLOOR, BILGE_KERB, 'beam')
    r.floor(*BILGE_B, Z0, Z1, BILGE_B_FLOOR)
    r.pier(*BILGE_WEIR, Z0, Z1, BILGE_B_FLOOR, BILGE_KERB, 'beam', {'-x': [(3.0, 5.0)]})
    r.net((BILGE_WEIR[0], -13.0), (BILGE_WEIR[0], -11.0), BILGE_B_FLOOR, BILGE_KERB)
    r.floor(*BILGE_A, Z0, Z1, BILGE_A_FLOOR)
    r.pier(*BILGE_LANDING_KERB, Z0, Z1, BILGE_A_FLOOR, BILGE_KERB, 'beam', {'-x': [(3.0, 5.0)]})
    r.net((BILGE_LANDING_KERB[0], -13.0), (BILGE_LANDING_KERB[0], -11.0), BILGE_A_FLOOR, BILGE_KERB)
    r.pier(*BILGE_LANDING, Z0, Z1, BILGE_A_FLOOR, TOP)
    for x in (-36.0, -26.0):
        r.box(x - 0.25, x + 0.25, Y1 - 0.5, Y1, Z0, Z1)
    # dressing: chains down into both pits, a lantern over the landing, wreckage on the pits' floors
    chain(r, -27.0, -8.5, Y1, -15.5)
    chain(r, -35.5, -15.5, Y1, -16.5)
    chain(r, -22.0, -15.5, Y1, -13.0)
    lantern(r, -18.5, -8.6, Y1, 0.6)
    r.pipe('beam', (-23.2, BILGE_A_FLOOR + 0.35, -15.4), (-22.2, BILGE_A_FLOOR + 0.35, -15.4), 0.35, 12)
    r.box(-23.2, -22.2, BILGE_A_FLOOR, BILGE_A_FLOOR + 0.7, -15.8, -15.0, None, solid=True)
    debris(r, -29.5, -9.2, BILGE_A_FLOOR, 7)
    debris(r, -37.0, -9.4, BILGE_B_FLOOR, 8)
    obox(r, 'beam', -37.6, -15.1, BILGE_B_FLOOR, BILGE_B_FLOOR + 1.0, 0.5, 0.5, 35, solid=True)
    return r


VAULT = (-59.0, -41.0, -27.0, -9.0)            # R7, floor -19, ceiling -10; its water stands at -14.3
VAULT_FLOOR, VAULT_TOP, VAULT_KERB = -19.0, -14.0, -14.4
VAULT_BALCONY, VAULT_BALCONY_KERB = (-44.0, -41.0, -15.0, -9.0), (-45.0, -44.0, -15.0, -9.0)
VAULT_GALLERY, VAULT_GALLERY_KERB = (-59.0, -56.0, -27.0, -9.0), (-56.0, -55.0, -27.0, -9.0)
VAULT_ISLAND = (-51.0, -48.0, -21.5, -18.5)
VAULT_WELL, VAULT_WELL_TOP, VAULT_WELL_FLOOR = (-51.0, -48.0, -18.5, -15.0), -15.5, -17.5
VAULT_ALCOVE = (-50.0, -47.0, -30.0, -27.0)    # mooring 2, at floor level in the south wall
VAULT_NOOK, VAULT_NOOK_MOUTH = (-52.5, -47.5, -9.0, -5.0), (-51.0, -49.0)   # the treasure nook, behind the grating


def strongroom():
    """R7: the balcony by the boss door (y -14) with a net down to the floor (-19), the far gallery (-14), the
    island and the walled well in the middle (as in the bow), an alcove at floor level in the south wall, and the
    treasure nook in the north wall behind the grating"""
    r = Room(ribs=True)
    X0, X1, Z0, Z1 = VAULT
    Y0, Y1 = VAULT_FLOOR, -10.0
    r.floor(X0, X1, Z0, Z1, Y0)
    r.ceiling(X0, X1, Z0, Z1, Y1)
    NX0, NX1, NZ0, NZ1 = VAULT_NOOK
    MX0, MX1 = VAULT_NOOK_MOUTH
    AX0, AX1, AZ0, AZ1 = VAULT_ALCOVE
    r.wall((X0, Z1), (X1, Z1), Y0, Y1, (0, -1), [(MX0 - X0, MX1 - X0, Y0 + 3.0)])
    r.wall((X1, Z0), (X0, Z0), Y0, Y1, (0, 1), [(X1 - AX1, X1 - AX0, Y0 + 3.0)])
    r.wall((X0, Z0), (X0, Z1), Y0, Y1, (1, 0))
    r.wall((X1, Z1), (X1, Z0), VAULT_TOP, Y1, (-1, 0), [(2.0, 5.0, VAULT_TOP + 3.0)])   # the boss door (z -14..-11)
    r.wall((X1, VAULT_BALCONY[2]), (X1, Z0), Y0, VAULT_TOP, (-1, 0))
    # the nook: floor, ceiling 3.5 m up, its walls, and a pad of trim where the warp waits
    NY1 = Y0 + 3.0
    r.floor(NX0, NX1, NZ1 - 4.0, NZ1, Y0)
    r.ceiling(NX0, NX1, NZ0, NZ1, NY1)
    r.wall((NX0, NZ1), (NX1, NZ1), Y0, NY1, (0, -1))
    r.wall((NX1, NZ1), (NX1, NZ0), Y0, NY1, (-1, 0))
    r.wall((NX0, NZ0), (NX0, NZ1), Y0, NY1, (1, 0))
    r.wall((MX0, NZ0), (NX0, NZ0), Y0, NY1, (0, 1))
    r.wall((NX1, NZ0), (MX1, NZ0), Y0, NY1, (0, 1))
    r.box(-50.5, -49.5, Y0, Y0 + 0.05, -7.5, -6.5, 'trim', solid=True)
    # the alcove
    r.floor(AX0, AX1, AZ0, AZ1, Y0)
    r.ceiling(AX0, AX1, AZ0, AZ1, Y0 + 3.0)
    r.wall((AX1, AZ0), (AX0, AZ0), Y0, Y0 + 3.0, (0, 1))
    r.wall((AX0, AZ0), (AX0, AZ1), Y0, Y0 + 3.0, (1, 0))
    r.wall((AX1, AZ1), (AX1, AZ0), Y0, Y0 + 3.0, (-1, 0))
    # the balcony, its kerb and the net down; the far gallery and its kerb (no net: reached only by water)
    r.pier(*VAULT_BALCONY, Y0, VAULT_TOP)
    r.pier(*VAULT_BALCONY_KERB, Y0, VAULT_KERB, 'beam', {'-x': [(2.0, 4.0)]})
    r.net((VAULT_BALCONY_KERB[0], -13.0), (VAULT_BALCONY_KERB[0], -11.0), Y0, VAULT_KERB)
    r.pier(*VAULT_GALLERY, Y0, VAULT_TOP)
    r.pier(*VAULT_GALLERY_KERB, Y0, VAULT_KERB, 'beam')
    # the island and the well north of it, as in the bow: walls 1.2 m under the water, a raised floor, a gap east
    r.pier(*VAULT_ISLAND, Y0, VAULT_KERB, 'beam')
    wx0, wx1, wz0, wz1 = VAULT_WELL
    T = 0.25
    r.pier(wx0 + T, wx1 - T, wz0, wz1 - T, Y0, VAULT_WELL_FLOOR)
    r.box(wx0, wx0 + T, Y0, VAULT_WELL_TOP, wz0, wz1, 'beam', solid=True)
    r.box(wx0 + T, wx1 - T, Y0, VAULT_WELL_TOP, wz1 - T, wz1, 'beam', solid=True)
    GZ0, GZ1 = -17.5, -16.0
    r.box(wx1 - T, wx1, Y0, VAULT_WELL_TOP, wz0, GZ0, 'beam', solid=True)
    r.box(wx1 - T, wx1, Y0, VAULT_WELL_TOP, GZ1, wz1, 'beam', solid=True)
    r.box(wx1 - T, wx1, Y0, VAULT_WELL_FLOOR, GZ0, GZ1, 'beam', solid=True)
    for z in (-21.0, -15.0):
        r.box(X0, X1, Y1 - 0.5, Y1, z - 0.25, z + 0.25)
    # the captain's hoard: strongboxes along the north and south walls clear of the nook, the alcove and the
    # fighters, barrels on the far gallery, lanterns from the beams, a chain in the corner
    strongbox(r, -55.2, -54.2, -9.9, -9.3, Y0)
    strongbox(r, -54.0, -53.2, -9.9, -9.3, Y0, 0.5)
    strongbox(r, -55.0, -54.4, -9.85, -9.35, Y0 + 0.72, 0.4)
    strongbox(r, -46.4, -45.4, -9.9, -9.3, Y0)
    strongbox(r, -55.2, -54.2, -26.7, -26.1, Y0)
    strongbox(r, -44.6, -43.6, -26.7, -26.1, Y0)
    strongbox(r, -43.4, -42.6, -26.7, -26.1, Y0, 0.5)
    for x, z in ((-58.4, -26.4), (-58.4, -9.6), (-57.7, -26.4)):
        barrel(r, x, z, VAULT_TOP)
    for x, z in ((-45.0, -21.0), (-54.0, -15.0), (-54.0, -21.0)):
        lantern(r, x, z, Y1 - 0.5, 1.5)
    chain(r, -41.5, -26.5, Y1, -17.0)
    debris(r, -45.5, -18.0, Y0, 9)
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
    """a 64 x 64 PNG of our own: 'water' dark sea-green with faint ripples, 'iron' verdigris bronze, 'wood' brown staves"""
    import zlib
    rows = []
    for y in range(64):
        row = bytearray([0])
        for x in range(64):
            if kind == 'water':
                v = 0.5 + 0.5 * math.sin(x * 0.4 + math.sin(y * 0.3) * 2.0)
                row += bytes((int(8 + 10 * v), int(28 + 16 * v), int(30 + 16 * v)))
            elif kind == 'iron':
                v = 0.5 + 0.5 * math.sin(x * 0.7) * math.sin(y * 0.5 + x * 0.1)
                row += bytes((int(52 + 18 * v), int(64 + 22 * v), int(56 + 16 * v)))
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
    """a capstan, 1 m high: an iron foot with its pawls, a ribbed drum (whelps) between iron bands, the drumhead
    with four square bar sockets and an iron cap; bare (the Capstan Bar is the item), or with its four bars (the
    Main Pump)"""
    r = Room()
    r.lathe('iron', 0, 0, [(0.0, 0.5), (0.1, 0.5), (0.14, 0.44)], 8)
    for k in range(8):   # the pawls the drum's foot ratchets against
        a = 2 * math.pi * (k + 0.5) / 8
        x, z = 0.4 * math.sin(a), 0.4 * math.cos(a)
        r.box(x - 0.04, x + 0.04, 0.14, 0.22, z - 0.04, z + 0.04, 'iron')
    r.lathe('wood', 0, 0, [(0.14, 0.36), (0.3, 0.34), (0.55, 0.27), (0.76, 0.29)], 16, 0.18, cap=False)
    for y, rad in ((0.16, 0.37), (0.72, 0.3)):
        r.lathe('iron', 0, 0, [(y, rad), (y + 0.06, rad)], 16, 0.0, cap=False)
    r.lathe('wood', 0, 0, [(0.76, 0.44), (0.96, 0.44)], 16)
    for k in range(4):
        a = k * math.pi / 2
        ca, sa = math.cos(a), math.sin(a)
        c = (0.445 * ca, 0.86, 0.445 * sa)
        t = (-sa, 0.0, ca)
        pts = [tuple(c[i] + t[i] * dx + (0, dy, 0)[i] for i in range(3)) for dx, dy in ((-0.06, -0.06), (0.06, -0.06), (0.06, 0.06), (-0.06, 0.06))]
        r.tquad('iron', pts, [(0, 0), (1, 0), (1, 1), (0, 1)], (ca, 0, sa))
    r.lathe('iron', 0, 0, [(0.96, 0.2), (1.0, 0.2), (1.04, 0.1)], 12)
    if bars:
        for k in range(4):
            a = k * math.pi / 2
            ca, sa = round(math.cos(a)), round(math.sin(a))
            r.pipe('wood', (0.3 * ca, 0.86, 0.3 * sa), (1.25 * ca, 0.86, 1.25 * sa), 0.045, 8)
    return r


def crane():
    """the crane (P14): a post 6.6 m high with a boom 7.5 m long along +z; the grapple point is under the boom's tip"""
    r = Room()
    r.box(-0.2, 0.2, 0.0, 6.6, -0.2, 0.2, 'wood', solid=True)
    r.box(-0.15, 0.15, 6.0, 6.5, -0.3, 7.5, 'wood', solid=True)
    r.box(-0.05, 0.05, 4.2, 6.0, 0.3, 2.0, 'wood')   # the brace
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
        for mname, (pos, nrm, uv, idx, shade) in parts.items():
            p, n, t = floats(pos, 3), floats(nrm, 3), floats(uv, 2)
            extra = {} if textures or mesh_name.endswith('_col') else {'COLOR_0': floats([(v, v, v, 1.0) for v in shade], 4)}
            accessors.append({'bufferView': view(struct.pack('<%dH' % len(idx), *idx)), 'componentType': 5123, 'count': len(idx), 'type': 'SCALAR'})
            if mname not in mat_index:
                mat_index[mname] = len(materials)
                material = {'name': mname}
                if textures and mname in textures:
                    images.append({'bufferView': view(textures[mname]), 'mimeType': 'image/png'})
                    tex.append({'source': len(images) - 1, 'sampler': 0})
                    material['pbrMetallicRoughness'] = {'baseColorTexture': {'index': len(tex) - 1}, 'metallicFactor': 0.0}
                materials.append(material)
            prims.append({'attributes': dict({'POSITION': p, 'NORMAL': n, 'TEXCOORD_0': t}, **extra), 'indices': len(accessors) - 1, 'material': mat_index[mname]})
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


ROOMS = {'gun_deck': gun_deck, 'crew_quarters': crew_quarters, 'cargo_hold': cargo_hold, 'pump_room': pump_room, 'bosun_store': bosun_store,
         'bow_tank': bow_tank, 'bilge': bilge, 'strongroom': strongroom}

if __name__ == '__main__':
    here = Path(__file__).parent
    for rname, make in ROOMS.items():
        (here / (rname + '.glb')).write_bytes(glb(make(), rname))
    for mname, make, tex_name in (('water', water, 'water'), ('hold_water', hold_water, 'water'), ('capstan_bar', capstan_bar, 'wood'), ('grate', grate, 'iron'),
                                     ('crane', crane, 'wood')):
        (here / (mname + '.glb')).write_bytes(glb(make(), mname, {tex_name: texture(tex_name)}))
    for mname, make in (('capstan', capstan), ('capstan_bars', capstan_bars)):
        (here / (mname + '.glb')).write_bytes(glb(make(), mname, {'wood': texture('wood'), 'iron': texture('iron')}))
    (here / 'bell.glb').write_bytes(glb(bell(), 'bell', {'wood': texture('wood'), 'iron': texture('iron')}))
    (here / 'capstan_bar.png').write_bytes(icon())
