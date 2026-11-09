#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make the console window's glyphs: the 256 bytes of code page 437, 6x12.

The console window (programs/console) draws its cells itself, from a table of
its own, so that it adds no face to the list GDI enumerates (Q35FONT). A
byte's glyph is Spleen 6x12's for the character code page 437 gives it, the
control bytes and 0x7F standing for the pictures IBM's PC showed for them;
the bytes whose character Spleen lacks are drawn in a list of their own,
which may hold nothing else. Byte 0 is blank.

The table is a C header: twelve rows a byte, top first, each row's six
pixels in bits 7 to 2, the leftmost in bit 7.

  console_font.py --spleen BDF --record SOURCE.txt --glyphs LIST --output HEADER
"""

import argparse
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from font_table import bdf_glyphs, pinned  # noqa: E402

WIDTH = 6
HEIGHT = 12

# What IBM's PC showed for bytes 0x01-0x1F, as Unicode.
CONTROL_PICTURES = [
    None, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022,
    0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,
    0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8,
    0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC,
]
HOUSE = 0x2302


def fail(message):
    print(f"console_font: {message}", file=sys.stderr)
    sys.exit(1)


def character_of(byte):
    """The Unicode character code page 437 shows for a byte, None for 0."""
    if byte < 0x20:
        return CONTROL_PICTURES[byte]
    if byte == 0x7F:
        return HOUSE
    return ord(bytes([byte]).decode("cp437"))


def read_drawings(text):
    """{byte: rows} from the list: 'XX name', then HEIGHT rows of '#' and '.'."""
    drawings = {}
    lines = text.splitlines()
    index = 0
    while index < len(lines):
        line = lines[index]
        index += 1
        if not line.strip() or line.startswith("# "):
            continue
        match = re.match(r"^([0-9A-F]{2}) \S", line)
        if not match:
            fail(f"line {index}: expected a byte and its name, found {line!r}")
        byte = int(match.group(1), 16)
        if byte in drawings:
            fail(f"byte {byte:02X} is drawn twice")
        rows = lines[index:index + HEIGHT]
        if len(rows) != HEIGHT or not all(re.fullmatch(r"[#.]{%d}" % WIDTH, row) for row in rows):
            fail(f"byte {byte:02X} is not {HEIGHT} rows of {WIDTH} pixels")
        drawings[byte] = [[1 if pixel == "#" else 0 for pixel in row] for row in rows]
        index += HEIGHT
    return drawings


def table(spleen, drawings):
    """The 256 glyphs, each HEIGHT rows of WIDTH pixels."""
    glyphs = []
    for byte in range(256):
        character = character_of(byte)
        drawn = drawings.get(byte)
        found = spleen.get(character) if character is not None else None
        if drawn is not None and found is not None:
            fail(f"byte {byte:02X} is drawn, but Spleen has U+{character:04X}")
        if character is None:
            if drawn is not None:
                fail("byte 00 is blank and cannot be drawn")
            glyphs.append([[0] * WIDTH for _ in range(HEIGHT)])
        elif drawn is not None:
            glyphs.append(drawn)
        elif found is not None:
            width, rows = found
            if width != WIDTH or len(rows) != HEIGHT:
                fail(f"Spleen's U+{character:04X} is not {WIDTH}x{HEIGHT}")
            glyphs.append(rows)
        else:
            fail(f"byte {byte:02X} (U+{character:04X}) is neither in Spleen nor drawn")
    return glyphs


def header(glyphs, sources):
    out = [
        "/* Made by tools/console_font.py from %s; not to be edited. */" % " and ".join(sources),
        "",
        "#ifndef CONSOLE_GLYPHS_H",
        "#define CONSOLE_GLYPHS_H",
        "",
        "/* Code page 437 in 6x12 cells: twelve rows a byte, the leftmost pixel in bit 7. */",
        "static const unsigned char console_glyphs[256][%d] = {" % HEIGHT,
    ]
    for byte, rows in enumerate(glyphs):
        values = []
        for row in rows:
            value = 0
            for x, pixel in enumerate(row):
                value |= pixel << (7 - x)
            values.append("0x%02X" % value)
        out.append("    {%s}, /* %02X */" % (", ".join(values), byte))
    out += ["};", "", "#endif /* CONSOLE_GLYPHS_H */", ""]
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--spleen", type=Path, required=True, help="Spleen's 6x12 BDF")
    parser.add_argument("--record", type=Path, required=True, help="the SOURCE.txt pinning it")
    parser.add_argument("--glyphs", type=Path, required=True, help="the glyphs drawn here")
    parser.add_argument("--output", type=Path, required=True, help="the header to write")
    args = parser.parse_args()

    spleen, _ = bdf_glyphs(pinned(args.record, args.spleen).decode("ascii"))
    drawings = read_drawings(args.glyphs.read_text())
    text = header(table(spleen, drawings), [args.spleen.name, args.glyphs.name])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(text)


if __name__ == "__main__":
    main()
