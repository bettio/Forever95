#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make our own programs' pictures from their character art.

  program_art.py ico ART32 ART16 OUT.ico   an icon of two pictures, 32 and 16 pixels
  program_art.py bmp ART OUT.bmp           a 16-colour bitmap, every pixel drawn
  program_art.py bmp ART OUT.bmp FIRST N   N of a strip's square pictures from FIRST on

The art is icon_gen.py's: rows of letters, each naming one of Windows' 16
standard colours, and '.' where an icon is clear. Both files keep the
pictures at 4 bits a pixel in those 16 colours, in the order the VGA gives
them, as a resource compiler expects an ICON's or a BITMAP's file.
"""

import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from icon_gen import PALETTE  # noqa: E402

# The 16 colours, in the order a 4-bit picture's indexes name them.
STANDARD = [0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
            0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF]


def fail(message):
    sys.exit(f"program_art: {message}")


def read_art(path, clear_allowed):
    rows = [line.rstrip("\n") for line in Path(path).read_text(encoding="ascii").splitlines()]
    if not rows or any(len(row) != len(rows[0]) for row in rows):
        fail(f"{path}: the rows are not all as long")
    for row in rows:
        for letter in row:
            if letter == "." and clear_allowed:
                continue
            if letter not in PALETTE:
                fail(f"{path}: no colour for {letter!r}")
    return rows


def palette_bytes():
    return b"".join(struct.pack("<BBBB", rgb & 0xFF, (rgb >> 8) & 0xFF, rgb >> 16, 0)
                    for rgb in STANDARD)


def index_of(letter):
    return STANDARD.index(PALETTE[letter]) if letter != "." else 0


def plane4(rows):
    """4-bit rows, bottom first, each padded to 4 bytes."""
    width = len(rows[0])
    stride = ((width * 4 + 31) // 32) * 4
    out = bytearray()
    for row in reversed(rows):
        line = bytearray(stride)
        for x, letter in enumerate(row):
            line[x // 2] |= index_of(letter) << (4 if x % 2 == 0 else 0)
        out += line
    return bytes(out)


def plane1(rows):
    """The AND mask: set where the art is clear, bottom row first."""
    width = len(rows[0])
    stride = ((width + 31) // 32) * 4
    out = bytearray()
    for row in reversed(rows):
        line = bytearray(stride)
        for x, letter in enumerate(row):
            if letter == ".":
                line[x // 8] |= 0x80 >> (x % 8)
        out += line
    return bytes(out)


def info_header(width, height, size):
    return struct.pack("<IiiHHIIiiII", 40, width, height, 1, 4, 0, size, 0, 0, 16, 0)


def ico(art32, art16, out):
    images = []
    for path, size in ((art32, 32), (art16, 16)):
        rows = read_art(path, True)
        if len(rows) != size or len(rows[0]) != size:
            fail(f"{path}: an icon here is {size} rows of {size} letters")
        xor = plane4(rows)
        mask = plane1(rows)
        images.append((size, info_header(size, 2 * size, len(xor) + len(mask)) +
                       palette_bytes() + xor + mask))
    data = bytearray(struct.pack("<HHH", 0, 1, len(images)))
    offset = 6 + 16 * len(images)
    for size, image in images:
        data += struct.pack("<BBBBHHII", size, size, 16, 0, 1, 4, len(image), offset)
        offset += len(image)
    for _, image in images:
        data += image
    Path(out).write_bytes(bytes(data))


def bmp(art, out, first=None, count=None):
    rows = read_art(art, False)
    if first is not None:
        side = len(rows)
        start, end = int(first) * side, (int(first) + int(count)) * side
        if int(count) <= 0 or end > len(rows[0]):
            print("program_art: no pictures %s..%s in %s" % (first, end // side - 1, art),
                  file=sys.stderr)
            sys.exit(1)
        rows = [row[start:end] for row in rows]
    bits = plane4(rows)
    header = info_header(len(rows[0]), len(rows), len(bits))
    start = 14 + len(header) + 64
    data = struct.pack("<2sIHHI", b"BM", start + len(bits), 0, 0, start)
    Path(out).write_bytes(data + header + palette_bytes() + bits)


def main():
    if len(sys.argv) == 5 and sys.argv[1] == "ico":
        ico(*sys.argv[2:5])
    elif len(sys.argv) in (4, 6) and sys.argv[1] == "bmp":
        bmp(*sys.argv[2:])
    else:
        print(__doc__, file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    main()
