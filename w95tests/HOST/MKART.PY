#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The probes' own pictures: bitmaps, icons and cursors drawn from simple rules,
# so that no picture of Windows 95's own ends up in this tree or in a trace.
# Every file is generated, byte for byte the same each time:
#
#   MKART.PY --write   writes them into GUEST/SRC/PROBE (and SRC/APPS)
#   MKART.PY --check   fails if a committed file differs from what it would write
#
# CHECK.PY runs --check, so a picture edited by hand is caught before SYNCIN.

import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GUEST = os.path.join(os.path.dirname(HERE), "GUEST")

# The 16 colours of the VGA palette, in Windows' order.
VGA = [
    (0, 0, 0), (128, 0, 0), (0, 128, 0), (128, 128, 0),
    (0, 0, 128), (128, 0, 128), (0, 128, 128), (192, 192, 192),
    (128, 128, 128), (255, 0, 0), (0, 255, 0), (255, 255, 0),
    (0, 0, 255), (255, 0, 255), (0, 255, 255), (255, 255, 255),
]


def rows_bottom_up(width, height, bpp, pixel):
    """Pixel rows, last row first, each padded to 4 bytes; pixel(x, y) is an
    index for bpp <= 8 and an (r, g, b) triple for 24."""
    out = bytearray()
    stride = ((width * bpp + 31) // 32) * 4
    for y in range(height - 1, -1, -1):
        row = bytearray()
        if bpp == 24:
            for x in range(width):
                r, g, b = pixel(x, y)
                row += bytes((b, g, r))
        else:
            per_byte = 8 // bpp
            for start in range(0, width, per_byte):
                value = 0
                for i in range(per_byte):
                    x = start + i
                    index = pixel(x, y) if x < width else 0
                    value |= index << (8 - bpp * (i + 1))
                row.append(value)
        row += bytes(stride - len(row))
        out += row
    return bytes(out)


def info_header(width, height, bpp, colours, image_size):
    return struct.pack("<IiiHHIIiiII", 40, width, height, 1, bpp, 0, image_size, 0, 0,
                       colours, 0)


def table(colours):
    return b"".join(bytes((b, g, r, 0)) for r, g, b in colours)


def bmp(width, height, bpp, colours, pixel):
    bits = rows_bottom_up(width, height, bpp, pixel)
    head = info_header(width, height, bpp, len(colours), len(bits)) + table(colours)
    offset = 14 + len(head)
    return struct.pack("<2sIHHI", b"BM", offset + len(bits), 0, 0, offset) + head + bits


def icon_image(size, bpp, colours, pixel, mask):
    """One image of an icon or cursor: a DIB of twice the height (XOR rows then
    the AND mask) as .ICO files hold it."""
    xor = rows_bottom_up(size, size, bpp, pixel)
    andm = rows_bottom_up(size, size, 1, lambda x, y: 1 if mask(x, y) else 0)
    head = info_header(size, size * 2, bpp, 0, len(xor) + len(andm))
    return head + table(colours) + xor + andm


def icon_file(kind, images):
    """kind 1 = icon, 2 = cursor; images = [(size, bpp, colour_count, data, hotspot)]."""
    out = bytearray(struct.pack("<HHH", 0, kind, len(images)))
    offset = 6 + 16 * len(images)
    blobs = []
    for size, bpp, colour_count, data, hotspot in images:
        planes, bits = (1, bpp) if kind == 1 else hotspot
        out += struct.pack("<BBBBHHII", size, size, colour_count if bpp < 8 else 0, 0,
                           planes, bits, len(data), offset)
        offset += len(data)
        blobs.append(data)
    for data in blobs:
        out += data
    return bytes(out)


# ---- the pictures -----------------------------------------------------------

def q34_b1():
    return bmp(16, 8, 1, [(0, 0, 0), (255, 255, 255)],
               lambda x, y: 1 if (x + y) % 3 == 0 or x == 0 or y == 7 else 0)


def q34_b4():
    return bmp(16, 8, 4, VGA, lambda x, y: (x + 2 * y) % 16)


def q34_b8():
    ramp = [((i * 8) & 0xFF, (255 - i * 4) & 0xFF, (i * 37) & 0xFF) for i in range(128)]
    return bmp(16, 8, 8, ramp, lambda x, y: y * 16 + x)


def q34_b24():
    return bmp(16, 8, 24, [], lambda x, y: ((x * 16) & 0xFF, y * 32, ((x ^ y) * 16) & 0xFF))


PICTURES = {
    "SRC/PROBE/Q34B1.BMP": q34_b1,
    "SRC/PROBE/Q34B4.BMP": q34_b4,
    "SRC/PROBE/Q34B8.BMP": q34_b8,
    "SRC/PROBE/Q34B24.BMP": q34_b24,
}


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    if mode not in ("--write", "--check"):
        print("usage: MKART.PY --write | --check", file=sys.stderr)
        return 2
    bad = 0
    for rel, make in sorted(PICTURES.items()):
        data = make()
        path = os.path.join(GUEST, rel)
        if mode == "--write":
            with open(path, "wb") as handle:
                handle.write(data)
            continue
        if not os.path.exists(path):
            print("MKART: %s is missing" % rel)
            bad += 1
        elif open(path, "rb").read() != data:
            print("MKART: %s differs from what MKART.PY writes" % rel)
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
