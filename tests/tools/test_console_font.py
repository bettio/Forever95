#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/console_font.py: the console window's glyphs, a table for each cell of its font list.

The tables made from Spleen and the committed drawings must hold, in the
font list's order, 256 glyphs of each cell's size: Spleen's own glyph where
a cell is one of Spleen's sizes, the same glyph placed and not scaled where
it is not, the drawing for a byte Spleen lacks, and nothing for byte 0. A
cell's lines must join its neighbours' whatever the cell: what a line byte
shows on one side of its cell depends only on the arm it has there. The
drawings must hold only bytes Spleen lacks. A list that draws a byte Spleen
has, leaves one out, draws one twice, draws one short of its rows, or draws
a line where lines are drawn by rule, must be refused.

  test_console_font.py TOOLS_DIR PROGRAMS_DIR THIRD_PARTY_DIR
"""
import importlib.util
import os
import sys
from pathlib import Path

sys.dont_write_bytecode = True

CELLS = [(4, 6), (5, 12), (6, 8), (6, 12), (7, 12), (7, 14), (7, 15), (8, 8), (8, 12), (8, 16),
         (10, 18), (10, 20), (12, 16), (12, 22)]


def load(directory, name):
    sys.path.insert(0, directory)
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


failures = []


def check(name, condition):
    if not condition:
        failures.append(name)
    print("%s %s" % (name, "ok" if condition else "FAIL"))


def refused(font, spleens, drawn):
    try:
        font.tables_of(spleens, drawn)
    except SystemExit:
        return True
    return False


def window(rows, left, top, width, height):
    return [row[left:left + width] for row in rows[top:top + height]]


def ink_outside(rows, left, top, width, height):
    return any(pixel and not (left <= x < left + width and top <= y < top + height)
               for y, row in enumerate(rows) for x, pixel in enumerate(row))


def side(rows, which):
    return {"up": rows[0], "down": rows[-1], "left": [row[0] for row in rows],
            "right": [row[-1] for row in rows]}[which]


SIDES = ("up", "down", "left", "right")

# The lines that run straight through a cell: what each kind of arm shows on its side.
STRAIGHT = {("up", "1"): 0xB3, ("down", "1"): 0xB3, ("left", "1"): 0xC4, ("right", "1"): 0xC4,
            ("up", "2"): 0xBA, ("down", "2"): 0xBA, ("left", "2"): 0xCD, ("right", "2"): 0xCD}


def lines_join(font, glyphs, width):
    """Every line byte meets its neighbour: an arm lights, on its side of the
    cell, what the straight line of its kind lights there. In a cell wide
    enough to keep a double line off its sides it lights nothing else, and a
    side without an arm is dark; four pixels are too few for that on the
    right, where a double line's second stroke runs."""
    for index, which in enumerate(SIDES):
        exact = width > 4 or which != "right"
        for byte, arms in font.ARMS.items():
            shown = side(glyphs[byte], which)
            through = ([0] * len(shown) if arms[index] == "0"
                       else side(glyphs[STRAIGHT[which, arms[index]]], which))
            if exact and shown != through:
                return False
            if any(lit and not pixel for lit, pixel in zip(through, shown)):
                return False
    return True


def lines_differ(glyphs):
    """A single line and a double one show differently on every side, and both show."""
    return all(any(side(glyphs[STRAIGHT[which, "1"]], which)) and
               any(side(glyphs[STRAIGHT[which, "2"]], which)) and
               side(glyphs[STRAIGHT[which, "1"]], which) != side(glyphs[STRAIGHT[which, "2"]], which)
               for which in SIDES)


