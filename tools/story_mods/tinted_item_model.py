#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""A game item model in another colour, built from the player's own game files.

The built-in Heat tunic (runtime/src/mods/heat_tunic.h) holds up the hero's clothes the way the game
shows them when Link gets them (Common/Object/Vfuku.szs), red instead of green. Nothing from the game
is in this file: the model, its textures and its shader archive are read from the player's
installation, and the output goes only to the player's model cache.

What changes: the single model is renamed to the archive identity (the held-model presenter loads
<identity>.bmd from the archive <identity>), and in every BC1 texture each block's two endpoint
colours whose hue is green get the red hue, their saturation and value kept, so the shading and the
dark folds stay as they are; the belt, the buckle and the white keep their colours. A block whose endpoint order flips is put back in order with
its indices remapped, so BC1's four-colour and three-colour modes stay what they were.

Output: <out> = Yaz0(SARC) with <identity>.bfres and <identity>.sharcfb (the model's own shader archive,
which the game looks up by model name), and one JSON line: identity, archive_bytes, textures.
"""
import argparse
import json
import os
import re
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import notebook_model as base  # noqa: E402

BuildError = base.BuildError
BC1 = (0x031, 0x431)  # GX2_SURFACE_FORMAT_T_BC1_UNORM / _SRGB


def require(ok, message):
    if not ok:
        raise BuildError(message)


RED_HUE = 356.0  # degrees: the Heat Tunic's red (link_appearance's "Red" tunic, E52B36)


def red_for_green(c):
    """An RGB565 colour whose hue is green (65..170 degrees) turned red, its saturation and value kept."""
    r, g, b = ((c >> 11) & 31) / 31.0, ((c >> 5) & 63) / 63.0, (c & 31) / 31.0
    v, low = max(r, g, b), min(r, g, b)
    if v <= 0 or v == low or g != v:
        return c
    s = (v - low) / v
    h = 60.0 * ((b - r) / (v - low) + 2.0)
    if not 65.0 <= h <= 170.0:
        return c
    h = RED_HUE / 60.0
    i = int(h) % 6
    f = h - int(h)
    p, q, t = v * (1 - s), v * (1 - s * f), v * (1 - s * (1 - f))
    r, g, b = [(v, t, p), (q, v, p), (p, v, t), (p, q, v), (t, p, v), (v, p, q)][i]
    return (round(r * 31) << 11) | (round(g * 63) << 5) | round(b * 31)


def tint_blocks(data):
    """Every 8-byte BC1 block (little-endian endpoints, then 2-bit indices) with its green endpoints made red."""
    out = bytearray(data)
    for at in range(0, len(out) - 7, 8):
        c0, c1, bits = struct.unpack_from('<HHI', out, at)
        n0, n1 = red_for_green(c0), red_for_green(c1)
        if (n0, n1) == (c0, c1):
            continue
        four = c0 > c1
        if four != (n0 > n1) and n0 != n1:
            # the order flipped: swap the endpoints and remap the indices (0<->1, and 2<->3 in four-colour mode)
            n0, n1 = n1, n0
            remap = (1, 0, 3, 2) if four else (1, 0, 2, 3)
            bits = sum(remap[(bits >> (2 * i)) & 3] << (2 * i) for i in range(16))
        elif four and n0 == n1:
            bits = 0  # equal endpoints read as three-colour mode: index 0 (the one colour) everywhere, never transparent
        struct.pack_into('<HHI', out, at, n0, n1, bits)
    return bytes(out)


def build(game, archive, identity):
    require(re.fullmatch(r'[a-z][a-z0-9_]{0,30}', identity) is not None, 'identity must be 1-31 lowercase ASCII identifier characters')
    require(re.fullmatch(r'[A-Za-z0-9_]+\.szs', archive) is not None, 'invalid source archive name')
    path = os.path.join(game, 'content', 'Common', 'Object', archive)
    require(os.path.isfile(path), 'the item model is not in your game files')
    with open(path, 'rb') as f:
        files = dict(base.shaderprep.sarc(base.shaderprep.yaz0(f.read())))
    models = [k for k in files if k.endswith('.bfres')]
    shaders = [k for k in files if k.endswith('.sharcfb')]
    require(len(files) == 2 and len(models) == 1 and len(shaders) == 1, 'unexpected item model archive')
    f = base.Bfres(files[models[0]])
    dictionary = f.rel(0x20)
    entries = f.dict(dictionary)
    require(len(entries) == 1, 'expected one model')
    fm = entries[0][1]
    # rename the model: a new string (big-endian length, then NUL-terminated), the one-entry Patricia tree
    at = f.append(struct.pack('>I', len(identity)) + identity.encode() + b'\0', 4) + 4
    f.set_rel(fm + 4, at)
    f.set_rel(dictionary + 8 + 16 + 8, at)
    bit = (len(identity) - 1) * 8 + (ord(identity[-1]).bit_length() - 1)
    f.put('IHH', dictionary + 8, 0xffffffff, 1, 0)
    f.put('IHH', dictionary + 24, bit, 0, 1)
    tinted = 0
    for _, texture in f.dict(f.rel(0x24)):
        require(bytes(f.b[texture:texture + 4]) == b'FTEX', 'expected a texture')
        if f.u32(texture + 0x18) not in BC1:
            continue
        for rel, size in ((0xB0, 0x24), (0xB4, 0x2C)):  # the image, then its mipmaps
            n, start = f.u32(texture + size), f.rel(texture + rel)
            if n and start > 0:
                require(start + n <= len(f.b), 'texture data outside the model')
                f.b[start:start + n] = tint_blocks(bytes(f.b[start:start + n]))
        tinted += 1
    require(tinted > 0, 'the model has no colour texture to tint')
    f.append(b'', 0x1000)
    f.put('I', 0xC, len(f.b))
    require(f.dict(f.rel(0x20))[0][0] == identity, 'the model was not renamed')
    packed = base.yaz0_stored(base.sarc({identity + '.bfres': bytes(f.b), identity + '.sharcfb': files[shaders[0]]}))
    return packed, tinted


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--game', required=True)
    p.add_argument('--archive', required=True, help='Common/Object archive, e.g. Vfuku.szs')
    p.add_argument('--identity', required=True)
    p.add_argument('--out', required=True)
    a = p.parse_args()
    try:
        packed, tinted = build(a.game, a.archive, a.identity)
        directory = os.path.dirname(os.path.abspath(a.out))
        os.makedirs(directory, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=directory, prefix='.tinted-', delete=False) as t:
            t.write(packed)
        os.replace(t.name, a.out)
    except (BuildError, OSError, ValueError, KeyError, IndexError, struct.error) as e:
        print('error: %s' % e)
        return 1
    print(json.dumps({'identity': a.identity, 'archive_bytes': len(packed), 'textures': tinted}))
    return 0


if __name__ == '__main__':
    sys.exit(main())
