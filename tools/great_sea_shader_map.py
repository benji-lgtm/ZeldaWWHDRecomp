#!/usr/bin/env python3
"""Which of the game's pixel shaders drew which pixels of one frame (Great Sea renderer, material work).

Input: the per-draw pictures of WWHD_DUMP_DRAWS=<frame>:all (Metal), named
draw_<frame>_<draw>_PS<addr>_<program hash>_CB<target>.png. For one colour target (default: the one most
draws went to at full size) each draw is compared with the target's previous picture; the pixels it changed
are its coverage. Writes:
  map.png        each pixel coloured by the last shader that changed it
  shaders.tsv    program hash, address, draws, pixels last owned, pixels touched, bounding box
  mask_<hash>.png  (--masks N) the N largest shaders' pixels over a dimmed frame
Pictures stay where they are; nothing here reads or writes game files.
"""
import argparse
import collections
import os
import re
import sys

import numpy as np
from PIL import Image

NAME = re.compile(r"draw_(\d+)_(\d+)_PS([0-9A-F]{8})_([0-9a-f]{16})_CB([0-9A-F]{8})\.png$")


def palette(i):
    rng = np.random.default_rng(i * 7919 + 1)
    return rng.integers(40, 256, 3).astype(np.uint8)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("dir")
    p.add_argument("--target", help="CB address (hex); default: the busiest full-size target")
    p.add_argument("--out", default=".")
    p.add_argument("--masks", type=int, default=0)
    p.add_argument("--threshold", type=int, default=2, help="per-channel change that counts (0-255)")
    a = p.parse_args()

    draws = []
    for f in os.listdir(a.dir):
        m = NAME.match(f)
        if m:
            draws.append((int(m.group(2)), m.group(3), m.group(4), m.group(5), os.path.join(a.dir, f)))
    if not draws:
        sys.exit("no draw_* pictures in " + a.dir)
    draws.sort()
    sizes = {}
    by_target = collections.Counter()
    for d in draws:
        if d[3] not in sizes:
            sizes[d[3]] = Image.open(d[4]).size
        by_target[d[3]] += 1
    target = a.target
    if not target:
        biggest = max(w * h for w, h in sizes.values())
        target = max((t for t in by_target if sizes[t][0] * sizes[t][1] == biggest), key=lambda t: by_target[t])
    target = target.upper()
    seq = [d for d in draws if d[3] == target]
    print("target CB%s %dx%d, %d draws (of %d)" % (target, *sizes[target], len(seq), len(draws)))

    os.makedirs(a.out, exist_ok=True)
    prev = None
    owner = None
    stats = {}
    for n, addr, h, _, path in seq:
        pic = Image.open(path)
        if pic.size != sizes[target]:  # the same address, another surface (the GamePad's picture)
            continue
        img = np.asarray(pic.convert("RGB")).astype(np.int16)
        if prev is None:
            prev = np.zeros_like(img)
            owner = np.full(img.shape[:2], -1, np.int32)
        changed = (np.abs(img - prev) > a.threshold).any(axis=2)
        prev = img
        s = stats.setdefault(h, {"addr": addr, "draws": 0, "touched": np.zeros(img.shape[:2], bool), "first": n})
        s["draws"] += 1
        s["touched"] |= changed
        owner[changed] = list(stats).index(h)
    keys = list(stats)
    rgb = np.zeros(owner.shape + (3,), np.uint8)
    for i in range(len(keys)):
        rgb[owner == i] = palette(i)
    Image.fromarray(rgb).save(os.path.join(a.out, "map.png"))
    final = prev.astype(np.uint8)
    rows = []
    for i, h in enumerate(keys):
        s = stats[h]
        own = int((owner == i).sum())
        t = s["touched"]
        ys, xs = np.nonzero(t)
        box = "%d,%d-%d,%d" % (xs.min(), ys.min(), xs.max(), ys.max()) if len(xs) else "-"
        rows.append((own, h, s["addr"], s["draws"], int(t.sum()), box, s["first"]))
    rows.sort(reverse=True)
    with open(os.path.join(a.out, "shaders.tsv"), "w") as f:
        f.write("hash\taddr\tdraws\towned\ttouched\tbox\tfirst_draw\n")
        for own, h, addr, nd, touched, box, first in rows:
            f.write("%s\t%s\t%d\t%d\t%d\t%s\t%d\n" % (h, addr, nd, own, touched, box, first))
    for own, h, *_ in rows[: a.masks]:
        m = owner == keys.index(h)
        out = (final * 0.25).astype(np.uint8)
        out[m] = final[m]
        Image.fromarray(out).save(os.path.join(a.out, "mask_%s.png" % h))
    print("%d shaders; map.png, shaders.tsv in %s" % (len(keys), a.out))


if __name__ == "__main__":
    main()
