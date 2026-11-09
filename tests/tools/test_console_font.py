#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/console_font.py: the console window's 256 glyphs.

The table made from Spleen and the committed drawings must give Spleen's own
glyph for a byte Spleen has, the drawing for a byte it lacks, and nothing for
byte 0; the drawings must hold only bytes Spleen lacks. A list that draws a
byte Spleen has, leaves one out, draws one twice, or draws one short of its
rows, must be refused.

  test_console_font.py TOOLS_DIR PROGRAMS_DIR THIRD_PARTY_DIR
"""
import importlib.util
import os
import sys
from pathlib import Path

sys.dont_write_bytecode = True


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


def refused(font, spleen, text):
    try:
        font.table(spleen, font.read_drawings(text))
    except SystemExit:
        return True
    return False


def main():
    tools, programs, third_party = sys.argv[1:4]
    font = load(tools, "console_font")
    spleen_path = Path(third_party) / "spleen" / "spleen-6x12.bdf"
    record = Path(third_party) / "spleen" / "SOURCE.txt"
    spleen, _ = font.bdf_glyphs(font.pinned(record, spleen_path).decode("ascii"))
    text = (Path(programs) / "console" / "glyphs.txt").read_text()
    drawings = font.read_drawings(text)
    glyphs = font.table(spleen, drawings)

    check("count", len(glyphs) == 256 and all(len(rows) == 12 for rows in glyphs))
    check("blank_zero", glyphs[0] == [[0] * 6 for _ in range(12)])
    check("spleen_letter", glyphs[0x41] == spleen[0x41][1])
    check("spleen_picture", glyphs[0x03] == spleen[0x2665][1])
    check("spleen_high", glyphs[0x82] == spleen[0xE9][1])
    check("drawn_block", glyphs[0xDB] == [[1] * 6 for _ in range(12)])
    check("drawn_only_missing",
          len(drawings) == 92 and
          all(font.character_of(byte) not in spleen for byte in drawings))

    header = font.header(glyphs, ["a", "b"])
    check("header_row", "    {0x00, 0x70, 0x88, 0x88, 0x88, 0xF8, 0x88, 0x88, 0x88, 0x00, 0x00, "
                        "0x00}, /* 41 */" in header)

    shade = text.split("\nB0 ")[1].split("\n")[1:13]
    without_b0 = text.replace("B0 light shade\n" + "\n".join(shade) + "\n", "")
    check("refuses_missing", refused(font, spleen, without_b0))
    check("refuses_spleen_byte", refused(font, spleen, text + "\n41 a letter\n" + "######\n" * 12))
    check("refuses_twice", refused(font, spleen, text + "\nB0 again\n" + "\n".join(shade) + "\n"))
    check("refuses_short", refused(font, spleen, without_b0 + "\nB0 short\n" + "######\n" * 11))

    print("console_font: %s" % ("PASS" if not failures else "FAIL " + " ".join(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
