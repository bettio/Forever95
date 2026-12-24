#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make the console window's glyphs: code page 437 in every cell of its font list.

The console window (programs/console) draws its cells itself, from tables of
its own, so that it adds no face to the list GDI enumerates (Q35FONT). Its
font list holds the fourteen cells Windows 95's holds, and each gets a table
here, made from four designs:

  6x12 and 8x16  Spleen's, as they are;
  5x8            Spleen's, which holds little more than ASCII;
  4x6            drawn here, its letters three pixels by five.

A byte's glyph is the design's for the character code page 437 gives it, the
control bytes and 0x7F standing for the pictures IBM's PC showed for them;
the bytes whose character a Spleen size lacks, or leaves blank, are drawn in
a list of their own, which may hold nothing else. Byte 0 is blank.

A cell no design has shows the nearest smaller design, placed in it and not
scaled. Its lines, shades and blocks (0xB0 to 0xDF) are then not the
design's: they are drawn by rule in the cell itself, edge to edge, so that
boxes join across cells. The same rule gives the 4x6 design its lines, and
the bytes that design does not draw are the 5x8 design's with a column and
two rows merged away.

The tables are a C header, one array a cell: a byte's rows top first, each
row one byte for a cell up to eight pixels wide and two for a wider one,
the leftmost pixel in the first byte's bit 7.

--bios writes another header, the letters a DOS program finds in its video
ROM: the 8x8 and 8x16 cells' tables, and one of 8x14, the 8x16 design with
its first two rows joined and its last two, its lines drawn by rule.

  console_font.py --record SOURCE.txt --spleen BDF... --drawn CELL LIST...
                  [--output HEADER] [--bios HEADER]
