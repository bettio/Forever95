#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The Windows 95 assets path, without Windows 95.

Builds a small NE executable: an icon as a 16-colour DIB with its mask, in a
group beside its 16x16 picture and in another group alone, and the
project's arrow in a group cursor with its hot spot, and a 4-bit bitmap kept
run-length coded beside it. Then extracts the groups with ne_resources.py
and reads the results back with icon_gen.py: every pixel, and the hot spot,
must come back as it went in, and the bitmap's rows uncompressed. A file
that is not NE, and a group that is not there, must be refused.

  test_ne_resources.py TOOLS_DIR ART_DIR
"""
import importlib.util
import os
import struct
import sys
import tempfile

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def standard_icon(gen, size):
    """An icon in all of the 16 standard colours, as USER.EXE's are, clear along its edge."""
    colours = sorted(set(gen.PALETTE.values()))
    icon = gen.Picture(size, size, (size // 2, size // 2), False, 4)
    for y in range(1, size - 1):
        for x in range(1, size - 1):
            icon.mask[y][x] = 0
            icon.xor[y][x] = colours[(x + 3 * y) % len(colours)]
    return icon


def dib_of(gen, picture):
    """A DIB with an AND mask, bottom row first: 4 bits a pixel for an icon, 1 for a cursor."""
    size = picture.width
    if picture.mono:
        bits, palette = 1, [0x000000, 0xFFFFFF]
    else:
        bits, palette = 4, sorted(set(gen.PALETTE.values()))
    count = len(palette) if bits == 1 else 16
    header = struct.pack("<IiiHHIIiiII", 40, size, 2 * size, 1, bits, 0, 0, 0, 0, count, 0)
    colours = b"".join(struct.pack("<I", palette[i] if i < len(palette) else 0) for i in range(count))
    xor = bytearray()
    mask = bytearray()
    for y in reversed(range(size)):
        if bits == 4:
            for x in range(0, size, 2):
                pair = [palette.index(picture.xor[y][x + i]) for i in range(2)]
                xor.append(pair[0] << 4 | pair[1])
        else:
            value = 0
            for x in range(size):
                value = value << 1 | picture.xor[y][x]
            xor += value.to_bytes(size // 8, "big")
        while len(xor) % 4:
            xor.append(0)
        value = 0
        for x in range(size):
            value = value << 1 | picture.mask[y][x]
        mask += value.to_bytes(size // 8, "big")
        while len(mask) % 4:
            mask.append(0)
    return header + colours + bytes(xor) + bytes(mask)


def ne_of(resources):
    """An NE file whose resource table holds resources: [(type, [(id, bytes)])]."""
    shift = 4
    ne = 0x40
    table = 0x40
    entries = sum(len(items) for _, items in resources)
    table_size = 2 + 8 * len(resources) + 12 * entries + 2
    data_at = (ne + table + table_size + (1 << shift) - 1) & ~((1 << shift) - 1)
    body = bytearray()
    table_bytes = struct.pack("<H", shift)
    for kind, items in resources:
        table_bytes += struct.pack("<HHI", kind, len(items), 0)
        for ident, data in items:
            padded = data + b"\0" * (-len(data) % (1 << shift))
            offset = (data_at + len(body)) >> shift
            table_bytes += struct.pack("<HHHHHH", offset, len(padded) >> shift, 0x30, ident | 0x8000, 0, 0)
            body += padded
    table_bytes += struct.pack("<H", 0)
    mz = bytearray(0x40)
    mz[0:2] = b"MZ"
    struct.pack_into("<I", mz, 0x3C, ne)
    header = bytearray(table)
    header[0:2] = b"NE"
    struct.pack_into("<H", header, 0x24, table)
    image = bytes(mz) + bytes(header) + table_bytes
    return image + b"\0" * (data_at - len(image)) + bytes(body)


def group_of(entries):
    out = struct.pack("<HHH", 0, 1, len(entries))
    for width, colours, bits, size, ident in entries:
        out += struct.pack("<BBBBHHIH", width, width, colours, 0, 1, bits, size, ident)
    return out


def same(a, b):
    return (a is not None and b is not None and a.width == b.width and a.mask == b.mask and
            a.xor == b.xor and a.hot == b.hot)


def main():
    tools, art = sys.argv[1], sys.argv[2]
    ne = load(tools, "ne_resources")
    gen = load(tools, "icon_gen")
    failures = []

    large, small = standard_icon(gen, 32), standard_icon(gen, 16)
    arrow = gen.cursor_from_art(os.path.join(art, "cursors", "arrow.txt"))
    large_dib, small_dib, arrow_dib = dib_of(gen, large), dib_of(gen, small), dib_of(gen, arrow)
    # 8 by 2 at 4 bits: a run of three 1s, one of two 2s, then three as they are, 3 4 5,
    # and the end of the line; then 6 7 6 7 6 7 6 7 as one run; then the end of the bitmap.
    colours = b"".join(struct.pack("<I", value) for value in range(16))
    runs = bytes([3, 0x11, 2, 0x22, 0, 3, 0x34, 0x50, 0, 0, 8, 0x67, 0, 1])
    rle = struct.pack("<IiiHHIIiiII", 40, 8, 2, 1, 4, 2, len(runs), 0, 0, 16, 0) + colours + runs
    image = ne_of([
        (ne.RT_BITMAP, [(5, rle)]),
        (ne.RT_ICON, [(1, small_dib), (2, large_dib)]),
        (ne.RT_GROUP_ICON, [(5, group_of([(32, 16, 4, len(large_dib), 2)])),
                            (7, group_of([(16, 16, 4, len(small_dib), 1),
                                          (32, 16, 4, len(large_dib), 2)]))]),
        (ne.RT_CURSOR, [(3, struct.pack("<HH", *arrow.hot) + arrow_dib)]),
        (ne.RT_GROUP_CURSOR, [(9, struct.pack("<HHHHHHHIH", 0, 2, 1, 32, 64, 1, 1,
                                              4 + len(arrow_dib), 3))]),
    ])

    found = ne.resources(image)
    with tempfile.TemporaryDirectory() as scratch:
        path = os.path.join(scratch, "x.ico")
        with open(path, "wb") as out:
            out.write(ne.icon_file(found, 7))
        if not same(gen.icon_from_file(path, 32), large):
            failures.append("the 32x32 16-colour picture does not come back pixel for pixel")
        with open(path, "wb") as out:
            out.write(ne.icons_file(found, 7))
        if not same(gen.icon_from_file(path, 32), large):
            failures.append("the group's 32x32 picture does not come back pixel for pixel")
        if not same(gen.icon_from_file(path, 16), small):
            failures.append("the group's 16x16 picture does not come back pixel for pixel")
        bmp = ne.bitmap_file(found, 5)
        offset = struct.unpack_from("<I", bmp, 10)[0]
        compression = struct.unpack_from("<I", bmp, 14 + 16)[0]
        if bmp[:2] != b"BM" or compression != 0 or bmp[14 + 40:offset] != colours:
            failures.append("the bitmap's headers or colours do not come back")
        if bmp[offset:] != bytes([0x11, 0x12, 0x23, 0x45, 0x67, 0x67, 0x67, 0x67]):
            failures.append("the bitmap's rows do not come back uncompressed")
        # A surround: index 1 at the edge, two deep at the left, and in an island a ring
        # of 2 cuts off; the inner column of the two is reached from the edge alone.
        rows = [[1] * 8, [1, 1, 2, 2, 2, 2, 2, 1], [1, 1, 2, 1, 1, 1, 2, 1],
                [1, 1, 2, 1, 1, 1, 2, 1], [1, 1, 2, 2, 2, 2, 2, 1], [1] * 8]
        packed = b"".join(bytes(row[x] << 4 | row[x + 1] for x in range(0, 8, 2))
                          for row in reversed(rows))
        plain = struct.pack("<IiiHHIIiiII", 40, 8, 6, 1, 4, 0, len(packed), 0, 0, 16, 0)
        framed = ne.surrounded_file(ne.resources(ne_of([(ne.RT_BITMAP, [(6, plain + colours + packed)])])),
                                    6, 0xC0C0C0)
        start = struct.unpack_from("<I", framed, 10)[0]

        def at(x, y):
            line = start + (5 - y) * 24
            return tuple(framed[line + 3 * x:line + 3 * x + 3])

        if struct.unpack_from("<H", framed, 28)[0] != 24 or at(0, 0) != (0xC0, 0xC0, 0xC0) or \
                at(7, 5) != (0xC0, 0xC0, 0xC0) or at(1, 2) != (0xC0, 0xC0, 0xC0) or \
                at(2, 1) != (2, 0, 0) or at(3, 2) != (1, 0, 0):
            failures.append("the surround is not the colour given, or the island went with it")
        cursor = os.path.join(scratch, "x.cur")
        with open(cursor, "wb") as out:
            out.write(ne.cursor_file(found, 9))
        if not same(gen.cursor_from_file(cursor), arrow):
            failures.append("the cursor does not come back pixel for pixel with its hot spot")

    for name, attempt in (("a file that is not NE", lambda: ne.resources(b"MZ" + b"\0" * 0x80)),
                          ("a missing group", lambda: ne.icon_file(found, 9)),
                          ("a missing cursor group", lambda: ne.cursor_file(found, 7))):
        try:
            attempt()
            failures.append(f"{name} was accepted")
        except ne.NeError:
            pass

    for failure in failures:
        print("FAIL:", failure)
    print("ne_resources:", "FAIL" if failures else "PASS")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
