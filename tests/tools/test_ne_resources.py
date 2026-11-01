#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The Windows 95 assets path, without Windows 95.

Builds a small NE executable around one of the project's own icons, as a
16-colour DIB with its mask, in a group beside a picture of another size
and another group, then extracts the group with ne_resources.py and reads
the result back with icon_gen.py: every pixel must come back as the
character art says. A file that is not NE, and a group that is not there,
must be refused.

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


def dib_of(gen, pixels):
    """A 32x32 4-bpp DIB with an AND mask, bottom row first, from icon_gen's pixels."""
    palette = sorted(set(gen.PALETTE.values()))
    header = struct.pack("<IiiHHIIiiII", 40, 32, 64, 1, 4, 0, 0, 0, 0, 16, 0)
    colours = b"".join(struct.pack("<I", palette[i] if i < len(palette) else 0) for i in range(16))
    xor = bytearray()
    mask = bytearray()
    for y in reversed(range(32)):
        row = [pixels[y * 32 + x] for x in range(32)]
        for x in range(0, 32, 2):
            pair = [palette.index(p & 0xFFFFFF) if p else 0 for p in row[x:x + 2]]
            xor.append(pair[0] << 4 | pair[1])
        bits = 0
        for x in range(32):
            bits = bits << 1 | (0 if row[x] else 1)
        mask += struct.pack(">I", bits)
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


def main():
    tools, art = sys.argv[1], sys.argv[2]
    ne = load(tools, "ne_resources")
    gen = load(tools, "icon_gen")
    failures = []

    pixels = gen.from_art(os.path.join(art, "exclamation.txt"))
    dib = dib_of(gen, pixels)
    small = b"\x01" * 100
    image = ne_of([
        (ne.RT_ICON, [(1, small), (2, dib)]),
        (ne.RT_GROUP_ICON, [(5, group_of([(32, 2, 1, len(dib), 1)])),
                            (7, group_of([(16, 16, 4, len(small), 1), (32, 16, 4, len(dib), 2)]))]),
    ])

    found = ne.resources(image)
    with tempfile.TemporaryDirectory() as scratch:
        path = os.path.join(scratch, "x.ico")
        with open(path, "wb") as out:
            out.write(ne.icon_file(found, 7))
        if gen.from_ico(path) != pixels:
            failures.append("the 32x32 16-colour picture does not come back pixel for pixel")

    for name, attempt in (("a file that is not NE", lambda: ne.resources(b"MZ" + b"\0" * 0x80)),
                          ("a missing group", lambda: ne.icon_file(found, 9))):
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