"""

import argparse
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from font_table import bdf_glyphs, pinned  # noqa: E402

# What IBM's PC showed for bytes 0x01-0x1F, as Unicode.
CONTROL_PICTURES = [
    None, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022,
    0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,
    0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8,
    0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC,
]
HOUSE = 0x2302

# The shades, the lines and the blocks: what joins across cells.
FIRST_JOINED = 0xB0
LAST_JOINED = 0xDF

# Each line byte's arms, up, down, left and right: 0 none, 1 single, 2 double.
ARMS = {
    0xB3: "1100", 0xB4: "1110", 0xB5: "1120", 0xB6: "2210", 0xB7: "0210", 0xB8: "0120",
    0xB9: "2220", 0xBA: "2200", 0xBB: "0220", 0xBC: "2020", 0xBD: "2010", 0xBE: "1020",
    0xBF: "0110", 0xC0: "1001", 0xC1: "1011", 0xC2: "0111", 0xC3: "1101", 0xC4: "0011",
    0xC5: "1111", 0xC6: "1102", 0xC7: "2201", 0xC8: "2002", 0xC9: "0202", 0xCA: "2022",
    0xCB: "0222", 0xCC: "2202", 0xCD: "0022", 0xCE: "2222", 0xCF: "1022", 0xD0: "2011",
    0xD1: "0122", 0xD2: "0211", 0xD3: "2001", 0xD4: "1002", 0xD5: "0102", 0xD6: "0201",
    0xD7: "2211", 0xD8: "1122", 0xD9: "1010", 0xDA: "0101",
}

# The designs: each one's cell, and whether it draws its own lines.
DESIGNS = {
    "4x6": ((4, 6), False),
    "5x8": ((5, 8), False),
    "6x12": ((6, 12), True),
    "8x16": ((8, 16), True),
}

# The font list's cells: the design each shows, and where in the cell its
# left column and top row go. A design's baseline stays where the cell's
# height leaves it room above and below.
CELLS = (
    ((4, 6), "4x6", (0, 0)),
    ((5, 12), "5x8", (0, 2)),
    ((6, 8), "5x8", (1, 0)),
    ((6, 12), "6x12", (0, 0)),
    ((7, 12), "6x12", (1, 0)),
    ((7, 14), "6x12", (1, 1)),
    ((7, 15), "6x12", (1, 2)),
    ((8, 8), "5x8", (2, 0)),
    ((8, 12), "6x12", (1, 0)),
    ((8, 16), "8x16", (0, 0)),
    ((10, 18), "8x16", (1, 1)),
    ((10, 20), "8x16", (1, 2)),
    ((12, 16), "8x16", (2, 0)),
    ((12, 22), "8x16", (2, 3)),
)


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


def blank(width, height):
    return [[0] * width for _ in range(height)]


def joined(byte):
    return FIRST_JOINED <= byte <= LAST_JOINED


def read_drawings(text, width, height):
    """{byte: rows} from a list: 'XX name', then `height` rows of '#' and '.'."""
    drawings = {}
    lines = text.splitlines()
    index = 0
    while index < len(lines):
        line = lines[index]
        index += 1
        if not line.strip() or line == "#" or line.startswith("# "):
            continue
        match = re.match(r"^([0-9A-F]{2}) \S", line)
        if not match:
            fail(f"line {index}: expected a byte and its name, found {line!r}")
        byte = int(match.group(1), 16)
        if byte in drawings:
            fail(f"byte {byte:02X} is drawn twice")
        rows = lines[index:index + height]
        if len(rows) != height or not all(re.fullmatch(r"[#.]{%d}" % width, row) for row in rows):
            fail(f"byte {byte:02X} is not {height} rows of {width} pixels")
        drawings[byte] = [[1 if pixel == "#" else 0 for pixel in row] for row in rows]
        index += height
    return drawings


def inked(rows):
    return any(any(row) for row in rows)


def design(spleen, drawings, width, height, lines):
    """A design's 256 glyphs, None for a line byte of a design that draws no lines.

    Spleen's glyph where it has one with ink, else the drawing; a byte may
    not be both, and none but a line byte may be neither.
    """
    glyphs = []
    for byte in range(256):
        character = character_of(byte)
        drawn = drawings.get(byte)
        found = spleen.get(character) if character is not None else None
        if found is not None and (found[0] != width or len(found[1]) != height):
            fail(f"Spleen's U+{character:04X} is not {width}x{height}")
        # Spleen keeps a blank for a character it does not draw; the space and 0xFF are blanks.
        if found is not None and not inked(found[1]) and byte not in (0x20, 0xFF):
            found = None
        if drawn is not None and found is not None:
            fail(f"byte {byte:02X} is drawn, but Spleen has U+{character:04X}")
        if character is None:
            if drawn is not None:
                fail("byte 00 is blank and cannot be drawn")
            glyphs.append(blank(width, height))
        elif drawn is not None:
            if joined(byte) and not lines:
                fail(f"byte {byte:02X} is drawn in a design whose lines are drawn by rule")
            glyphs.append(drawn)
        elif joined(byte) and not lines:
            glyphs.append(None)
        elif found is not None:
            glyphs.append(found[1])
        else:
            fail(f"byte {byte:02X} (U+{character:04X}) is neither in Spleen nor drawn")
    return glyphs


def outline(inside, width, height, thick):
    """The edge of a shape that runs past the cell: `thick` wide where it runs down, 1 across."""
    rows = blank(width, height)
    for y in range(height):
        for x in range(width):
            if (x, y) in inside and any((x + dx, y + dy) not in inside
                                        for dx in range(-thick, thick + 1)
                                        for dy in (-1, 0, 1)):
                rows[y][x] = 1
    return rows


def line_glyph(arms, width, height, thick):
    """One line byte in a cell.

    A single line down is `thick` columns at the cell's middle, a single
    line across one row; a double line is the two edges of a band, a column
    or a row between them. Double arms that meet are one shape, whose edge
    turns the corners; a single arm stops at the band it meets, and a single
    line with both its arms runs through.
    """
    up, down, left, right = (int(arm) for arm in arms)
    column = width // 2 - (thick - 1)
    row = (height - 1) // 2
    band_left = column - 1
    band_right = band_left + 2 * thick
    band_top = row - 1
    band_bottom = row + 1
    double_down = up == 2 or down == 2
    double_across = left == 2 or right == 2
    # Far enough past the cell that its border is never the shape's edge.
    margin = thick + 1
    far_left, far_right = -margin, width + margin - 1
    far_top, far_bottom = -margin, height + margin - 1

    inside = set()

    def fill(x0, x1, y0, y1):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                inside.add((x, y))

    # A band reaches the far side of a band it meets, else the middle.
    if up == 2:
        fill(band_left, band_right, far_top, band_bottom if double_across else row)
    if down == 2:
        fill(band_left, band_right, band_top if double_across else row, far_bottom)
    if left == 2:
        fill(far_left, band_right if double_down else column + thick - 1, band_top, band_bottom)
    if right == 2:
        fill(band_left if double_down else column, far_right, band_top, band_bottom)
    rows = outline(inside, width, height, thick)

    def draw(x0, x1, y0, y1):
        for y in range(max(y0, 0), min(y1, height - 1) + 1):
            for x in range(max(x0, 0), min(x1, width - 1) + 1):
                rows[y][x] = 1

    if up == 1 and down == 1:
        draw(column, column + thick - 1, 0, height - 1)
    elif up == 1:
        draw(column, column + thick - 1, 0, band_top if double_across else row)
    elif down == 1:
        draw(column, column + thick - 1, band_bottom if double_across else row, height - 1)
    if left == 1 and right == 1:
        draw(0, width - 1, row, row)
    elif left == 1:
        draw(0, band_left + thick - 1 if double_down else column + thick - 1, row, row)
    elif right == 1:
        draw(band_right - thick + 1 if double_down else column, width - 1, row, row)
    return rows


def joined_glyphs(width, height, thick):
    """{byte: rows} for 0xB0 to 0xDF, drawn by rule in a cell."""
    def pattern(test):
        return [[1 if test(x, y) else 0 for x in range(width)] for y in range(height)]

    glyphs = {
        0xB0: pattern(lambda x, y: x % 2 == 0 and y % 2 == 0),
        0xB1: pattern(lambda x, y: (x + y) % 2 == 0),
        0xB2: pattern(lambda x, y: x % 2 == 0 or y % 2 == 0),
        0xDB: pattern(lambda x, y: True),
        0xDC: pattern(lambda x, y: y >= height // 2),
        0xDD: pattern(lambda x, y: x < width // 2),
        0xDE: pattern(lambda x, y: x >= width // 2),
        0xDF: pattern(lambda x, y: y < height // 2),
    }
    for byte, arms in ARMS.items():
        glyphs[byte] = line_glyph(arms, width, height, thick)
    return glyphs


def placed(rows, width, height, left, top):
    """A design's glyph in a larger cell, its top left at (`left`, `top`)."""
    cell = blank(width, height)
    for y, row in enumerate(rows):
        for x, pixel in enumerate(row):
            cell[top + y][left + x] = pixel
    return cell


