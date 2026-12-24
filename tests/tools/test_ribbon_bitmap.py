#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Forever95's ribbon as tools/ribbon_bitmap.py draws it from the master.

  test_ribbon_bitmap.py TOOLS MASTER
"""
import os
import struct
import subprocess
import sys
import tempfile

GROUND = (0xFF, 0xFF, 0xFF)
INK = (0x17, 0x19, 0x1C)
# branding/README.md's coral, amber, fern and sky, from the left.
COLOURS = [(0xE6, 0x5B, 0x4F), (0xF2, 0xC1, 0x4E), (0x64, 0xAA, 0x76), (0x57, 0x9C, 0xCB)]
# Places of the drawing, in parts of its width and its height: the middle of the
# two loops, and the bands along the ribbon's lower edge, one in each colour.
LOOPS = [(0.27, 0.5), (0.73, 0.5)]
BANDS = [(0.20, 0.87), (0.32, 0.87), (0.66, 0.87), (0.80, 0.87)]


def draw(tools, master, width, ground="FFFFFF"):
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "ribbon.bmp")
        ran = subprocess.run([sys.executable, "-B", os.path.join(tools, "ribbon_bitmap.py"),
                              "--master", master, "--width", str(width), "--ground", ground,
                              "--out", path], capture_output=True, text=True)
        if ran.returncode != 0:
            return None
        with open(path, "rb") as made:
            return made.read()


def read(data):
    """The picture's rows from the top, each a list of (red, green, blue)."""
    kind, size, _, _, bits = struct.unpack_from("<2sIHHI", data, 0)
    _, width, height, planes, depth, packed = struct.unpack_from("<IiiHHI", data, 14)
    if (kind, size, planes, depth, packed) != (b"BM", len(data), 1, 24, 0):
        raise ValueError("not a plain bitmap of 24 bits a pixel")
    stride = (3 * width + 3) // 4 * 4
    rows = []
    for y in range(height - 1, -1, -1):
        line = data[bits + y * stride:bits + y * stride + 3 * width]
        rows.append([tuple(line[x:x + 3][::-1]) for x in range(0, 3 * width, 3)])
    return rows


def check(rows, width):
    """What is wrong with the picture, or None."""
    height = len(rows)
    if len(rows[0]) != width or width != 2 * height:
        return "it is not twice as wide as it is high"

    def at(place):
        return rows[int(place[1] * height)][int(place[0] * width)]

    border = rows[0] + rows[-1] + [row[0] for row in rows] + [row[-1] for row in rows]
    if set(border) != {GROUND}:
        return "it touches its edge"
    if any(at(loop) != GROUND for loop in LOOPS):
        return "a loop is filled"
    if [at(band) for band in BANDS] != COLOURS:
        return f"its colours are {[at(band) for band in BANDS]}"
    # Down into each loop: the ground, ink, a colour, ink, and the ground again.
    for x, _ in LOOPS:
        solid = []
        for row in rows[:height // 2]:
            pixel = row[int(x * width)]
            if pixel in [GROUND, INK] + COLOURS and (not solid or solid[-1] != pixel):
                solid.append(pixel)
        if len(solid) != 5 or solid[1] != INK or solid[2] not in COLOURS or solid[3] != INK:
            return f"no ink on both sides of its colour at {x}"
    return None


def main():
    tools, master = sys.argv[1:]
    for width in (144, 320):
        made = draw(tools, master, width)
        wrong = check(read(made), width) if made else "it was not drawn"
        if wrong:
            sys.exit(f"ribbon_bitmap: {width} pixels wide: {wrong}")
    if read(draw(tools, master, 144, "C0C0C0"))[0][0] != (0xC0, 0xC0, 0xC0):
        sys.exit("ribbon_bitmap: the ground is not the one asked for")
    if draw(tools, master, 143) is not None:
        sys.exit("ribbon_bitmap: a stretched ribbon was drawn")
    with open(master, encoding="utf-8") as drawing, tempfile.TemporaryDirectory() as folder:
        other = os.path.join(folder, "other.svg")
        with open(other, "w", encoding="utf-8") as changed:
            changed.write(drawing.read().replace(" C1240", " Q1240", 1))
        if draw(tools, other, 144) is not None:
            sys.exit("ribbon_bitmap: a curve it does not know was drawn")
    print("ribbon_bitmap: PASS")


if __name__ == "__main__":
    main()
