#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Convert bitmap fonts into the table the kernel draws and measures text with.

The kernel never parses a font file (ADR-068). It gets one GfxFont per strike,
a face at one pixel size as a font resource of a Windows .FON holds it: the
header values GetTextMetricsA answers, a width per character and the glyphs'
rows, (width + 7) / 8 bytes each, most significant bit leftmost.

Three kinds of source are read:
- a list of strikes (kernel/gfx/fonts.txt) taken from FontForge .sfd files
  (Wine's) or a fixed-cell BDF (Spleen), each pinned by the SHA-256 the
  SOURCE.txt beside it gives, with the header values written in the list;
- with --win95, Windows 95's own .FON files from a local directory, pinned by
  its MANIFEST, every font resource in them with its own header, in the order
  Windows 95 loads them;
- the window system's own face, Spleen 6x12 drawn through code page 1252 with
  every byte it lacks shown as '?', as it always has been.
"""

import argparse
import base64
import hashlib
import struct
import sys
from pathlib import Path

WIN95_FILES = ["VGASYS", "VGAFIX", "VGAOEM", "DOSAPP", "SERIFE", "SSERIFE", "COURE", "SYMBOLE",
               "SMALLE"]
FIRST = 0x20
LAST = 0xFF
RT_FONT = 0x8008


def fail(message):
    print(f"font_table: {message}", file=sys.stderr)
    sys.exit(1)


class Strike:
    def __init__(self):
        self.face = ""
        self.points = 0
        self.weight = 400
        self.vres = 96
        self.hres = 96
        self.charset = 0
        self.pitch_and_family = 0
        self.height = 0
        self.ascent = 0
        self.internal_leading = 0
        self.external_leading = 0
        self.average_width = 0
        self.maximum_width = 0
        self.first = FIRST
        self.last = LAST
        self.default = 0x80
        self.brk = 0x20
        # One (width, rows) a byte from first to last; rows are lists of 0/1.
        self.glyphs = []
        self.source = ""


def pinned(record, path):
    data = path.read_bytes()
    actual = hashlib.sha256(data).hexdigest()
    for line in record.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[0] == "sha256" and fields[2] == path.name:
            if fields[1] != actual:
                fail(f"{path} has SHA-256 {actual}, {record} pins {fields[1]}")
            return data
        if len(fields) == 2 and fields[1] == path.name:
            if fields[0] != actual:
                fail(f"{path} has SHA-256 {actual}, {record} pins {fields[0]}")
            return data
    fail(f"{record} does not pin {path.name}")


# ---- BDF (a fixed cell) -------------------------------------------------------------------

def bdf_glyphs(text):
    """{code point: (width, rows)} and the font's ascent."""
    ascent = None
    glyphs = {}
    lines = iter(text.splitlines())
    for line in lines:
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "FONTBOUNDINGBOX":
            width, height, x_offset, y_offset = (int(value) for value in fields[1:])
        elif fields[0] == "FONT_ASCENT":
            ascent = int(fields[1])
        elif fields[0] == "STARTCHAR":
            code = advance = box = rows = None
            for line in lines:
                fields = line.split()
                if fields[0] == "ENCODING":
                    code = int(fields[1])
                elif fields[0] == "DWIDTH":
                    advance = int(fields[1])
                elif fields[0] == "BBX":
                    box = [int(value) for value in fields[1:]]
                elif fields[0] == "BITMAP":
                    rows = []
                    for line in lines:
                        if line.strip() == "ENDCHAR":
                            break
                        rows.append(int(line.strip(), 16))
                    break
            if box != [width, height, x_offset, y_offset] or advance != width or len(rows) != height:
                fail(f"BDF glyph U+{code:04X} is not a full {width}x{height} cell")
            bytes_wide = (width + 7) // 8
            grid = []
            for row in rows:
                bits = [(row >> (bytes_wide * 8 - 1 - x)) & 1 for x in range(bytes_wide * 8)]
                if any(bits[width:]):
                    fail(f"BDF glyph U+{code:04X} has a pixel outside its cell")
                grid.append(bits[:width])
            glyphs[code] = (width, grid)
    if ascent is None:
        fail("the BDF gives no FONT_ASCENT")
    return glyphs, ascent


# ---- FontForge .sfd bitmap strikes ---------------------------------------------------------

def sfd_strike(text, size):
    """{code point: (width, rows)} of one strike, and its ascent."""
    lines = text.splitlines()
    glyphs = {}
    ascent = None
    inside = False
    index = 0
    while index < len(lines):
        line = lines[index]
        if line.startswith("BitmapFont:"):
            fields = line.split()
            inside = int(fields[1]) == size
            if inside:
                ascent, descent = int(fields[3]), int(fields[4])
        elif line.startswith("BDFChar:") and inside:
            fields = line.split()
            code, width, xmin, xmax, ymin, ymax = (int(value) for value in fields[2:8])
            raw = lines[index + 1].strip()
            data = base64.a85decode(raw) if raw else b""
            per_row = ((xmax - xmin) >> 3) + 1
            height = ascent + descent
            grid = [[0] * width for _ in range(height)]
            outside = False
            for row in range(ymax - ymin + 1):
                chunk = data[row * per_row:(row + 1) * per_row].ljust(per_row, b"\0")
                bits = int.from_bytes(chunk, "big")
                y = ascent - 1 - (ymax - row)
                for x in range(xmax - xmin + 1):
                    if (bits >> (per_row * 8 - 1 - x)) & 1:
                        column = xmin + x
                        if 0 <= y < height and 0 <= column < width:
                            grid[y][column] = 1
                        else:
                            outside = True
            glyphs[code] = (width, grid, outside)
            index += 1
        index += 1
    if ascent is None:
        fail(f"no {size}-pixel strike")
    return glyphs, ascent


# ---- Windows .FON: an NE file whose RT_FONT resources are FNT 2.00 or 3.00 ----------------

def fon_resources(data, name):
    if data[:2] != b"MZ":
        fail(f"{name} is not an MZ file")
    ne = struct.unpack_from("<I", data, 0x3C)[0]
    if data[ne:ne + 2] != b"NE":
        fail(f"{name} is not an NE file")
    table = ne + struct.unpack_from("<H", data, ne + 0x24)[0]
    shift = struct.unpack_from("<H", data, table)[0]
    at = table + 2
    found = []
    while True:
        kind = struct.unpack_from("<H", data, at)[0]
        if kind == 0:
            break
        count = struct.unpack_from("<H", data, at + 2)[0]
        at += 8
        for _ in range(count):
            offset, length = struct.unpack_from("<HH", data, at)
            if kind == RT_FONT:
                found.append(data[offset << shift:(offset << shift) + (length << shift)])
            at += 12
    return found


def fnt_strike(resource, name):
    strike = Strike()
    version = struct.unpack_from("<H", resource, 0)[0]
    if version not in (0x200, 0x300):
        fail(f"{name}: FNT version {version:#x}")
    (kind, strike.points, strike.vres, strike.hres, strike.ascent, strike.internal_leading,
     strike.external_leading, italic, underline, strike_out, strike.weight, strike.charset,
     pixel_width, strike.height, strike.pitch_and_family, strike.average_width,
     strike.maximum_width, first, last, default, brk) = struct.unpack_from(
         "<HHHHHHHBBBHBHHBHHBBBB", resource, 0x42)
    if kind & 1:
        fail(f"{name}: a vector font")
    face_at = struct.unpack_from("<I", resource, 0x69)[0]
    strike.face = resource[face_at:resource.index(b"\0", face_at)].decode("latin-1")
    table = 118 if version == 0x200 else 148
    entry = 4 if version == 0x200 else 6
    own = {}
    for index in range(last - first + 1):
        if version == 0x200:
            width, offset = struct.unpack_from("<HH", resource, table + index * entry)
        else:
            width, offset = struct.unpack_from("<HI", resource, table + index * entry)
        columns = (width + 7) // 8
        rows = []
        for row in range(strike.height):
            bits = 0
            for column in range(columns):
                bits = (bits << 8) | resource[offset + column * strike.height + row]
            rows.append([(bits >> (columns * 8 - 1 - x)) & 1 for x in range(width)])
        own[first + index] = (width, rows)
    strike.first, strike.last = first, last
    strike.default = first + default
    strike.brk = first + brk
    strike.glyphs = [own[byte] for byte in range(first, last + 1)]
    return strike


# ---- the list of strikes ------------------------------------------------------------------

def from_list(listing, root):
    strikes = []
    cache = {}
    for number, line in enumerate(listing.read_text().splitlines(), 1):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        fields = [field.strip() for field in line.split("|")]
        if len(fields) != 12:
            fail(f"{listing}:{number}: {len(fields)} columns, not 12")
        (face, source, size, points, internal, external, weight, charset, pf, average, maximum,
         mapping) = fields
        path = root / source
        if path not in cache:
            data = pinned(path.parent / "SOURCE.txt", path)
            cache[path] = data.decode("latin-1")
        strike = Strike()
        strike.face = face
        strike.points = int(points)
        strike.height = int(size)
        strike.internal_leading = int(internal)
        strike.external_leading = int(external)
        strike.weight = int(weight)
        strike.charset = int(charset)
        strike.pitch_and_family = int(pf, 0)
        strike.average_width = int(average)
        strike.maximum_width = int(maximum)
        strike.source = source
        if path.suffix == ".sfd":
            glyphs, strike.ascent = sfd_strike(cache[path], strike.height)
        else:
            plain, strike.ascent = bdf_glyphs(cache[path])
            glyphs = {code: (width, rows, False) for code, (width, rows) in plain.items()}
            if len(next(iter(plain.values()))[1]) != strike.height:
                fail(f"{listing}:{number}: {source} is not {size} pixels high")
        # A byte the source has no glyph for is drawn as Windows 95's default
        # character, 0x80, or failing that as '?'.
        fallbacks = [0x80, ord("?")] if mapping == "latin1" else [ord("?")]
        strike.default = 0x80 if mapping == "latin1" else ord("?")
        for byte in range(FIRST, LAST + 1):
            code = byte if mapping == "latin1" else ord(bytes([byte]).decode("cp437"))
            for candidate in [code] + fallbacks:
                glyph = glyphs.get(candidate)
                if glyph is not None and not glyph[2]:
                    break
            else:
                fail(f"{listing}:{number}: no glyph for byte {byte:#04x} nor a default")
            strike.glyphs.append((glyph[0], glyph[1]))
        strikes.append(strike)
    return strikes


def from_win95(directory):
    manifest = directory / "MANIFEST"
    strikes = []
    for name in WIN95_FILES:
        path = directory / (name + ".FON")
        data = pinned(manifest, path)
        for resource in fon_resources(data, path.name):
            strike = fnt_strike(resource, path.name)
            strike.source = path.name
            strikes.append(strike)
    return strikes


def spleen_system(bdf, record):
    """The window system's face: code page 1252, '?' for a byte Spleen lacks."""
    glyphs, ascent = bdf_glyphs(pinned(record, bdf).decode("ascii"))
    strike = Strike()
    strike.face = "Spleen"
    strike.points = 9
    strike.height = len(next(iter(glyphs.values()))[1])
    strike.ascent = ascent
    strike.charset = 0
    strike.pitch_and_family = 0x30
    strike.first, strike.last = 0, 255
    strike.default = strike.brk = ord("?")
    for byte in range(256):
        try:
            code = ord(bytes([byte]).decode("cp1252"))
        except UnicodeDecodeError:
            code = None
        if code is None or code < 0x20 or code == 0x7F or code not in glyphs:
            code = ord("?")
        strike.glyphs.append(glyphs[code])
    strike.average_width = strike.maximum_width = glyphs[ord("?")][0]
    strike.source = bdf.name
    return strike


# ---- the C table ---------------------------------------------------------------------------

def packed(width, rows):
    out = []
    per_row = (width + 7) // 8
    for row in rows:
        value = 0
        for x, bit in enumerate(row):
            value |= bit << (per_row * 8 - 1 - x)
        out.extend(value.to_bytes(per_row, "big") if per_row else b"")
    return out


def emit(strikes, system, terms, output):
    bits = []
    widths = []
    offsets = []
    starts = []
    shared = {}
    for strike in strikes + [system]:
        starts.append(len(widths))
        for width, rows in strike.glyphs:
            data = tuple(packed(width, rows))
            if data not in shared:
                shared[data] = len(bits)
                bits.extend(data)
            widths.append(width)
            offsets.append(shared[data])

    def initializer(strike, start):
        face = strike.face.replace("\\", "\\\\").replace('"', '\\"')
        return [
            "    {",
            f"        .face = \"{face}\",",
            f"        .points = {strike.points},",
            f"        .weight = {strike.weight},",
            f"        .vertical_resolution = {strike.vres},",
            f"        .horizontal_resolution = {strike.hres},",
            f"        .charset = {strike.charset},",
            f"        .pitch_and_family = 0x{strike.pitch_and_family:02X},",
            f"        .height = {strike.height},",
            f"        .ascent = {strike.ascent},",
            f"        .internal_leading = {strike.internal_leading},",
            f"        .external_leading = {strike.external_leading},",
            f"        .average_width = {strike.average_width},",
            f"        .maximum_width = {strike.maximum_width},",
            f"        .first_char = 0x{strike.first:02X},",
            f"        .last_char = 0x{strike.last:02X},",
            f"        .default_char = 0x{strike.default:02X},",
            f"        .break_char = 0x{strike.brk:02X},",
            f"        .widths = gfx_font_widths + {start},",
            f"        .offsets = gfx_font_offsets + {start},",
            "        .bits = gfx_font_bits,",
            "    },",
        ]

    out = ["/* Generated by tools/font_table.py; do not edit. */", "/*",
           " * Where the glyphs come from, and the terms they come under:"]
    for line in terms:
        out.append(f" *  - {line}")
    out.append(" */")
    out.append("")
    out.append(f"#define GFX_FONT_COUNT {len(strikes)}U")
    out.append("")
    out.append("/* clang-format off */")
    out.append(f"static const uint8_t gfx_font_bits[{len(bits)}] = {{")
    for at in range(0, len(bits), 16):
        out.append("    " + ", ".join(f"0x{value:02X}" for value in bits[at:at + 16]) + ",")
    out.append("};")
    out.append("")
    out.append(f"static const uint8_t gfx_font_widths[{len(widths)}] = {{")
    for at in range(0, len(widths), 24):
        out.append("    " + ", ".join(str(value) for value in widths[at:at + 24]) + ",")
    out.append("};")
    out.append("")
    out.append(f"static const uint32_t gfx_font_offsets[{len(offsets)}] = {{")
    for at in range(0, len(offsets), 12):
        out.append("    " + ", ".join(str(value) for value in offsets[at:at + 12]) + ",")
    out.append("};")
    out.append("")
    out.append("static const GfxFont gfx_fonts[GFX_FONT_COUNT] = {")
    for strike, start in zip(strikes, starts):
        out.append(f"    /* {strike.face} {strike.height} ({strike.source}) */")
        out.extend(initializer(strike, start))
    out.append("};")
    out.append("")
    out.append("static const GfxFont gfx_font_spleen =")
    out.extend(line[4:] if line.startswith("    ") else line for line in initializer(system, starts[-1]))
    out[-1] = "};"
    out.append("/* clang-format on */")
    out.append("")
    output.write_text("\n".join(out))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", type=Path, required=True, help="kernel/gfx/fonts.txt")
    parser.add_argument("--root", type=Path, required=True, help="third_party, which the list names from")
    parser.add_argument("--spleen", type=Path, required=True, help="the window system's BDF")
    parser.add_argument("--win95", type=Path, help="Windows 95's .FON files and their MANIFEST")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    if args.win95 is not None:
        strikes = from_win95(args.win95)
        terms = [f"{name}.FON: Windows 95's own, read from a local copy of the guest's (never shipped)"
                 for name in WIN95_FILES]
    else:
        strikes = from_list(args.list, args.root)
        terms = []
        for source in dict.fromkeys(strike.source for strike in strikes):
            licence = "BSD-2-Clause (Spleen 2.2.0)" if source.startswith("spleen/") else \
                "LGPL-2.1-or-later (Wine 11.0)"
            terms.append(f"third_party/{source}: {licence}")
    system = spleen_system(args.spleen, args.spleen.parent / "SOURCE.txt")
    terms.append(f"third_party/spleen/{args.spleen.name}, the window system's face: BSD-2-Clause "
                 "(Spleen 2.2.0)")
    emit(strikes, system, terms, args.output)


if __name__ == "__main__":
    main()