def merged(rows, count):
    """Rows merged pair by pair, the two neighbours that differ least first, until `count` are left."""
    rows = [list(row) for row in rows]
    while len(rows) > count:
        costs = [sum(a != b for a, b in zip(rows[index], rows[index + 1]))
                 for index in range(len(rows) - 1)]
        index = costs.index(min(costs))
        rows[index:index + 2] = [[a | b for a, b in zip(rows[index], rows[index + 1])]]
    return rows


def reduced(rows):
    """A 5x8 glyph in the 4x6 design's cell: three columns of ink and a blank one, six rows."""
    columns = [list(column) for column in zip(*rows)]
    # The fifth column is the design's gap; the little ink it holds joins the fourth's.
    columns[3:5] = [[a | b for a, b in zip(columns[3], columns[4])]]
    columns = merged(columns, 3) + [[0] * len(rows)]
    return merged([list(row) for row in zip(*columns)], 6)


def cell_table(cell, designs):
    """The 256 glyphs of one of the font list's cells."""
    for size, name, (left, top) in CELLS:
        if size == cell:
            break
    else:
        fail(f"the font list has no {cell[0]}x{cell[1]} cell")
    (design_width, design_height), own_lines = DESIGNS[name]
    width, height = cell
    native = own_lines and cell == (design_width, design_height)
    lines = None if native else joined_glyphs(width, height, 2 if name == "8x16" else 1)
    glyphs = []
    for byte in range(256):
        if lines is not None and joined(byte):
            glyphs.append(lines[byte])
        else:
            glyphs.append(placed(designs[name][byte], width, height, left, top))
    return glyphs


def ends_joined(rows):
    """An 8x16 glyph in 14 rows, those between where they were: only a mark over a capital has ink in the first."""
    either = lambda one, other: [a | b for a, b in zip(one, other)]
    return [either(rows[0], rows[1])] + [list(row) for row in rows[2:-2]] + [either(rows[-2], rows[-1])]


def bios_tables(tables):
    """[(cell, glyphs)] for the three cells of a VGA's BIOS, from the font list's."""
    by_cell = dict(tables)
    lines = joined_glyphs(8, 14, 2)
    middle = [lines[byte] if joined(byte) else ends_joined(rows)
              for byte, rows in enumerate(by_cell[(8, 16)])]
    return [((8, 8), by_cell[(8, 8)]), ((8, 14), middle), ((8, 16), by_cell[(8, 16)])]


