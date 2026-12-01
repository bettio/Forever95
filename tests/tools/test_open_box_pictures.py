#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The Open box's toolbar pictures in the committed build.

COMDLG32 names its buttons' pictures (its PICTURE_ constants) as indexes into
COMCTL32's view strip, and ours is the folder windows' strip from picture
FIRST on. Every picture named must be drawn, not left the button face's grey.

  test_open_box_pictures.py ART FIRST EXPLORER_C
"""
import re
import sys
from pathlib import Path

PICTURE_SIZE = 16
FACE = "g"


def main():
    art, first, source = Path(sys.argv[1]), int(sys.argv[2]), Path(sys.argv[3])
    rows = [row for row in art.read_text(encoding="ascii").splitlines() if row]
    named = re.findall(r"^#define PICTURE_([A-Z_]+) (\d+)$",
                       source.read_text(encoding="latin-1"), re.M)
    failures = [] if named else ["no PICTURE_ constants"]
    for name, index in named:
        left = (first + int(index)) * PICTURE_SIZE
        cells = "".join(row[left:left + PICTURE_SIZE] for row in rows)
        if len(cells) != PICTURE_SIZE * len(rows) or set(cells) == {FACE}:
            failures.append(name)
            print(f"FAIL: picture {index} ({name}) is not drawn")
    print("open_box_pictures: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