def main():
    tools, programs, third_party = sys.argv[1:4]
    font = load(tools, "console_font")
    record = Path(third_party) / "spleen" / "SOURCE.txt"
    spleens = {}
    for name in ("5x8", "6x12", "8x16"):
        path = Path(third_party) / "spleen" / ("spleen-%s.bdf" % name)
        spleens[name], _ = font.bdf_glyphs(font.pinned(record, path).decode("ascii"))
    texts = {"4x6": "glyphs-4x6.txt", "5x8": "glyphs-5x8.txt", "6x12": "glyphs.txt",
             "8x16": "glyphs-8x16.txt"}
    texts = {name: (Path(programs) / "console" / file).read_text() for name, file in texts.items()}
    drawn = {name: font.read_drawings(text, *font.DESIGNS[name][0]) for name, text in texts.items()}
    tables = font.tables_of(spleens, drawn)
    by_cell = dict(tables)

    check("cells", [cell for cell, _ in tables] == CELLS)
    check("count", all(len(glyphs) == 256 and
                       all(len(rows) == height and all(len(row) == width for row in rows)
                           for rows in glyphs)
                       for (width, height), glyphs in tables))
    check("blank_zero", all(not font.inked(glyphs[0]) for _, glyphs in tables))
    check("blank_space", all(not font.inked(glyphs[0x20]) for _, glyphs in tables))
    check("full_block", all(all(all(row) for row in glyphs[0xDB]) for _, glyphs in tables))

    native = by_cell[(6, 12)]
    check("spleen_letter", native[0x41] == spleens["6x12"][0x41][1])
    check("spleen_picture", native[0x03] == spleens["6x12"][0x2665][1])
    check("spleen_high", native[0x82] == spleens["6x12"][0xE9][1])
    check("spleen_large", by_cell[(8, 16)][0x41] == spleens["8x16"][0x41][1] and
          by_cell[(8, 16)][0xC4] == spleens["8x16"][0x2500][1])
    check("drawn_only_missing",
          [len(drawn[name]) for name in ("5x8", "6x12", "8x16")] == [109, 92, 3] and
          all(not font.inked(spleens[name].get(font.character_of(byte), (0, []))[1])
              for name in ("5x8", "6x12", "8x16") for byte in drawn[name]))
    check("drawn_letters", sorted(drawn["4x6"]) == list(range(0x21, 0x7F)) and
          by_cell[(4, 6)][0x41] == drawn["4x6"][0x41])

    # A cell that is none of Spleen's shows a smaller size's glyph where the list puts it.
    check("placed_small", window(by_cell[(8, 8)][0x41], 2, 0, 5, 8) == spleens["5x8"][0x41][1] and
          not ink_outside(by_cell[(8, 8)][0x41], 2, 0, 5, 8))
    check("placed_drawn", window(by_cell[(5, 12)][0x80], 0, 2, 5, 8) == drawn["5x8"][0x80] and
          not ink_outside(by_cell[(5, 12)][0x80], 0, 2, 5, 8))
    check("placed_medium", window(by_cell[(7, 15)][0x41], 1, 2, 6, 12) == spleens["6x12"][0x41][1]
          and not ink_outside(by_cell[(7, 15)][0x41], 1, 2, 6, 12))
    check("placed_large", window(by_cell[(12, 22)][0x41], 2, 3, 8, 16) == spleens["8x16"][0x41][1]
          and not ink_outside(by_cell[(12, 22)][0x41], 2, 3, 8, 16))
    check("reduced_high", font.inked(by_cell[(4, 6)][0x80]) and
          not any(row[3] for row in by_cell[(4, 6)][0x80]))

    check("lines_join", all(lines_join(font, glyphs, width) for (width, _), glyphs in tables))
    check("lines_differ", all(lines_differ(glyphs) for _, glyphs in tables))
    check("lines_run", all(any(all(row) for row in glyphs[0xC4]) and
                           any(all(row[x] for row in glyphs[0xB3]) for x in range(width))
                           for (width, _), glyphs in tables))
    check("rule_draws_first_lines",
          all(font.joined_glyphs(6, 12, 1)[byte] == native[byte] for byte in range(0xB0, 0xE0)))

    header = font.header(tables, ["a", "b"])
    check("header_row", "static const unsigned char console_glyphs_6x12[256 * 12] = {" in header and
          "    0x00, 0x70, 0x88, 0x88, 0x88, 0xF8, 0x88, 0x88, 0x88, 0x00, 0x00, 0x00, /* 41 */"
          in header)
    check("header_wide", "static const unsigned char console_glyphs_10x18[256 * 36] = {" in header
          and "    " + "0xFF, 0xC0, " * 18 + "/* DB */" in header)

    bios = font.bios_tables(tables)
    small, middle, large = (glyphs for _, glyphs in bios)
    check("bios_cells", [cell for cell, _ in bios] == [(8, 8), (8, 14), (8, 16)] and
          small == by_cell[(8, 8)] and large == by_cell[(8, 16)] and
          all(len(rows) == 14 for rows in middle))
    # A letter's rows stay where they are, and the dots over a capital are seen.
    check("bios_14_rows", middle[0x41] == large[0x41][1:15] and middle[0x67] == large[0x67][1:15] and
          middle[0x8E][0] == large[0x8E][0] and middle[0x8E][2:] == large[0x8E][3:15])
    check("bios_14_lines", lines_join(font, middle, 8) and lines_differ(middle))
    named = font.header(bios, ["a"], "bios_glyphs", "size")
    check("bios_header", "#ifndef BIOS_GLYPHS_H" in named and
          "static const unsigned char bios_glyphs_8x14[256 * 14] = {" in named)

    def without(name, byte):
        return {**drawn, name: {key: rows for key, rows in drawn[name].items() if key != byte}}

    def with_drawing(name, byte):
        width, height = font.DESIGNS[name][0]
        return {**drawn, name: {**drawn[name], byte: [[1] * width for _ in range(height)]}}

    check("accepts_own", not refused(font, spleens, drawn))
    check("refuses_missing", refused(font, spleens, without("6x12", 0xB0)) and
          refused(font, spleens, without("5x8", 0x80)) and
          refused(font, spleens, without("8x16", 0x10)))
    check("refuses_spleen_byte", refused(font, spleens, with_drawing("6x12", 0x41)) and
          refused(font, spleens, with_drawing("5x8", 0x41)))
    check("refuses_ruled_line", refused(font, spleens, with_drawing("5x8", 0xB3)) and
          refused(font, spleens, with_drawing("4x6", 0xC4)))
    first_drawn_line = min(byte for byte in drawn["6x12"] if byte in font.ARMS)
    check("refuses_other_first_lines",
          refused(font, spleens, {**drawn, "6x12": {**drawn["6x12"],
                                                    first_drawn_line: [[1] * 6] * 12}}))
    check("refuses_no_size",
          refused(font, {name: spleens[name] for name in ("5x8", "6x12")}, drawn))

    def refuses_text(text):
        try:
            font.read_drawings(text, 6, 12)
        except SystemExit:
            return True
        return False

    shade = texts["6x12"].split("\nB0 ")[1].split("\n")[1:13]
    check("reads_own", not refuses_text(texts["6x12"]))
    check("refuses_twice", refuses_text(texts["6x12"] + "\nB0 again\n" + "\n".join(shade) + "\n"))
    check("refuses_short", refuses_text("B0 short\n" + "######\n" * 11))
    check("refuses_narrow", refuses_text("B0 narrow\n" + "#####\n" * 12))

    print("console_font: %s" % ("PASS" if not failures else "FAIL " + " ".join(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
