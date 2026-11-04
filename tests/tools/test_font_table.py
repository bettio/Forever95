#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The .FON path of tools/font_table.py, without Windows 95.

Writes MS Sans Serif 13 as the committed build reads it from Wine's source
into an NE file of my own, as one FNT 2.00 font resource beside another
resource, and reads it back through the converter's .FON reader: every
header value, width and pixel must come back. A file that is not NE, and a
vector font, must be refused.

  test_font_table.py TOOLS_DIR KERNEL_GFX_DIR THIRD_PARTY_DIR
"""
import importlib.util
import os
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def fnt_of(strike, kind=0):
    """An FNT 2.00 resource holding @p strike, glyphs stored a column of bytes at a time."""
    count = strike.last - strike.first + 1
    table_at = 118
    data_at = table_at + (count + 1) * 4
    face_at = None
    glyphs = bytearray()
    table = bytearray()
    for width, rows in strike.glyphs + [strike.glyphs[0]]:
        table += struct.pack("<HH", width, data_at + len(glyphs))
        columns = (width + 7) // 8
        for column in range(columns):
            for row in rows:
                byte = 0
                for bit in range(8):
                    x = column * 8 + bit
                    if x < width and row[x]:
                        byte |= 0x80 >> bit
                glyphs.append(byte)
    face_at = data_at + len(glyphs)
    size = face_at + len(strike.face) + 1
    header = struct.pack("<HI60s", 0x200, size, b"(c) none")
    header += struct.pack("<HHHHHHHBBBHBHHBHHBBBBHI", kind, strike.points, 96, 96, strike.ascent,
                          strike.internal_leading, strike.external_leading, 0, 0, 0, strike.weight,
                          strike.charset, 0, strike.height, strike.pitch_and_family,
                          strike.average_width, strike.maximum_width, strike.first, strike.last,
                          strike.default - strike.first, strike.brk - strike.first, 0, 0)
    header += struct.pack("<IIIB", face_at, 0, 0, 0)
    assert len(header) == 118
    return bytes(header + table + glyphs) + strike.face.encode("latin-1") + b"\0"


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
            table_bytes += struct.pack("<HHHHHH", offset, len(padded) >> shift, 0x30, ident | 0x8000,
                                       0, 0)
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


def main():
    tools, gfx, third_party = (Path(argument) for argument in sys.argv[1:4])
    table = load(str(tools), "font_table")
    failures = []

    strikes = table.from_list(gfx / "fonts.txt", third_party)
    sans = next(s for s in strikes if s.face == "MS Sans Serif" and s.height == 13)
    image = ne_of([(0x8007, [(1, b"\0" * 16)]), (table.RT_FONT, [(1, fnt_of(sans))])])
    found = table.fon_resources(image, "test")
    if len(found) != 1:
        failures.append(f"{len(found)} font resources found, not 1")
    else:
        back = table.fnt_strike(found[0], "test")
        for name in ("face", "points", "weight", "charset", "pitch_and_family", "height", "ascent",
                     "internal_leading", "external_leading", "average_width", "maximum_width",
                     "first", "last", "default", "brk"):
            if getattr(back, name) != getattr(sans, name):
                failures.append(f"{name} came back {getattr(back, name)!r}, not "
                                f"{getattr(sans, name)!r}")
        if back.glyphs != sans.glyphs:
            failures.append("the glyphs do not come back pixel for pixel")

    def refused(name, attempt):
        try:
            attempt()
        except SystemExit:
            return
        failures.append(f"{name} was accepted")

    refused("a file that is not NE", lambda: table.fon_resources(b"MZ" + b"\0" * 0x80, "test"))
    refused("a vector font", lambda: table.fnt_strike(fnt_of(sans, kind=1), "test"))

    for failure in failures:
        print("FAIL:", failure)
    print("font_table:", "FAIL" if failures else "PASS")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
