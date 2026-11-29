#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Takes icons and bitmaps out of a 32-bit PE executable, such as Windows 95's SHELL32.DLL.

  pe_resources.py icons FILE GROUP_ID OUT.ico
  pe_resources.py bitmap FILE BITMAP_ID OUT.bmp
  pe_resources.py strip FILE OUT.bmp BITMAP_ID...

An icon group becomes an .ico holding every picture the group lists, for
LoadImageA to choose among. A bitmap becomes a .bmp whose RLE4 or RLE8 runs
are decoded into plain rows: Windows 95's shell keeps its banner and its
pictures compressed, and the resource compiler and the kernel take them
plain. A strip lays bitmaps of one height side by side, in the order
given, as one 8-bit .bmp whose palette holds the colours of all of them:
COMCTL32's two toolbar strips, whose palettes differ, as a folder window
lines its buttons' pictures up.
"""

import os
import struct
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shell32_about  # noqa: E402  The PE resource walker.

RT_BITMAP = 2
RT_ICON = 3
RT_GROUP_ICON = 14
BI_RGB = 0
BI_RLE8 = 1
BI_RLE4 = 2


def fail(message):
    print("pe_resources: " + message, file=sys.stderr)
    sys.exit(1)


def icons_file(image, group):
    """Every picture of an icon group, as an .ico lays them out."""
    body = image.resource(RT_GROUP_ICON, group)
    count = struct.unpack_from("<H", body, 4)[0]
    pictures = []
    for index in range(count):
        width, height, colours, _, planes, bits, _, ident = struct.unpack_from(
            "<BBBBHHIH", body, 6 + 14 * index)
        pictures.append((width, height, colours, planes, bits, image.resource(RT_ICON, ident)))
    table = b""
    data = b""
    offset = 6 + 16 * count
    for width, height, colours, planes, bits, dib in pictures:
        table += struct.pack("<BBBBHHII", width, height, colours, 0, planes, bits, len(dib),
                             offset + len(data))
        data += dib
    return struct.pack("<HHH", 0, 1, count) + table + data


def decode_runs(runs, width, height, bits):
    """RLE4 or RLE8 runs as rows of pixel values, bottom row first; what no run sets is 0."""
    rows = [[0] * width for _ in range(height)]
    x = 0
    y = 0
    at = 0

    def put(value):
        nonlocal x
        if x < width and y < height:
            rows[y][x] = value
        x += 1

    while at + 1 < len(runs):
        count, value = runs[at], runs[at + 1]
        at += 2
        if count > 0:
            for index in range(count):
                if bits == 4:
                    put(value >> 4 if index % 2 == 0 else value & 0x0F)
                else:
                    put(value)
        elif value == 0:
            x = 0
            y += 1
        elif value == 1:
            break
        elif value == 2:
            x += runs[at]
            y += runs[at + 1]
            at += 2
        else:
            length = (value + 1) // 2 if bits == 4 else value
            for index in range(value):
                byte = runs[at + (index // 2 if bits == 4 else index)]
                if bits == 4:
                    put(byte >> 4 if index % 2 == 0 else byte & 0x0F)
                else:
                    put(byte)
            at += length + (length & 1)
    return rows


def bitmap_file(image, number):
    """A bitmap resource as a .bmp, its runs decoded."""
    data = image.resource(RT_BITMAP, number)
    size, width, height, planes, bits, compression = struct.unpack_from("<IiiHHI", data, 0)
    used = struct.unpack_from("<I", data, 32)[0]
    colours = used if used != 0 else (1 << bits if bits <= 8 else 0)
    palette = data[size:size + 4 * colours]
    pixels = data[size + 4 * colours:]
    if compression in (BI_RLE4, BI_RLE8):
        if (compression == BI_RLE4) != (bits == 4) or height <= 0:
            fail("bitmap %d: runs of %d-bit pixels" % (number, bits))
        rows = decode_runs(pixels, width, height, bits)
        stride = ((width * bits + 31) // 32) * 4
        plain = bytearray()
        for row in rows:
            packed = bytearray(stride)
            for x, value in enumerate(row):
                if bits == 4:
                    packed[x // 2] |= value << 4 if x % 2 == 0 else value
                else:
                    packed[x] = value
            plain += packed
        pixels = bytes(plain)
    elif compression != BI_RGB:
        fail("bitmap %d: compression %d" % (number, compression))
    header = bytearray(data[:size])
    struct.pack_into("<II", header, 16, BI_RGB, len(pixels))
    start = 14 + size + len(palette)
    return b"BM" + struct.pack("<IHHI", start + len(pixels), 0, 0, start) + bytes(header) + \
        palette + pixels


def strip_file(image, numbers):
    """Bitmaps @p numbers side by side, as one 8-bit .bmp whose palette holds both of theirs."""
    rows = None
    palette = []
    for number in numbers:
        plain = bitmap_file(image, number)
        start = struct.unpack_from("<I", plain, 10)[0]
        size, width, height, _, bits = struct.unpack_from("<IiiHH", plain, 14)
        if bits not in (4, 8) or height <= 0:
            fail("bitmap %d: a strip joins 4- and 8-bit pictures kept bottom-up" % number)
        colours = plain[14 + size:start]
        if rows is None:
            rows = [bytearray() for _ in range(height)]
        elif height != len(rows):
            fail("bitmap %d: not the first one's height" % number)
        stride = ((width * bits + 31) // 32) * 4
        for y, row in enumerate(rows):
            packed = plain[start + y * stride:start + (y + 1) * stride]
            for x in range(width):
                if bits == 8:
                    value = packed[x]
                else:
                    value = packed[x // 2] >> 4 if x % 2 == 0 else packed[x // 2] & 0x0F
                if 4 * value + 4 > len(colours):
                    fail("bitmap %d: colour %d past its palette" % (number, value))
                colour = bytes(colours[4 * value:4 * value + 3]) + b"\0"
                if colour not in palette:
                    palette.append(colour)
                row.append(palette.index(colour))
    width = len(rows[0])
    stride = (width + 3) & ~3
    pixels = b"".join(bytes(row) + bytes(stride - len(row)) for row in rows)
    header = struct.pack("<IiiHHIIiiII", 40, width, len(rows), 1, 8, BI_RGB, len(pixels), 0, 0,
                         len(palette), 0)
    start = 14 + len(header) + 4 * len(palette)
    return b"BM" + struct.pack("<IHHI", start + len(pixels), 0, 0, start) + header + \
        b"".join(palette) + pixels


def main():
    if len(sys.argv) >= 5 and sys.argv[1] == "strip":
        with open(sys.argv[2], "rb") as source:
            image = shell32_about.Image(source.read())
        made = strip_file(image, [int(number) for number in sys.argv[4:]])
        with open(sys.argv[3], "wb") as target:
            target.write(made)
        return
    if len(sys.argv) != 5 or sys.argv[1] not in ("icons", "bitmap"):
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    kind, path, number, out = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
    with open(path, "rb") as source:
        image = shell32_about.Image(source.read())
    made = icons_file(image, number) if kind == "icons" else bitmap_file(image, number)
    with open(out, "wb") as target:
        target.write(made)


if __name__ == "__main__":
    main()
