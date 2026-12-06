#!/usr/bin/env python3
# Test aid (docs/great-sea-overhaul.md): a portable state (written in the boat or near it) moved to another sea place,
# with Link on the boat.
# usage: portable_state_place.py src dst room x z angle_deg: the portable state with Link on the boat at (x, z) in sea room `room`
import sys, zlib, re
src, dst, room, x, z, ang = sys.argv[1], sys.argv[2], int(sys.argv[3]), float(sys.argv[4]), float(sys.argv[5]), float(sys.argv[6])
t = open(src).read()
t = t[:t.index("checksum =")]
a = int(round(ang / 360 * 65536)) % 65536; a = a - 65536 if a >= 32768 else a
for k, v in {"start_room": room, "room": room, "on_ship": 1, "link_proc": 0x86, "link_pos": f"{x:.0f} 0 {z:.0f}",
             "ship_pos": f"{x:.0f} 0 {z:.0f}", "ship_angle_y": a, "link_angle_y": a}.items():
    t = re.sub(rf"(?m)^{k} = .*$", f"{k} = {v}", t)
open(dst, "w").write(t + "checksum = crc32:%08X\n" % zlib.crc32(t.encode()))
