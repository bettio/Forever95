#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Reads the resources of a 16-bit NE executable, such as Windows 95's USER.EXE.

  ne_resources.py list FILE
  ne_resources.py icon FILE GROUP_ID OUT.ico
  ne_resources.py icons FILE GROUP_ID OUT.ico
  ne_resources.py cursor FILE GROUP_ID OUT.cur
  ne_resources.py bitmap FILE ID OUT.bmp [RRGGBB]

"icon" writes a group icon's 32x32 picture, preferring 16 colours, as an
.ico file holding that one picture; "icons" writes every picture of the
group. "cursor" writes a group cursor's picture as a .cur file, its hot spot
where a .cur keeps one. "bitmap" writes a bitmap as a .bmp file, its rows
uncompressed: an RLE4 or RLE8 one is decoded, as a resource compiler wants
a BITMAP's file. Given a colour, the bitmap's surround becomes it, as a
24-bit .bmp: the colour of its top left pixel, wherever it reaches the
picture's edge, as Windows 95's Display Properties' monitor is drawn on a
colour no dialog has; the same colour inside, cut off from the edge, stays.
"""
import struct
import sys

RT_CURSOR = 0x8001
RT_BITMAP = 0x8002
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


def unrun(data, width, height, bits):
    """BI_RLE4 or BI_RLE8 data as plain rows, bottom row first, each padded to 4 bytes."""
    rows = [[0] * width for _ in range(height)]
    x = y = at = 0
    while at + 1 < len(data) and y < height:
        count, value = data[at], data[at + 1]
        at += 2
        if count > 0:
            for index in range(count):
                if x < width:
                    rows[y][x] = (value >> 4 if index % 2 == 0 else value & 0x0F) if bits == 4 else value
                x += 1
        elif value == 0:
            x, y = 0, y + 1
        elif value == 1:
            break
        elif value == 2:
            x, y = x + data[at], y + data[at + 1]
            at += 2
        else:
            used = (value + 1) // 2 if bits == 4 else value
            for index in range(value):
                byte = data[at + index // 2] if bits == 4 else data[at + index]
                if x < width:
                    rows[y][x] = (byte >> 4 if index % 2 == 0 else byte & 0x0F) if bits == 4 else byte
                x += 1
            at += used + (used & 1)
    stride = (width * bits + 31) // 32 * 4
    out = bytearray()
    for row in rows:
        line = bytearray(stride)
        for x, index in enumerate(row):
            if bits == 4:
                line[x // 2] |= index << (4 if x % 2 == 0 else 0)
            else:
                line[x] = index
        out += line
    return bytes(out)


def bitmap_file(found, ident):
    """A bitmap as a .bmp file, its rows uncompressed."""
    dib = find(found, RT_BITMAP, ident)
    size, width, height, planes, bits = struct.unpack_from("<IiiHH", dib, 0)
    compression, _, xres, yres, used, important = struct.unpack_from("<IIiiII", dib, 16)
    colours = used or (1 << bits if bits <= 8 else 0)
    table = dib[size:size + 4 * colours]
    data = dib[size + 4 * colours:]
    if compression in (1, 2):
        data = unrun(data, width, height, 8 if compression == 1 else 4)
    elif compression != 0:
        raise NeError(f"bitmap {ident} is compressed as {compression}, which this does not read")
    header = struct.pack("<IiiHHIIiiII", 40, width, height, planes, bits, 0, len(data), xres, yres,
                         used, important)
    start = 14 + len(header) + len(table)
    return struct.pack("<2sIHHI", b"BM", start + len(data), 0, 0, start) + header + table + data


def surrounded_file(found, ident, colour):
    """A bitmap as a 24-bit .bmp file, its surround's pixels @p colour (0xRRGGBB)."""
    bmp = bitmap_file(found, ident)
    start = struct.unpack_from("<I", bmp, 10)[0]
    width, height, _, bits = struct.unpack_from("<iiHH", bmp, 18)
    if bits not in (1, 4, 8) or height <= 0:
        raise NeError(f"bitmap {ident} has {bits} bits a pixel, which this does not surround")
    table = bmp[14 + 40:start]
    stride = (width * bits + 31) // 32 * 4
    pixels = []
    for y in range(height):
        row = bmp[start + (height - 1 - y) * stride:start + (height - y) * stride]
        line = []
        for x in range(width):
            index = (row[x * bits // 8] >> (8 - bits - x * bits % 8)) & ((1 << bits) - 1)
            blue, green, red = table[4 * index:4 * index + 3]
            line.append((red, green, blue))
        pixels.append(line)
    key = pixels[0][0]
    wanted = ((colour >> 16) & 0xFF, (colour >> 8) & 0xFF, colour & 0xFF)
    edge = [(x, y) for x in range(width) for y in (0, height - 1)]
    edge += [(x, y) for y in range(height) for x in (0, width - 1)]
    seen = set()
    while edge:
        x, y = edge.pop()
        if (x, y) in seen or not (0 <= x < width and 0 <= y < height) or pixels[y][x] != key:
            continue
        seen.add((x, y))
        edge += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    for x, y in seen:
        pixels[y][x] = wanted
    stride = (width * 3 + 3) // 4 * 4
    data = bytearray()
    for line in reversed(pixels):
        row = bytearray()
        for red, green, blue in line:
            row += bytes((blue, green, red))
        data += row + b"\0" * (stride - len(row))
    header = struct.pack("<IiiHHIIiiII", 40, width, height, 1, 24, 0, len(data), 0, 0, 0, 0)
    return struct.pack("<2sIHHI", b"BM", 54 + len(data), 0, 0, 54) + header + bytes(data)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "list":
        for kind, ident, body in resources(open(sys.argv[2], "rb").read()):
            print(NAMES.get(kind, kind), ident, len(body))
    elif len(sys.argv) == 6 and sys.argv[1] == "bitmap":
        picture = surrounded_file(resources(open(sys.argv[2], "rb").read()), int(sys.argv[3]),
                                  int(sys.argv[5], 16))
        with open(sys.argv[4], "wb") as out:
            out.write(picture)
    elif len(sys.argv) == 5 and sys.argv[1] in ("icon", "icons", "cursor", "bitmap"):
        make = {"icon": icon_file, "icons": icons_file, "cursor": cursor_file,
                "bitmap": bitmap_file}[sys.argv[1]]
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
