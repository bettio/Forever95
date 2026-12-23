#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Forever95's ribbon: the files of branding/, and each copy of it in the tree.

The files are as SHA256SUMS there has them, and it names every one but the
guide. A copy is character art, as icon_gen.py reads it: it is clear where the
PNG of its size is, and has that PNG's colours everywhere else.

  test_brand_art.py BRANDING TOOLS [SIZE=ART...]
"""
import hashlib
import os
import struct
import sys
import zlib

SUMS = "SHA256SUMS"
UNLISTED = {"README.md", SUMS}
PNG_PIXEL = 4


def unfiltered(kind, line, above):
    """A PNG line's bytes, from those the filter @p kind left of them."""
    out = bytearray(line)
    for at, value in enumerate(line):
        left = out[at - PNG_PIXEL] if at >= PNG_PIXEL else 0
        up = above[at]
        corner = above[at - PNG_PIXEL] if at >= PNG_PIXEL else 0
        if kind == 4:
            guess = left + up - corner
            near = min((left, up, corner), key=lambda byte: abs(guess - byte))
        else:
            near = (0, left, up, (left + up) // 2)[kind]
        out[at] = (value + near) & 0xFF
    return out


def read_png(path):
    """The rows of an RGBA picture: a pixel's colour, or None where it is clear."""
    with open(path, "rb") as picture:
        data = picture.read()
    packed = b""
    at = 8
    while at < len(data):
        length, kind = struct.unpack_from(">I4s", data, at)
        if kind == b"IHDR":
            width, height, *form = struct.unpack_from(">IIBBBBB", data, at + 8)
            if form != [8, 6, 0, 0, 0]:
                raise ValueError(f"{path}: not a plain 8-bit RGBA picture")
        elif kind == b"IDAT":
            packed += data[at + 8:at + 8 + length]
        at += 12 + length
    raw = zlib.decompress(packed)
    stride = width * PNG_PIXEL
    above = bytearray(stride)
    rows = []
    for y in range(height):
        start = y * (stride + 1)
        above = unfiltered(raw[start], raw[start + 1:start + 1 + stride], above)
        row = []
        for red, green, blue, alpha in zip(*[iter(above)] * PNG_PIXEL):
            if alpha not in (0, 255):
                raise ValueError(f"{path}: a pixel is half clear")
            row.append(red << 16 | green << 8 | blue if alpha else None)
        rows.append(row)
    return rows


def check_files(branding):
    failures = []
    with open(os.path.join(branding, SUMS), encoding="ascii") as sums:
        listed = {name: digest for digest, name in (line.split() for line in sums)}
    found = {os.path.relpath(os.path.join(folder, name), branding)
             for folder, _, names in os.walk(branding) for name in names}
    for name in sorted(found ^ (set(listed) | UNLISTED)):
        failures.append(f"{name} is in the folder or in {SUMS}, and not in both")
    for name in sorted(found & set(listed)):
        with open(os.path.join(branding, name), "rb") as file:
            if hashlib.sha256(file.read()).hexdigest() != listed[name]:
                failures.append(f"{name} is not the file {SUMS} has")
    return failures


def check_copy(icon_gen, branding, size, art):
    ribbon = read_png(os.path.join(branding, "png", f"forever95-{size}.png"))
    copy = icon_gen.icon_from_art(art, size)
    wrong = [(x, y) for y in range(size) for x in range(size)
             if (None if copy.mask[y][x] else copy.xor[y][x]) != ribbon[y][x]]
    if wrong:
        x, y = wrong[0]
        return [f"{art}: {len(wrong)} of its pixels are not the ribbon's, the first at {x},{y}"]
    return []


def main():
    branding, tools = sys.argv[1:3]
    sys.dont_write_bytecode = True
    sys.path.insert(0, tools)
    import icon_gen

    failures = check_files(branding)
    for copy in sys.argv[3:]:
        size, art = copy.split("=", 1)
        failures += check_copy(icon_gen, branding, int(size), art)
    for failure in failures:
        print("FAIL:", failure)
    print("brand_art:", "FAIL" if failures else "PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
