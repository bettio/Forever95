#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Draw Forever95's ribbon as a bitmap, from branding/'s master.

  ribbon_bitmap.py --master FILE.svg --width PIXELS --ground RRGGBB --out FILE.bmp

The master is twice as wide as it is high and so is the bitmap: the ribbon is
never stretched. It is for every size above 48 pixels; the smaller ones are
drawn pixel by pixel, in branding/png/.

This reads the master's own few shapes and no other drawing's: one path in the
ink, and rectangles of colour, the later over the earlier, cut to the path that
clips them. Both paths are filled by the even-odd rule, and use M, L, C and Z.
"""

import argparse
import re
import struct
import sys
import xml.etree.ElementTree as ElementTree

# A pixel is the mean of this many samples each way.
SAMPLES = 8
# The straight pieces a curve is drawn as.
PIECES = 24
SVG = "{http://www.w3.org/2000/svg}"
GROUND = 0
INK = 1


def outlines(text):
    """A path's closed outlines, each a list of points."""
    words = re.findall(r"[A-Za-z]|-?[0-9.]+", text)
    found = []
    at = 0
    command = None
    while at < len(words):
        if words[at].isalpha():
            command = words[at]
            at += 1
        if command == "Z":
            command = None
            continue
        count = {"M": 2, "L": 2, "C": 6}.get(command)
        if count is None:
            raise ValueError(f"a path with {command or words[at]}, which this does not draw")
        numbers = [float(word) for word in words[at:at + count]]
        at += count
        points = list(zip(numbers[::2], numbers[1::2]))
        if command == "M":
            found.append(points)
        elif command == "L":
            found[-1] += points
        else:
            (x0, y0), (x1, y1), (x2, y2), (x3, y3) = [found[-1][-1]] + points
            for piece in range(1, PIECES + 1):
                t = piece / PIECES
                s = 1 - t
                a, b, c, d = s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t
                found[-1].append((a * x0 + b * x1 + c * x2 + d * x3,
                                  a * y0 + b * y1 + c * y2 + d * y3))
    return found


def spans(shape, y, scale, columns):
    """The samples of the line at @p y inside @p shape, as pairs of columns."""
    crossings = []
    for points in shape:
        x0, y0 = points[-1]
        for x1, y1 in points:
            if (y0 <= y) != (y1 <= y):
                crossings.append(x0 + (y - y0) * (x1 - x0) / (y1 - y0))
            x0, y0 = x1, y1
    crossings.sort()
    # A sample stands in the middle of its column.
    edges = [min(max(int(x / scale + 0.5), 0), columns) for x in crossings]
    return zip(edges[::2], edges[1::2])


def rgb(text):
    return tuple(bytes.fromhex(text.lstrip("#")))


def read_master(path):
    """The master's size, its ink's shape and colour, the clip, and the bands: (x, colour)."""
    root = ElementTree.parse(path).getroot()
    _, _, width, height = (float(word) for word in root.get("viewBox").split())
    ink = root.find(f"{SVG}path")
    face = root.find(f"{SVG}g")
    clip = root.find(f"{SVG}defs/{SVG}clipPath/{SVG}path")
    bands = [(float(band.get("x")), rgb(band.get("fill"))) for band in face]
    return width, height, outlines(ink.get("d")), rgb(ink.get("fill")), outlines(clip.get("d")), bands


def draw(master, width, ground):
    """The rows of the picture, from its top, each a list of colours."""
    across, down, ink, ink_colour, face, bands = read_master(master)
    if across != 2 * down or width % 2 != 0:
        raise ValueError("the ribbon is twice as wide as it is high, and so are its pictures")
    colours = [ground, ink_colour] + [colour for _, colour in bands]
    columns = width * SAMPLES
    scale = across / columns
    starts = [int(x / scale + 0.5) for x, _ in bands] + [columns]
    painted = b"".join(bytes([INK + 1 + band]) * (starts[band + 1] - starts[band])
                       for band in range(len(bands)))
    rows = []
    for row in range(width // 2):
        sums = [[0, 0, 0] for _ in range(width)]
        for sample in range(SAMPLES):
            y = (row * SAMPLES + sample + 0.5) * scale
            line = bytearray(columns)
            for left, right in spans(ink, y, scale, columns):
                line[left:right] = bytes([INK]) * (right - left)
            for left, right in spans(face, y, scale, columns):
                line[left:right] = painted[left:right]
            for x in range(width):
                cell = line[x * SAMPLES:(x + 1) * SAMPLES]
                for code in set(cell):
                    count = cell.count(code)
                    for part in range(3):
                        sums[x][part] += count * colours[code][part]
        whole = SAMPLES * SAMPLES
        rows.append([tuple((part + whole // 2) // whole for part in pixel) for pixel in sums])
    return rows


def bitmap(rows):
    """A Windows bitmap of 24 bits a pixel, its rows from the bottom."""
    width = len(rows[0])
    pad = bytes(-3 * width % 4)
    bits = b"".join(b"".join(bytes(pixel[::-1]) for pixel in row) + pad for row in reversed(rows))
    header = struct.pack("<IiiHHIIiiII", 40, width, len(rows), 1, 24, 0, len(bits), 0, 0, 0, 0)
    return struct.pack("<2sIHHI", b"BM", 54 + len(bits), 0, 0, 54) + header + bits


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--master", required=True)
    parser.add_argument("--width", type=int, required=True)
    parser.add_argument("--ground", type=rgb, required=True)
    parser.add_argument("--out", required=True)
    given = parser.parse_args()
    try:
        made = bitmap(draw(given.master, given.width, given.ground))
    except ValueError as error:
        sys.exit(f"ribbon_bitmap: {error}")
    with open(given.out, "wb") as out:
        out.write(made)


if __name__ == "__main__":
    main()
