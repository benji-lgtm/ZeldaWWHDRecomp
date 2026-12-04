#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""tinted_item_model.py's recolour: green endpoints turn red, other colours and BC1 modes stay."""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tinted_item_model as t  # noqa: E402


def rgb565(r, g, b):
    return (round(r * 31 / 255) << 11) | (round(g * 63 / 255) << 5) | round(b * 31 / 255)


def channels(c):
    return ((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31


class Recolour(unittest.TestCase):
    def test_green_becomes_red_with_its_shade(self):
        for green in ((115, 153, 41), (40, 90, 30), (60, 200, 120)):
            r, g, b = channels(t.red_for_green(rgb565(*green)))
            self.assertGreater(r, g + 20)
            self.assertGreater(r, b)
            self.assertAlmostEqual(max(r, g, b), max(green), delta=12)  # the value (the shading) is kept

    def test_other_colours_stay(self):
        for other in ((255, 255, 255), (0, 0, 0), (90, 52, 24), (240, 200, 40), (40, 60, 200), (128, 128, 128)):
            c = rgb565(*other)
            self.assertEqual(t.red_for_green(c), c)

    def test_blocks_keep_their_mode_and_texels(self):
        dark, light = rgb565(30, 80, 20), rgb565(120, 200, 60)
        for c0, c1 in ((light, dark), (dark, light)):  # four-colour, then three-colour mode
            bits = 0b11100100 * 0x01010101
            out = t.tint_blocks(struct.pack('<HHI', c0, c1, bits))
            n0, n1, nbits = struct.unpack('<HHI', out)
            self.assertEqual(n0 > n1, c0 > c1)
            for i in range(16):  # each texel still picks the endpoint that was the lighter or the darker one
                old = (bits >> (2 * i)) & 3
                new = (nbits >> (2 * i)) & 3
                if old < 2:
                    was_light = (c0, c1)[old] == light
                    self.assertEqual(max(channels((n0, n1)[new])) > 150, was_light)
                else:
                    self.assertEqual(new >> 1, 1)

    def test_untouched_block(self):
        block = struct.pack('<HHI', rgb565(255, 255, 255), rgb565(90, 52, 24), 0x12345678)
        self.assertEqual(t.tint_blocks(block), block)


if __name__ == '__main__':
    unittest.main()
