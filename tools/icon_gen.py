#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Converts the system icons and cursors into a C include the kernel draws from.

By default the pictures are the project's own, drawn as character art: an
icon is 32 (or, as NAME16.txt, 16) rows of as many letters, '.' where the
screen shows through, each letter one of Windows' 16 standard colours, or
first the colours the picture names itself (read_art); a cursor's first
line is "hot X Y" and its 32 rows say k black, w white, i inverted, '.'
clear. With --win95 DIR the pictures are
read instead from the .ico and .cur files win95-assets.sh extracted from a
Windows 95 disk image, so that a local build draws Windows 95's own pixels;
those files are never part of the tree.

Each picture becomes an AND mask (a bit plane, set where the screen shows
through) and an XOR image: a colour a pixel for an icon, a bit plane for a
cursor (gfx_icon_layout's layout, kernel/gfx/icon.h).
"""
import argparse
import os
import re
import struct
import sys

# In LoadIconA's order, IDI_APPLICATION (32512) first.
ICONS = ("application", "hand", "question", "exclamation", "asterisk", "winlogo")
# The shell's own pictures after them, which no IDI_ number names: SHGetFileInfoA's folder, open
# folder, drive and document, the arrow it lays over a shortcut's, the folder box's My Computer,
# Recycle Bin, Desktop, Network Neighborhood and full Recycle Bin, the CD-ROM drive, a batch
# file, a DOS program, a 16-bit Windows one and a program information file. Windows 95's come from
# the assets' shell directory where it has them, the project's otherwise.
SHELL_ICONS = ("folder", "folder_open", "drive", "document", "link", "computer", "bin", "desktop",
               "network", "binfull", "cdrom", "batch", "dos_program", "win16_program", "pif")
# What Windows 95 shows from elsewhere among the assets: its application's picture for every
# program, and the MS-DOS logo, a DOS window's own, for a program information file.
WIN95_ELSEWHERE = {"dos_program": "application.ico", "win16_program": "application.ico",
                   "pif": "console/console.ico"}
# In LoadCursorA's order, without IDC_SIZE and IDC_ICON, which Windows 95 answers NULL for.
CURSORS = ("arrow", "ibeam", "wait", "cross", "up", "sizenwse", "sizenesw", "sizewe", "sizens",
           "sizeall", "no", "appstart", "help")

# The character art's palette: Windows' 16 standard colours, as letters.
PALETTE = {
    "k": 0x000000, "R": 0x800000, "g": 0xC0C0C0, "G": 0x808080,
    "r": 0xFF0000, "y": 0xFFFF00, "Y": 0x808000, "b": 0x0000FF,
    "B": 0x000080, "w": 0xFFFFFF, "c": 0x00FFFF, "C": 0x008080,
    "m": 0xFF00FF, "M": 0x800080, "n": 0x00FF00, "N": 0x008000,
}


class Picture:
    def __init__(self, width, height, hot, mono, bits):
        self.width = width
        self.height = height
        self.hot = hot
        self.mono = mono
        self.bits = bits
        self.mask = [[1] * width for _ in range(height)]
        self.xor = [[0] * width for _ in range(height)]


def fail(message):
    sys.exit(f"icon_gen: {message}")


# A line of a picture that names its own colours: a character, then the colour it stands for.
OWN_COLOUR = re.compile(r"[^.\s] #[0-9A-Fa-f]{6}")


def read_art(path):
    """The rows of a picture drawn as character art, the colour each character stands for, and
    whether the picture named those colours itself.

    A picture in the 16 standard colours is its rows alone. A high-colour one first names each
    character it uses ("a #5E4C1E"), then a blank line, then its rows. One character a colour
    keeps it to 93 colours, well inside what an 8-bit picture holds."""
    lines = [line.rstrip("\n") for line in open(path, encoding="ascii")]
    if not lines or not OWN_COLOUR.fullmatch(lines[0]):
        return lines, PALETTE, False
    palette = {}
    at = 0
    while at < len(lines) and OWN_COLOUR.fullmatch(lines[at]):
        if lines[at][0] in palette:
            fail(f"{path}: {lines[at][0]!r} named twice")
        palette[lines[at][0]] = int(lines[at][3:], 16)
        at += 1
    if at == len(lines) or lines[at] != "":
        fail(f"{path}: a blank line ends the colours")
    rows = lines[at + 1:]
    while rows and rows[-1] == "":
        rows.pop()
    return rows, palette, True


def icon_from_art(path, size):
    rows, palette, own = read_art(path)
    if len(rows) != size or any(len(row) != size for row in rows):
        fail(f"{path}: an icon is {size} rows of {size} characters")
    picture = Picture(size, size, (size // 2, size // 2), False, 8 if own else 4)
    for y, row in enumerate(rows):
        for x, letter in enumerate(row):
            if letter == ".":
                continue
            if letter not in palette:
                fail(f"{path}: no colour for {letter!r}")
            picture.mask[y][x] = 0
            picture.xor[y][x] = palette[letter]
    return picture


def cursor_from_art(path):
    lines = [line.rstrip("\n") for line in open(path, encoding="ascii")]
    head = lines[0].split()
    rows = lines[1:]
    if len(head) != 3 or head[0] != "hot" or len(rows) != 32 or any(len(r) != 32 for r in rows):
        fail(f"{path}: a cursor is 'hot X Y' and 32 rows of 32 characters")
    picture = Picture(32, 32, (int(head[1]), int(head[2])), True, 1)
    for y, row in enumerate(rows):
        for x, letter in enumerate(row):
            if letter not in ".kwi":
                fail(f"{path}: {letter!r} is not one of . k w i")
            picture.mask[y][x] = 1 if letter in ".i" else 0
            picture.xor[y][x] = 1 if letter in "wi" else 0
    return picture


def from_dib(path, dib, hot):
    header, width, height, planes, bits = struct.unpack_from("<IiiHH", dib, 0)
    height //= 2
    if planes != 1 or bits not in (1, 4, 8):
        fail(f"{path}: unsupported picture ({width}x{height}, {bits} bpp)")
    colours = struct.unpack_from("<I", dib, 32)[0] or (1 << bits)
    palette = [struct.unpack_from("<I", dib, header + 4 * i)[0] & 0xFFFFFF for i in range(colours)]
    xor_at = header + 4 * colours
    xor_stride = ((width * bits + 31) // 32) * 4
    and_at = xor_at + xor_stride * height
    and_stride = ((width + 31) // 32) * 4
    picture = Picture(width, height, hot or (width // 2, height // 2), bits == 1, bits)
    for y in range(height):
        # A DIB is stored bottom row first.
        row = height - 1 - y
        for x in range(width):
            picture.mask[y][x] = dib[and_at + row * and_stride + x // 8] >> (7 - x % 8) & 1
            bit = x * bits
            byte = dib[xor_at + row * xor_stride + bit // 8]
            index = byte >> (8 - bits - bit % 8) & ((1 << bits) - 1)
            colour = palette[index] if index < len(palette) else 0
            picture.xor[y][x] = (1 if colour == 0xFFFFFF else 0) if bits == 1 else colour
    return picture


def entries(path, data, kind):
    reserved, found, count = struct.unpack_from("<HHH", data, 0)
    if reserved != 0 or found != kind:
        fail(f"{path}: not an {'icon' if kind == 1 else 'cursor'} file")
    out = []
    for index in range(count):
        width, height, colours, _, planes, bits, size, offset = struct.unpack_from(
            "<BBBBHHII", data, 6 + 16 * index)
        out.append((width or 256, height or 256, colours, planes, bits, data[offset:offset + size]))
    return out


def best(found, size):
    """Of the pictures of one size, the deepest of at most 8 bits a pixel, as a 24-bit screen
    takes (Q37ICON)."""
    sized = [entry for entry in found if entry[0] == size and entry[1] == size]
    if not sized:
        return None
    return max(sized, key=lambda entry: struct.unpack_from("<H", entry[5], 14)[0])


def icon_from_file(path, size):
    data = open(path, "rb").read()
    entry = best(entries(path, data, 1), size)
    return from_dib(path, entry[5], None) if entry else None


def cursor_from_file(path):
    data = open(path, "rb").read()
    found = entries(path, data, 2)
    if not found:
        fail(f"{path}: no picture")
    # A .cur's entry keeps the hot spot where an .ico's keeps planes and bits.
    _, _, _, hot_x, hot_y, dib = found[0]
    return from_dib(path, dib, (hot_x, hot_y))


# Windows' 16 standard colours in palette order, as a 4-bit picture indexes them.
STANDARD_ORDER = (0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080,
                  0xC0C0C0, 0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF,
                  0x00FFFF, 0xFFFFFF)


def picture_file(picture):
    """The picture as a file of one picture: an .ico for an icon, of 4 bits a pixel in the 16
    standard colours, or of 8 in the colours it shows when it shows others; a .cur of one bit
    for a cursor, its hot spot where a .cur keeps one."""
    width, height = picture.width, picture.height
    # The clear pixels' among them: black, which leaves what is under them as it is.
    shown = {picture.xor[y][x] for y in range(height) for x in range(width)}
    if picture.mono:
        bits, colours = 1, (0x000000, 0xFFFFFF)
    elif shown <= set(STANDARD_ORDER):
        bits, colours = 4, STANDARD_ORDER
    else:
        bits, colours = 8, tuple(sorted(shown))
    xor_stride = ((width * bits + 31) // 32) * 4
    and_stride = ((width + 31) // 32) * 4
    xor = bytearray(xor_stride * height)
    mask = bytearray(and_stride * height)
    for y in range(height):
        # A DIB is stored bottom row first.
        row = height - 1 - y
        for x in range(width):
            value = picture.xor[y][x]
            index = value if picture.mono else colours.index(value)
            bit = x * bits
            xor[row * xor_stride + bit // 8] |= index << (8 - bits - bit % 8)
            if picture.mask[y][x]:
                mask[row * and_stride + x // 8] |= 0x80 >> (x % 8)
    used = len(colours) if bits == 8 else 0
    dib = struct.pack("<IiiHHIIiiII", 40, width, height * 2, 1, bits, 0, len(xor) + len(mask),
                      0, 0, used, 0)
    dib += b"".join(struct.pack("<BBBB", c & 0xFF, c >> 8 & 0xFF, c >> 16, 0) for c in colours)
    dib += bytes(xor) + bytes(mask)
    if picture.mono:
        head = struct.pack("<HHHBBBBHHII", 0, 2, 1, width, height, 0, 0, picture.hot[0],
                           picture.hot[1], len(dib), 22)
    else:
        # bColorCount: 16 for a 4-bit picture; 0 for an 8-bit one, as for 256.
        count = 16 if bits == 4 else 0
        head = struct.pack("<HHHBBBBHHII", 0, 1, 1, width, height, count, 0, 1, bits, len(dib), 22)
    return head + dib


def bitmap_file(path, core=False):
    """A picture of any size drawn as character art, every pixel a colour of the palette, as a
    .bmp file of 4 bits a pixel; with @p core, in the OS/2 1.x form: a BITMAPCOREHEADER and
    3-byte colours, as Windows 3.x programs still carry them."""
    rows = [line.rstrip("\n") for line in open(path, encoding="ascii")]
    width = len(rows[0]) if rows else 0
    if width == 0 or any(len(row) != width for row in rows):
        fail(f"{path}: a bitmap is rows of one length")
    stride = ((width * 4 + 31) // 32) * 4
    bits = bytearray(stride * len(rows))
    for y, row in enumerate(rows):
        # A DIB is stored bottom row first.
        at = (len(rows) - 1 - y) * stride
        for x, letter in enumerate(row):
            if letter not in PALETTE:
                fail(f"{path}: no colour for {letter!r}")
            bits[at + x // 2] |= STANDARD_ORDER.index(PALETTE[letter]) << (4 if x % 2 == 0 else 0)
    if core:
        info = struct.pack("<IHHHH", 12, width, len(rows), 1, 4)
        info += b"".join(struct.pack("<BBB", c & 0xFF, c >> 8 & 0xFF, c >> 16)
                         for c in STANDARD_ORDER)
    else:
        info = struct.pack("<IiiHHIIiiII", 40, width, len(rows), 1, 4, 0, len(bits), 0, 0, 16, 0)
        info += b"".join(struct.pack("<BBBB", c & 0xFF, c >> 8 & 0xFF, c >> 16, 0)
                         for c in STANDARD_ORDER)
    head = struct.pack("<2sIHHI", b"BM", 14 + len(info) + len(bits), 0, 0, 14 + len(info))
    return head + info + bytes(bits)


def plane_bytes(picture, plane):
    stride = (picture.width + 7) // 8
    out = []
    for y in range(picture.height):
        for byte in range(stride):
            value = 0
            for bit in range(8):
                x = byte * 8 + bit
                if x < picture.width and plane[y][x]:
                    value |= 0x80 >> bit
            out.append(value)
    while len(out) % 4:
        out.append(0)
    return out


def emit_bytes(lines, name, values):
    lines.append(f"static uint8_t {name}[] = {{")
    for start in range(0, len(values), 12):
        lines.append("    " + ", ".join(f"0x{v:02X}U" for v in values[start:start + 12]) + ",")
    lines.append("};")


def emit_picture(lines, name, picture):
    emit_bytes(lines, f"{name}_mask", plane_bytes(picture, picture.mask))
    if picture.mono:
        emit_bytes(lines, f"{name}_xor", plane_bytes(picture, picture.xor))
        color = "NULL"
        mono_xor = f"{name}_xor"
    else:
        lines.append(f"static GfxColor {name}_color[] = {{")
        flat = [value for row in picture.xor for value in row]
        for start in range(0, len(flat), 8):
            lines.append("    " + ", ".join(f"0x{v:06X}U" for v in flat[start:start + 8]) + ",")
        lines.append("};")
        color = f"{name}_color"
        mono_xor = "NULL"
    return (f"{{{picture.width}U, {picture.height}U, {picture.hot[0]}, {picture.hot[1]}, "
            f"{'true' if picture.mono else 'false'}, {picture.bits}U, {name}_mask, {mono_xor}, {color}}}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--art", required=True, help="directory of the project's own pictures")
    parser.add_argument("--win95", help="directory of Windows 95's extracted .ico and .cur files")
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    origin = "Windows 95" if args.win95 else "the project"
    lines = [f"/* Generated by tools/icon_gen.py from {origin}'s pictures. */"]
    icons = []
    for name in ICONS + SHELL_ICONS:
        shell_file = f"{args.win95}/shell/{name}.ico" if args.win95 else None
        if args.win95 and name in WIN95_ELSEWHERE:
            shell_file = f"{args.win95}/{WIN95_ELSEWHERE[name]}"
        if name in SHELL_ICONS and not (shell_file and os.path.exists(shell_file)):
            large = icon_from_art(f"{args.art}/icons/{name}.txt", 32)
            small = icon_from_art(f"{args.art}/icons/{name}16.txt", 16)
        elif name in SHELL_ICONS:
            large = icon_from_file(shell_file, 32)
            small = icon_from_file(shell_file, 16)
        elif args.win95:
            large = icon_from_file(f"{args.win95}/{name}.ico", 32)
            small = icon_from_file(f"{args.win95}/{name}.ico", 16)
        else:
            large = icon_from_art(f"{args.art}/icons/{name}.txt", 32)
            try:
                small = icon_from_art(f"{args.art}/icons/{name}16.txt", 16)
            except FileNotFoundError:
                small = None
        if large is None:
            fail(f"{name}: no 32x32 picture")
        entry_large = emit_picture(lines, f"icon_{name}_32", large)
        entry_small = emit_picture(lines, f"icon_{name}_16", small) if small else "{0}"
        icons.append((name, entry_large, entry_small))
    cursors = []
    for name in CURSORS:
        picture = (cursor_from_file(f"{args.win95}/cursors/{name}.cur") if args.win95
                   else cursor_from_art(f"{args.art}/cursors/{name}.txt"))
        cursors.append((name, emit_picture(lines, f"cursor_{name}", picture)))
    lines.append("static const GfxIconImage system_icons[GfxIconCount][2] = {")
    for name, large, small in icons:
        lines.append(f"    {{{large},")
        lines.append(f"     {small}}},")
    lines.append("};")
    lines.append("static const GfxIconImage system_cursors[GfxCursorCount] = {")
    for name, entry in cursors:
        lines.append(f"    {entry},")
    lines.append("};")
    with open(args.output, "w", encoding="ascii") as out:
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
