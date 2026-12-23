#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make our own programs' pictures from their character art.

  program_art.py ico ART32 ART16 OUT.ico   an icon of two pictures, 32 and 16 pixels
  program_art.py ico ART32 ART16 ART48 OUT.ico   with a third, of 48
  program_art.py ico16 ART16 OUT.ico       an icon of the small picture alone
  program_art.py bmp ART OUT.bmp           a 16-colour bitmap, every pixel drawn
  program_art.py bmp ART OUT.bmp FIRST N   N of a strip's square pictures from FIRST on

The art is icon_gen.py's: rows of letters, each naming one of Windows' 16
standard colours, and '.' where an icon is clear. Both files keep such
pictures at 4 bits a pixel in those 16 colours, in the order the VGA gives
them, as a resource compiler expects an ICON's or a BITMAP's file. An icon
whose art names its own colours (icon_gen.read_art) is kept at 8 bits a
pixel instead, each picture with a table of the colours its art names, and
black before them where it has clear pixels and no black: an icon's colours
are XORed with what its mask leaves of the screen, so a clear pixel of any
other colour would tint what is under it.
"""

import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from icon_gen import PALETTE, read_art as read_pixels  # noqa: E402

# The 16 colours, in the order a 4-bit picture's indexes name them.
STANDARD = [0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
            0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF]
STANDARD_INDEX = {".": 0, **{letter: STANDARD.index(rgb) for letter, rgb in PALETTE.items()}}


class Art:
    """A picture's rows, the colours its file's table holds, each letter's index in that table,
    black's for a clear pixel, and the depth it is kept at: 4 bits in the 16 standard colours, 8
    in colours of its own."""

    def __init__(self, rows, colours, index, bits):
        self.rows = rows
        self.colours = colours
        self.index = index
        self.bits = bits


def fail(message):
    sys.exit(f"program_art: {message}")


def read_art(path, clear_allowed):
    rows, palette, own = read_pixels(path)
    if not rows or any(len(row) != len(rows[0]) for row in rows):
        fail(f"{path}: the rows are not all as long")
    for row in rows:
        for letter in row:
            if letter == "." and clear_allowed:
                continue
            if letter not in palette:
                fail(f"{path}: no colour for {letter!r}")
    if not own:
        return Art(rows, STANDARD, STANDARD_INDEX, 4)
    colours = list(palette.values())
    index = {letter: at for at, letter in enumerate(palette)}
    if any("." in row for row in rows):
        if 0x000000 not in colours:
            colours.insert(0, 0x000000)
            index = {letter: at + 1 for letter, at in index.items()}
        index["."] = colours.index(0x000000)
    return Art(rows, colours, index, 8)


def palette_bytes(colours=STANDARD):
    return b"".join(struct.pack("<BBBB", rgb & 0xFF, (rgb >> 8) & 0xFF, rgb >> 16, 0)
                    for rgb in colours)


def plane(art):
    """The picture's rows at its depth, bottom first, each padded to 4 bytes."""
    width = len(art.rows[0])
    stride = ((width * art.bits + 31) // 32) * 4
    out = bytearray()
    for row in reversed(art.rows):
        line = bytearray(stride)
        for x, letter in enumerate(row):
            value = art.index[letter]
            if art.bits == 8:
                line[x] = value
            else:
                line[x // 2] |= value << (4 if x % 2 == 0 else 0)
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


def info_header(width, height, size, bits=4, colours=16):
    return struct.pack("<IiiHHIIiiII", 40, width, height, 1, bits, 0, size, 0, 0, colours, 0)


def ico(art32, art16, *rest):
    *art48, out = rest
    icon_file(((art32, 32), (art16, 16), *((art, 48) for art in art48)), out)


def ico16(art16, out):
    icon_file(((art16, 16),), out)


def icon_file(pictures, out):
    images = []
    for path, size in pictures:
        art = read_art(path, True)
        if len(art.rows) != size or len(art.rows[0]) != size:
            fail(f"{path}: an icon here is {size} rows of {size} letters")
        xor = plane(art)
        mask = plane1(art.rows)
        images.append((size, art, info_header(size, 2 * size, len(xor) + len(mask), art.bits,
                                              len(art.colours)) +
                       palette_bytes(art.colours) + xor + mask))
    data = bytearray(struct.pack("<HHH", 0, 1, len(images)))
    offset = 6 + 16 * len(images)
    for size, art, image in images:
        # bColorCount: the colours a 4-bit picture has; 0 for an 8-bit one, as for 256.
        count = 16 if art.bits == 4 else 0
        data += struct.pack("<BBBBHHII", size, size, count, 0, 1, art.bits, len(image), offset)
        offset += len(image)
    for _, _, image in images:
        data += image
    Path(out).write_bytes(bytes(data))


def bmp(path, out, first=None, count=None):
    art = read_art(path, False)
    if art.bits != 4:
        fail(f"{path}: a bitmap here is drawn in the 16 standard colours")
    rows = art.rows
    if first is not None:
        side = len(rows)
        start, end = int(first) * side, (int(first) + int(count)) * side
        if int(count) <= 0 or end > len(rows[0]):
            print("program_art: no pictures %s..%s in %s" % (first, end // side - 1, path),
                  file=sys.stderr)
            sys.exit(1)
        rows = [row[start:end] for row in rows]
    bits = plane(Art(rows, art.colours, art.index, 4))
    header = info_header(len(rows[0]), len(rows), len(bits))
    start = 14 + len(header) + 64
    data = struct.pack("<2sIHHI", b"BM", start + len(bits), 0, 0, start)
    Path(out).write_bytes(data + header + palette_bytes() + bits)


def main():
    if len(sys.argv) in (5, 6) and sys.argv[1] == "ico":
        ico(*sys.argv[2:])
    elif len(sys.argv) == 4 and sys.argv[1] == "ico16":
        ico16(*sys.argv[2:4])
    elif len(sys.argv) in (4, 6) and sys.argv[1] == "bmp":
        bmp(*sys.argv[2:])
    else:
        print(__doc__, file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    main()
