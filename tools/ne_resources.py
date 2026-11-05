#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Reads the resources of a 16-bit NE executable, such as Windows 95's USER.EXE.

  ne_resources.py list FILE
  ne_resources.py icon FILE GROUP_ID OUT.ico
  ne_resources.py icons FILE GROUP_ID OUT.ico
  ne_resources.py cursor FILE GROUP_ID OUT.cur

"icon" writes a group icon's 32x32 picture, preferring 16 colours, as an
.ico file holding that one picture; "icons" writes every picture of the
group. "cursor" writes a group cursor's picture as a .cur file, its hot spot
where a .cur keeps one.
"""
import struct
import sys

RT_CURSOR = 0x8001
RT_ICON = 0x8003
RT_GROUP_CURSOR = 0x800C
RT_GROUP_ICON = 0x800E
NAMES = {0x8001: "CURSOR", 0x8002: "BITMAP", 0x8003: "ICON", 0x8004: "MENU", 0x8005: "DIALOG",
         0x8006: "STRING", 0x8009: "ACCELERATOR", 0x800C: "GROUP_CURSOR", 0x800E: "GROUP_ICON",
         0x8010: "VERSION"}


class NeError(Exception):
    pass


def resources(data):
    """Every resource as (type, id, bytes); a named type or id comes as None."""
    if data[:2] != b"MZ" or len(data) < 0x40:
        raise NeError("not an MZ executable")
    ne = struct.unpack_from("<I", data, 0x3C)[0]
    if data[ne:ne + 2] != b"NE":
        raise NeError("not an NE executable")
    table = ne + struct.unpack_from("<H", data, ne + 0x24)[0]
    shift = struct.unpack_from("<H", data, table)[0]
    at = table + 2
    found = []
    while True:
        kind, count = struct.unpack_from("<HH", data, at)
        at += 8
        if kind == 0:
            return found
        for _ in range(count):
            offset, length, _, ident = struct.unpack_from("<HHHH", data, at)
            at += 12
            start = offset << shift
            body = data[start:start + (length << shift)]
            found.append((kind if kind & 0x8000 else None, ident & 0x7FFF if ident & 0x8000 else None, body))


def find(found, kind, ident):
    for entry_kind, entry_id, body in found:
        if entry_kind == kind and entry_id == ident:
            return body
    raise NeError(f"no resource {NAMES.get(kind, kind)} {ident}")


def icon_file(found, group):
    """The group's 32x32 picture (16 colours if it has one) as an .ico file."""
    body = find(found, RT_GROUP_ICON, group)
    reserved, kind, count = struct.unpack_from("<HHH", body, 0)
    if reserved != 0 or kind != 1:
        raise NeError(f"group icon {group} is not an icon group")
    best = None
    for index in range(count):
        width, height, colours, _, planes, bits, size, ident = struct.unpack_from("<BBBBHHIH", body, 6 + 14 * index)
        if width != 32 or height != 32:
            continue
        rank = 2 if (colours == 16 or bits == 4) else 1
        if best is None or rank > best[0]:
            best = (rank, (width, height, colours, planes, bits, ident))
    if best is None:
        raise NeError(f"group icon {group} has no 32x32 picture")
    width, height, colours, planes, bits, ident = best[1]
    dib = find(found, RT_ICON, ident)
    header = struct.pack("<HHH", 0, 1, 1)
    entry = struct.pack("<BBBBHHII", width, height, colours, 0, planes, bits, len(dib), 6 + 16)
    return header + entry + dib


def icons_file(found, group):
    """Every picture of a group icon, in the group's order, as an .ico file."""
    body = find(found, RT_GROUP_ICON, group)
    reserved, kind, count = struct.unpack_from("<HHH", body, 0)
    if reserved != 0 or kind != 1 or count == 0:
        raise NeError(f"group icon {group} is not an icon group")
    pictures = []
    for index in range(count):
        width, height, colours, _, planes, bits, size, ident = struct.unpack_from("<BBBBHHIH", body, 6 + 14 * index)
        pictures.append((width, height, colours, planes, bits, find(found, RT_ICON, ident)))
    header = struct.pack("<HHH", 0, 1, count)
    offset = 6 + 16 * count
    entries = b""
    for width, height, colours, planes, bits, dib in pictures:
        entries += struct.pack("<BBBBHHII", width, height, colours, 0, planes, bits, len(dib), offset)
        offset += len(dib)
    return header + entries + b"".join(picture[5] for picture in pictures)


def cursor_file(found, group):
    """A group cursor's first picture as a .cur file.

    An NE cursor resource starts with its hot spot, two WORDs, before the DIB;
    a .cur keeps the hot spot in its entry, where an .ico keeps planes and bits.
    """
    body = find(found, RT_GROUP_CURSOR, group)
    reserved, kind, count = struct.unpack_from("<HHH", body, 0)
    if reserved != 0 or kind != 2 or count == 0:
        raise NeError(f"group cursor {group} is not a cursor group")
    width, height2, _, _, _, ident = struct.unpack_from("<HHHHIH", body, 6)
    resource = find(found, RT_CURSOR, ident)
    hot_x, hot_y = struct.unpack_from("<HH", resource, 0)
    dib = resource[4:]
    header = struct.pack("<HHH", 0, 2, 1)
    entry = struct.pack("<BBBBHHII", width, height2 // 2, 0, 0, hot_x, hot_y, len(dib), 6 + 16)
    return header + entry + dib


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "list":
        for kind, ident, body in resources(open(sys.argv[2], "rb").read()):
            print(NAMES.get(kind, kind), ident, len(body))
    elif len(sys.argv) == 5 and sys.argv[1] in ("icon", "icons", "cursor"):
        make = {"icon": icon_file, "icons": icons_file, "cursor": cursor_file}[sys.argv[1]]
        picture = make(resources(open(sys.argv[2], "rb").read()), int(sys.argv[3]))
        with open(sys.argv[4], "wb") as out:
            out.write(picture)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    try:
        main()
    except (NeError, struct.error) as error:
        sys.exit(f"ne_resources: {error}")
