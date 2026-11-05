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


def core_bmp(width, height, bpp, colours, pixel):
    """An OS/2 1.x bitmap: a 12-byte BITMAPCOREHEADER and RGBTRIPLE colours,
    the form CARDS.DLL keeps most of its cards in."""
    bits = rows_bottom_up(width, height, bpp, pixel)
    head = struct.pack("<IHHHH", 12, width, height, 1, bpp)
    head += b"".join(bytes((b, g, r)) for r, g, b in colours)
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


def q53_c1():
    return core_bmp(16, 8, 1, [(0, 0, 128), (255, 255, 0)],
                    lambda x, y: 1 if (x * 3 + y) % 5 < 2 or y == 0 else 0)


def q53_c4():
    return core_bmp(16, 8, 4, VGA, lambda x, y: (x * 3 + y * 5) % 16)


def q53_c8():
    ramp = [((i * 13) & 0xFF, (i * 7 + 40) & 0xFF, (255 - i * 2) & 0xFF) for i in range(128)]
    return core_bmp(16, 8, 8, ramp, lambda x, y: (y * 16 + x * 5) % 128)


def q53_c24():
    return core_bmp(15, 7, 24, [], lambda x, y: ((x * 17) & 0xFF, (y * 36) & 0xFF,
                                                 ((x + y) * 9) & 0xFF))


def q37_mask(size):
    """Transparent 4x4 corners, opaque elsewhere."""
    corner = 4 if size >= 32 else 2
    return lambda x, y: (x < corner or x >= size - corner) and (y < corner or y >= size - corner)


def q37_picture(size, marker):
    """A black border, a diagonal of yellow, cyan elsewhere, and a 4x4 block of the
    image's own marker at 2,2, so a drawn icon says which of its images it was."""
    def pixel(x, y):
        if 2 <= x < 6 and 2 <= y < 6:
            return marker
        if x == 0 or y == 0 or x == size - 1 or y == size - 1:
            return 0
        if x == y:
            return 11
        return 14
    return pixel


