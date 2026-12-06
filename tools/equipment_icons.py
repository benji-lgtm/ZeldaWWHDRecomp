#!/usr/bin/env python3
"""Draws the six upgrade icons (runtime/assets/equipment/<slug>.png, 128x128) from plain shapes, and makes the
tunic icons from the user's own pictures (their plain background cut away, the tunic centred and shrunk).

Original drawings and the user's pictures: nothing is taken from the game.
    python3 tools/equipment_icons.py
    python3 tools/equipment_icons.py zora-tunic=blue.png royal-tunic=yellow.png dark-heros-tunic=black.png
"""
import math
import os

from PIL import Image, ImageDraw

S = 512  # drawn large, then shrunk for smooth edges
OUT = 128
INK = (34, 28, 24, 255)


def canvas():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def poly(d, pts, fill, width=14):
    d.polygon(pts, fill=fill)
    d.line(pts + [pts[0]], fill=INK, width=width, joint="curve")


def rotated(pts, deg, cx=S / 2, cy=S / 2):
    a = math.radians(deg)
    return [(cx + (x - cx) * math.cos(a) - (y - cy) * math.sin(a), cy + (x - cx) * math.sin(a) + (y - cy) * math.cos(a))
            for x, y in pts]


def scabbard():
    im, d = canvas()
    body = [(226, 60), (286, 60), (296, 400), (256, 460), (216, 400)]
    poly(d, rotated(body, 35), (122, 74, 44, 255))
    for y0 in (110, 330):  # blue bands
        poly(d, rotated([(222, y0), (290, y0), (292, y0 + 34), (220, y0 + 34)], 35), (52, 96, 190, 255), 10)
    poly(d, rotated([(212, 30), (300, 30), (300, 70), (212, 70)], 35), (214, 178, 70, 255), 10)  # mouth
    return im


def boots():
    im, d = canvas()
    poly(d, [(170, 110), (290, 110), (300, 330), (400, 360), (410, 430), (160, 430)], (150, 92, 52, 255))
    d.line([(170, 160), (290, 160)], fill=INK, width=10)
    for i, (dx, dy) in enumerate([(0, 0), (30, 50), (60, 100)]):  # the wing
        poly(d, [(290, 170 + dy), (400 + dx, 120 + dy), (330 + dx // 2, 200 + dy)], (245, 245, 240, 255), 10)
    return im


def boomerang():
    im, d = canvas()
    pts = [(90, 160), (180, 120), (300, 300), (420, 200), (440, 300), (300, 420), (250, 410)]
    poly(d, pts, (236, 186, 40, 255))
    d.line([(150, 170), (290, 340), (420, 250)], fill=(255, 236, 150, 255), width=16, joint="curve")  # shine
    return im


def arrows():
    im, d = canvas()
    for deg in (-25, 25):
        shaft = [(248, 120), (264, 120), (264, 440), (248, 440)]
        poly(d, rotated(shaft, deg), (200, 206, 214, 255), 10)
        poly(d, rotated([(256, 40), (300, 130), (212, 130)], deg), (236, 240, 246, 255), 10)  # head
        poly(d, rotated([(256, 380), (300, 470), (256, 440), (212, 470)], deg), (150, 160, 176, 255), 10)  # fletching
    return im


def pendant():
    im, d = canvas()
    chain = (214, 178, 70, 255)
    d.line([(180, 70), (256, 180), (332, 70)], fill=chain, width=18, joint="curve")
    d.arc([180, 20, 332, 120], 180, 360, fill=chain, width=18)
    poly(d, [(256, 170), (360, 300), (256, 460), (152, 300)], (60, 170, 110, 255))
    poly(d, [(256, 210), (310, 300), (256, 380), (202, 300)], (140, 230, 170, 255), 8)
    return im


def charm():
    im, d = canvas()
    d.ellipse([86, 86, 426, 426], fill=(46, 132, 150, 255), outline=INK, width=14)
    d.ellipse([130, 130, 382, 382], outline=(214, 178, 70, 255), width=12)
    gold = (236, 200, 90, 255)  # an anchor
    d.line([(256, 160), (256, 360)], fill=gold, width=26)
    d.line([(206, 200), (306, 200)], fill=gold, width=20)
    d.arc([176, 250, 336, 380], 20, 160, fill=gold, width=24)
    d.ellipse([236, 130, 276, 170], outline=gold, width=12)
    return im


ICONS = {
    "heros-scabbard": scabbard,
    "pegasus-boots": boots,
    "golden-boomerang": boomerang,
    "silver-arrows": arrows,
    "magic-pendant": pendant,
    "mariners-charm": charm,
}

def from_picture(path):
    """The picture's background (the plain colour at its corners, flooded in from the edges) made transparent,
    the rest cropped, centred square with a little padding and shrunk to OUT."""
    from collections import deque
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    px = im.load()
    bg = px[0, 0]
    near = lambda c: sum(abs(c[i] - bg[i]) for i in range(3)) <= 60
    seen = bytearray(w * h)
    todo = deque((x, y) for x in range(w) for y in (0, h - 1)) + deque((x, y) for y in range(h) for x in (0, w - 1))
    while todo:
        x, y = todo.popleft()
        if not (0 <= x < w and 0 <= y < h) or seen[y * w + x] or not near(px[x, y]):
            continue
        seen[y * w + x] = 1
        px[x, y] = (0, 0, 0, 0)
        todo.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    im = im.crop(im.getbbox())
    side = int(max(im.size) * 1.08)
    sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    sq.alpha_composite(im, ((side - im.size[0]) // 2, (side - im.size[1]) // 2))
    return sq.resize((OUT, OUT), Image.LANCZOS)


if __name__ == "__main__":
    import sys
    out = os.path.join(os.path.dirname(__file__), "..", "runtime", "assets", "equipment")
    os.makedirs(out, exist_ok=True)
    if sys.argv[1:]:
        for arg in sys.argv[1:]:
            slug, path = arg.split("=", 1)
            from_picture(path).save(os.path.join(out, slug + ".png"))
            print(slug)
        sys.exit(0)
    for slug, draw in ICONS.items():
        draw().resize((OUT, OUT), Image.LANCZOS).save(os.path.join(out, slug + ".png"))
        print(slug)