def small_design(drawings, base):
    """The 4x6 design: its drawings, and the 5x8 design's other glyphs reduced."""
    glyphs = []
    for byte in range(256):
        if byte in drawings:
            if joined(byte):
                fail(f"byte {byte:02X} is drawn in a design whose lines are drawn by rule")
            glyphs.append(drawings[byte])
        elif base[byte] is None:
            glyphs.append(None)
        else:
            glyphs.append(reduced(base[byte]))
    return glyphs


def row_bytes(width):
    return (width + 7) // 8


def header(tables, sources, name="console_glyphs", what="cell of the console window's font list"):
    out = [
        "/*",
        " * Made by tools/console_font.py, not to be edited, from:",
        *[" *   %s" % source for source in sources],
        " */",
        "",
        "#ifndef %s_H" % name.upper(),
        "#define %s_H" % name.upper(),
        "",
        "/*",
        " * Code page 437 in each %s: a byte's" % what,
        " * rows top first, a row's leftmost pixel in its first byte's bit 7.",
        " */",
    ]
    for (width, height), glyphs in tables:
        size = row_bytes(width)
        out.append("")
        out.append("static const unsigned char %s_%dx%d[256 * %d] = {"
                   % (name, width, height, height * size))
        for byte, rows in enumerate(glyphs):
            values = []
            for row in rows:
                value = 0
                for x, pixel in enumerate(row):
                    value |= pixel << (size * 8 - 1 - x)
                values += ["0x%02X" % ((value >> (8 * (size - 1 - index))) & 0xFF)
                           for index in range(size)]
            out.append("    %s, /* %02X */" % (", ".join(values), byte))
        out.append("};")
    out += ["", "#endif /* %s_H */" % name.upper(), ""]
    return "\n".join(out)


def tables_of(spleens, drawn):
    """[(cell, glyphs)] for every cell, from Spleen's sizes and the drawings by design."""
    designs = {}
    for name in ("5x8", "6x12", "8x16"):
        (width, height), lines = DESIGNS[name]
        if name not in spleens:
            fail(f"no Spleen {name} was given")
        designs[name] = design(spleens[name], drawn.get(name, {}), width, height, lines)
    designs["4x6"] = small_design(drawn.get("4x6", {}), designs["5x8"])

    # The rule must draw the 6x12 design's own lines, which were drawn first.
    ruled = joined_glyphs(6, 12, 1)
    for byte in range(FIRST_JOINED, LAST_JOINED + 1):
        if ruled[byte] != designs["6x12"][byte]:
            fail(f"the rule does not draw the 6x12 design's byte {byte:02X}")

    return [(cell, cell_table(cell, designs)) for cell, _, _ in CELLS]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--record", type=Path, required=True, help="the SOURCE.txt pinning Spleen")
    parser.add_argument("--spleen", type=Path, action="append", required=True,
                        help="one of Spleen's BDFs: 5x8, 6x12 and 8x16 are needed")
    parser.add_argument("--drawn", nargs=2, action="append", default=[],
                        metavar=("DESIGN", "LIST"), help="the glyphs drawn here for a design")
    parser.add_argument("--output", type=Path, help="the header to write")
    parser.add_argument("--bios", type=Path, help="the one of a video ROM's letters")
    args = parser.parse_args()
    if args.output is None and args.bios is None:
        parser.error("no header to write was named")

    spleens = {}
    sources = []
    for path in args.spleen:
        glyphs, _ = bdf_glyphs(pinned(args.record, path).decode("ascii"))
        width, rows = glyphs[0x41]
        spleens["%dx%d" % (width, len(rows))] = glyphs
        sources.append(path.name)
    drawn = {}
    for name, path in args.drawn:
        if name not in DESIGNS:
            fail(f"{name} is not a design")
        (width, height), _ = DESIGNS[name]
        drawn[name] = read_drawings(Path(path).read_text(), width, height)
        sources.append(Path(path).name)

    tables = tables_of(spleens, drawn)
    for path, text in ((args.output, header(tables, sources)),
                       (args.bios, header(bios_tables(tables), sources, "bios_glyphs",
                                          "size of a VGA's letters"))):
        if path is not None:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