def q37_icon():
    ramp = [VGA[i] if i < 16 else ((i * 7) & 0xFF, (i * 13) & 0xFF, (i * 29) & 0xFF)
            for i in range(256)]
    ramp[200] = (0, 128, 255)
    mono = icon_image(32, 1, [(0, 0, 0), (255, 255, 255)],
                      lambda x, y: 1 if (x // 4 + y // 4) % 2 else 0, q37_mask(32))
    four = icon_image(32, 4, VGA, q37_picture(32, 9), q37_mask(32))
    eight_picture = q37_picture(32, 200)
    eight = icon_image(32, 8, ramp, eight_picture, q37_mask(32))
    small = icon_image(16, 4, VGA, q37_picture(16, 12), q37_mask(16))
    return icon_file(1, [(32, 1, 2, mono, None), (32, 4, 16, four, None),
                         (32, 8, 0, eight, None), (16, 4, 16, small, None)])


def q37_small():
    small = icon_image(16, 4, VGA, q37_picture(16, 13), q37_mask(16))
    return icon_file(1, [(16, 4, 16, small, None)])


def q37_cursor():
    def pixel(x, y):
        return 0 if (x == 5 or y == 7) and x < 16 and y < 16 else 1

    def mask(x, y):
        return not ((x == 5 or y == 7) and x < 16 and y < 16) and not (x < 16 and y < 16)
    image = icon_image(32, 1, [(0, 0, 0), (255, 255, 255)], pixel, mask)
    return icon_file(2, [(32, 1, 2, image, (5, 7))])


def q37_gray():
    colours = [(0, 0, 0), (128, 128, 128), (192, 192, 192), (223, 223, 223),
               (255, 255, 255), (255, 0, 0), (0, 255, 0)]

    def pixel(x, y):
        if x == 0 and y == 0:
            return 5
        if x == 0 and y == 7:
            return 6
        return 1 + (x // 4)
    return bmp(16, 8, 8, colours, pixel)


# ---- run 3: the COMCTL32 probes and the apps ---------------------------------

# Light magenta is the colour key of the image strips, light grey the toolbar
# strips' background (COMCTL32 maps C0C0C0 to the button face).
KEY = 13
FACE = 7


def shape(kind, size, x, y):
    """True inside shape <kind> drawn in a size x size cell (1-pixel margin)."""
    lo, hi = 1, size - 2
    mid2 = size - 1                       # twice the centre
    dx, dy = 2 * x - mid2, 2 * y - mid2   # offsets from the centre, doubled
    radius2 = (size - 3) * (size - 3)     # (2r)^2 for r = (size - 3) / 2
    if not (lo <= x <= hi and lo <= y <= hi):
        return False
    if kind == 0:                         # square
        return True
    if kind == 1:                         # disc
        return dx * dx + dy * dy <= radius2
    if kind == 2:                         # triangle, apex up
        return abs(dx) <= (y - lo) * (size - 3) // (size - 3 or 1)
    if kind == 3:                         # diamond
        return abs(dx) + abs(dy) <= size - 3
    if kind == 4:                         # cross
        return abs(dx) <= size // 4 or abs(dy) <= size // 4
    if kind == 5:                         # ring
        d = dx * dx + dy * dy
        return radius2 // 3 <= d <= radius2
    if kind == 6:                         # bars
        return (y // max(1, size // 8)) % 2 == 0
    return (x // max(1, size // 8) + y // max(1, size // 8)) % 2 == 0   # checker


SHAPE_COLOURS = [9, 10, 12, 11, 14, 1, 2, 4]


def strip(count, size, height, background, colours, outline=0):
    """count cells of size x height side by side, cell i holding shape i % 8 in
    colours[i % 8] with an outline row and column of <outline> at its top left."""
    def pixel(x, y):
        cell, cx = divmod(x, size)
        kind = cell % 8
        if cx == 1 and y == 1:
            return outline
        if shape(kind, min(size, height), cx, y):
            return colours[kind]
        return background
    return pixel


def strip_mask(count, size, height):
    """1 where strip() left the background, as an image list's mask wants."""
    def pixel(x, y):
        cell, cx = divmod(x, size)
        if cx == 1 and y == 1:
            return 0
        return 0 if shape(cell % 8, min(size, height), cx, y) else 1
    return pixel


def cc16():
    return bmp(128, 16, 4, VGA, strip(8, 16, 16, KEY, SHAPE_COLOURS))


def cc16_mask():
    return bmp(128, 16, 1, [(0, 0, 0), (255, 255, 255)], strip_mask(8, 16, 16))


def cc32():
    return bmp(256, 32, 4, VGA, strip(8, 32, 32, KEY, SHAPE_COLOURS))


def cctb():
    return bmp(128, 15, 4, VGA, strip(8, 16, 15, FACE, SHAPE_COLOURS))


def ring_icon(size, colour):
    def pixel(x, y):
        if shape(5, size, x, y):
            return colour
        if shape(4, size, x, y):
            return 0
        return 15
    return icon_image(size, 4, VGA, pixel, lambda x, y: not shape(1, size, x, y))


def cci():
    return icon_file(1, [(32, 4, 16, ring_icon(32, 9), None),
                         (16, 4, 16, ring_icon(16, 12), None)])


def sheet_icon(size, lines, fold):
    """A white sheet with a black border, <lines> dark blue text lines and a
    red margin; the corner is cut when <fold>."""
    edge = size // 8

    def inside(x, y):
        if not (edge <= x < size - edge and 0 <= y < size):
            return False
        return not (fold and x - (size - edge - 1) + edge * 2 > y)

    def pixel(x, y):
        if not inside(x, y):
            return 0
        if x == edge or x == size - edge - 1 or y == 0 or y == size - 1:
            return 0
        if fold and x - (size - edge - 1) + edge * 2 == y - 1:
            return 0
        if x == edge + size // 6:
            return 9
        step = max(2, (size - 4) // (lines + 1))
        if x > edge + size // 6 + 1 and x < size - edge - 2 and y % step == 0 and y > 2 and \
                y < size - 2:
            return 4
        return 15
    return icon_image(size, 4, VGA, pixel, lambda x, y: not inside(x, y))


def npad2_icon():
    return icon_file(1, [(32, 4, 16, sheet_icon(32, 6, True), None),
                         (16, 4, 16, sheet_icon(16, 3, True), None)])


def npad2_doc():
    return icon_file(1, [(32, 4, 16, sheet_icon(32, 8, False), None),
                         (16, 4, 16, sheet_icon(16, 4, False), None)])


def npad2_tb():
    def pixel(x, y):
        cell, cx = divmod(x, 16)
        if cell == 0:   # three tabs over a page
            if 7 <= y <= 13 and 1 <= cx <= 14:
                return 0 if y in (7, 13) or cx in (1, 14) else 15
            for start in (1, 6, 11):
                if 3 <= y <= 6 and start <= cx <= start + 3:
                    return 0 if y == 3 or cx in (start, start + 3) else (4 if start == 1 else 15)
            return FACE
        # two overlapping windows
        for left, top, colour in ((1, 2, 4), (5, 6, 12)):
            if left <= cx <= left + 9 and top <= y <= top + 7:
                if y == top or y == top + 1:
                    return colour
                return 0 if cx in (left, left + 9) or y == top + 7 else 15
        return FACE
    return bmp(32, 15, 4, VGA, pixel)


def gallery_icon_image(size):
    half = size // 2
    colours = [9, 10, 12, 11]

    def pixel(x, y):
        if x in (0, half - 1, half, size - 1) or y in (0, half - 1, half, size - 1):
            return 0
        return colours[(2 if y >= half else 0) + (1 if x >= half else 0)]
    return icon_image(size, 4, VGA, pixel, lambda x, y: False)


def gallery_icon():
    return icon_file(1, [(32, 4, 16, gallery_icon_image(32), None),
                         (16, 4, 16, gallery_icon_image(16), None)])


GALLERY_COLOURS = [12, 9, 10, 0, 3, 6, 5, 8]


def gal16():
    return bmp(128, 16, 4, VGA, strip(8, 16, 16, KEY, GALLERY_COLOURS))


def gal32():
    return bmp(256, 32, 4, VGA, strip(8, 32, 32, KEY, GALLERY_COLOURS))


def galtb():
    return bmp(128, 15, 4, VGA, strip(8, 16, 15, FACE, GALLERY_COLOURS))


def shotsu_icon():
    return icon_file(1, [(32, 4, 16, ring_icon(32, 10), None),
                         (16, 4, 16, ring_icon(16, 10), None)])


PICTURES = {
    "SRC/PROBE/CC16.BMP": cc16,
    "SRC/PROBE/CCMASK.BMP": cc16_mask,
    "SRC/PROBE/CC32.BMP": cc32,
    "SRC/PROBE/CCTB.BMP": cctb,
    "SRC/PROBE/CCI.ICO": cci,
    "SRC/APPS/NPAD2.ICO": npad2_icon,
    "SRC/APPS/NPAD2D.ICO": npad2_doc,
    "SRC/APPS/NPAD2TB.BMP": npad2_tb,
    "SRC/APPS/GALLERY.ICO": gallery_icon,
    "SRC/APPS/GAL16.BMP": gal16,
    "SRC/APPS/GAL32.BMP": gal32,
    "SRC/APPS/GALTB.BMP": galtb,
    "SRC/APPS/SHOTSU.ICO": shotsu_icon,
    "SRC/PROBE/Q37I.ICO": q37_icon,
    "SRC/PROBE/Q37S.ICO": q37_small,
    "SRC/PROBE/Q37C.CUR": q37_cursor,
    "SRC/PROBE/Q37G.BMP": q37_gray,
    "SRC/PROBE/Q34B1.BMP": q34_b1,
    "SRC/PROBE/Q34B4.BMP": q34_b4,
    "SRC/PROBE/Q34B8.BMP": q34_b8,
    "SRC/PROBE/Q34B24.BMP": q34_b24,
    "SRC/PROBE/Q53C1.BMP": q53_c1,
    "SRC/PROBE/Q53C4.BMP": q53_c4,
    "SRC/PROBE/Q53C8.BMP": q53_c8,
    "SRC/PROBE/Q53C24.BMP": q53_c24,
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
