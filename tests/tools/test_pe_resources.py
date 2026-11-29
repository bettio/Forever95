#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Holds tools/pe_resources.py to an executable made here: an icon group of two
pictures, written out as an .ico, and a bitmap whose RLE4 runs use every kind
of run, written out plain; then that bitmap and a plain one of another
palette side by side as an 8-bit strip, and one of another height refused.

  test_pe_resources.py TOOLS_DIR
"""

import os
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_shell32_about import pe_of  # noqa: E402

RT_BITMAP = 2
RT_ICON = 3
RT_GROUP_ICON = 14

SMALL = b"small picture's bytes"
LARGE = b"large picture's bytes, more of them"

# 6x3 pixels, bottom row first: a run of 6 from 0x12, end of line; 3 absolute pixels (two
# bytes, no padding), a run of 2, end of line; a step of 1 right, 5 absolute pixels (three
# bytes and a pad), end of bitmap.
RUNS = bytes([6, 0x12, 0, 0,
              0, 3, 0x34, 0x50, 2, 0x77, 0, 0,
              0, 2, 1, 0, 0, 5, 0x12, 0x34, 0x50, 0x00, 0, 1])
PLAIN = bytes([0x12, 0x12, 0x12, 0x00,
               0x34, 0x57, 0x70, 0x00,
               0x01, 0x23, 0x45, 0x00])


def group():
    entries = struct.pack("<BBBBHHIH", 16, 16, 16, 0, 1, 4, len(SMALL), 1)
    entries += struct.pack("<BBBBHHIH", 32, 32, 16, 0, 1, 4, len(LARGE), 2)
    return struct.pack("<HHH", 0, 1, 2) + entries


def bitmap():
    header = struct.pack("<IiiHHIIiiII", 40, 6, 3, 1, 4, 2, len(RUNS), 0, 0, 0, 0)
    palette = bytes(range(64))
    return header + palette + RUNS


def other(height):
    """A plain 2-pixel-wide 4-bit bitmap, indexes 1 and 2 on every row, its palette reversed."""
    header = struct.pack("<IiiHHIIiiII", 40, 2, height, 1, 4, 0, 4 * height, 0, 0, 0, 0)
    return header + bytes(255 - value for value in range(64)) + bytes([0x12, 0, 0, 0]) * height


def colour(palette, index):
    return bytes(palette[4 * index:4 * index + 3])


def strip_rows():
    """The strip of bitmaps 7 and 8 as 24-bit rows, bottom row first."""
    first = bytes(range(64))
    second = bytes(255 - value for value in range(64))
    rows = []
    for packed in (PLAIN[0:3], PLAIN[4:7], PLAIN[8:11]):
        indexes = [nibble for byte in packed for nibble in (byte >> 4, byte & 0x0F)]
        row = b"".join(colour(first, index) for index in indexes)
        row += colour(second, 1) + colour(second, 2)
        rows.append(row)
    return b"".join(rows)


def run(tool, *arguments):
    return subprocess.run([sys.executable, "-I", tool] + list(arguments),
                          capture_output=True).returncode


def main():
    tool = os.path.join(sys.argv[1], "pe_resources.py")
    failed = []
    resources = {RT_BITMAP: {7: bitmap(), 8: other(3), 9: other(2)},
                 RT_ICON: {1: SMALL, 2: LARGE}, RT_GROUP_ICON: {5: group()}}
    with tempfile.TemporaryDirectory() as directory:
        image = os.path.join(directory, "TEST.DLL")
        with open(image, "wb") as out:
            out.write(pe_of(resources))
        icon = os.path.join(directory, "test.ico")
        picture = os.path.join(directory, "test.bmp")

        if run(tool, "icons", image, "5", icon) != 0:
            failed.append("the icon group was not written")
        else:
            data = open(icon, "rb").read()
            count = struct.unpack_from("<HHH", data, 0)[2]
            first = struct.unpack_from("<BBBBHHII", data, 6)
            second = struct.unpack_from("<BBBBHHII", data, 22)
            if count != 2 or first[:2] != (16, 16) or second[:2] != (32, 32):
                failed.append("the .ico's entries")
            if data[first[7]:first[7] + first[6]] != SMALL or \
                    data[second[7]:second[7] + second[6]] != LARGE:
                failed.append("the .ico's pictures")

        if run(tool, "bitmap", image, "7", picture) != 0:
            failed.append("the bitmap was not written")
        else:
            data = open(picture, "rb").read()
            start = struct.unpack_from("<I", data, 10)[0]
            compression, size = struct.unpack_from("<II", data, 14 + 16)
            if data[:2] != b"BM" or start != 14 + 40 + 64 or compression != 0 or size != 12:
                failed.append("the .bmp's headers")
            if data[14 + 40:start] != bytes(range(64)):
                failed.append("the .bmp's palette")
            if data[start:] != PLAIN:
                failed.append("the runs decoded: %s" % data[start:].hex())

        if run(tool, "strip", image, picture, "7", "8") != 0:
            failed.append("the strip was not written")
        else:
            data = open(picture, "rb").read()
            start = struct.unpack_from("<I", data, 10)[0]
            width, height, _, bits = struct.unpack_from("<iiHH", data, 18)
            used = struct.unpack_from("<I", data, 46)[0]
            if (width, height, bits) != (8, 3, 8) or start != 54 + 4 * used:
                failed.append("the strip's headers")
            palette = data[54:start]
            shown = b"".join(colour(palette, index) for index in data[start:])
            if shown != strip_rows():
                failed.append("the strip's pixels: %s" % shown.hex())

        if run(tool, "strip", image, picture, "7", "9") == 0:
            failed.append("bitmaps of two heights were joined")

        if run(tool, "icons", image, "6", icon) == 0:
            failed.append("a group that is not there was written")

    for reason in failed:
        print("FAIL: " + reason)
    print("pe_resources: " + ("FAIL" if failed else "PASS"))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
