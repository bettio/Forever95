#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The screenshot comparison, without QEMU and without Windows 95's pictures.

Writes BMPs of my own, bottom-up and top-down, and reads them back; compares
frames that differ in known pixels inside and outside the shot's areas and
masks; groups the differences into regions with their colour pairs; and lets
a fake driver whose frames change a set number of times settle, then keeps the
frames a blinking caret needs.

  test_shots_compare.py TOOLS_DIR
"""
import struct
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
import shots_compare as shots  # noqa: E402

failures = []


def expect(what, condition):
    if not condition:
        failures.append(what)
        print(f"FAIL: {what}")


def bmp(width, height, pixel, top_down=False):
    stride = (width * 3 + 3) & ~3
    rows = []
    for y in range(height):
        row = b"".join(bytes(reversed(pixel(x, y))) for x in range(width))
        rows.append(row + bytes(stride - len(row)))
    if not top_down:
        rows.reverse()
    body = b"".join(rows)
    header = struct.pack("<2sIHHI", b"BM", 54 + len(body), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, width, -height if top_down else height, 1, 24, 0,
                       len(body), 0, 0, 0, 0)
    return header + info + body


def frame(width, height, pixel):
    return shots.Frame(width, height, b"".join(pixel(x, y) for y in range(height)
                                               for x in range(width)))


def gradient(x, y):
    return bytes((x * 10 % 256, y * 20 % 256, (x + y) % 256))


def test_bmp():
    with tempfile.TemporaryDirectory() as work:
        for top_down in (False, True):
            path = Path(work) / "A.BMP"
            path.write_bytes(bmp(5, 3, gradient, top_down))
            width, height, pixels = shots.read_bmp(path)
            expect(f"a BMP's size (top_down={top_down})", (width, height) == (5, 3))
            expect(f"a BMP's pixels, top row first (top_down={top_down})",
                   pixels == frame(5, 3, gradient).pixels)
        path.write_bytes(path.read_bytes()[:28] + struct.pack("<H", 8) + path.read_bytes()[30:])
        try:
            shots.read_bmp(path)
            expect("an 8-bit BMP is refused", False)
        except ValueError:
            pass


def test_differing():
    reference = frame(20, 10, gradient)
    changed = {(2, 2), (3, 2), (15, 5), (15, 8), (18, 8), (9, 9)}

    def ours_pixel(x, y):
        return b"\x01\x02\x03" if (x, y) in changed else gradient(x, y)

    ours = frame(20, 10, ours_pixel)
    areas = [(0, 0, 10, 10), (14, 4, 17, 7)]
    found = shots.differing(reference, ours, areas, [])
    # (18, 8) and (15, 8), below the second area, are in no area.
    expect("pixels outside the areas are not compared",
           sorted(found) == [(2, 2), (3, 2), (9, 9), (15, 5)])
    found = shots.differing(reference, ours, areas, [(9, 9, 10, 10)])
    expect("a masked pixel is not compared", (9, 9) not in found and len(found) == 3)
    expect("equal frames do not differ", shots.differing(reference, reference, areas, []) == [])

    boxes = shots.regions(found, reference, ours)
    expect("touching pixels make one region, the others their own", len(boxes) == 2)
    first = boxes[0]
    expect("a region's box and size", first[:5] == (2, 2, 4, 3, 2))
    expect("a region's colour pairs name both sides",
           all(ours_hex == "010203" for (_, ours_hex), _ in first[5]))


class FakeDriver:
    """Frames that change on each of the first CHANGES requests, then stay."""

    def __init__(self, changes):
        self.changes = changes
        self.taken = 0

    def frame(self):
        self.taken += 1
        step = min(self.taken, self.changes + 1)
        return frame(8, 8, lambda x, y: bytes((step, x, y)))


def test_settle():
    shots.SETTLE_POLL_SECONDS = 0.001
    shots.CARET_WINDOW_SECONDS = 0.02
    driver = FakeDriver(3)
    frames = shots.settled_frames(driver, [(0, 0, 8, 8)], [])
    expect("settling waits for two equal frames", driver.taken >= 5)
    expect("the first frame kept is the settled one", frames[0].pixels[0] == 4)
    expect("more frames are kept for a blinking caret", len(frames) > 1)
    driver = FakeDriver(3)
    expect("without keeping, only the settled frame comes back",
           len(shots.settled_frames(driver, [(0, 0, 8, 8)], [], keep=False)) == 1)

    # A change only under a mask counts as settled at once.
    class MaskedDriver(FakeDriver):
        def frame(self):
            self.taken += 1
            return frame(8, 8, lambda x, y: bytes((self.taken if (x, y) == (0, 0) else 0, 0, 0)))

    driver = MaskedDriver(0)
    shots.settled_frames(driver, [(0, 0, 8, 8)], [(0, 0, 1, 1)], keep=False)
    expect("a change under a mask does not keep it waiting", driver.taken == 2)


def test_steps_and_budgets():
    with tempfile.TemporaryDirectory() as work:
        steps = Path(work) / "a.steps"
        steps.write_text("# comment\nat 1 2   # where\ntype Hi there\\r\nshot X 0 0 4 4\n",
                         encoding="utf-8")
        read = shots.read_steps(steps)
        expect("steps are read with their line numbers and words",
               read == [(2, "at", ["1", "2"]), (3, "type", "Hi there\r"),
                        (4, "shot", ["X", "0", "0", "4", "4"])])
        budgets = Path(work) / "a.budgets"
        budgets.write_text("X 12\nY 0  # none\n", encoding="utf-8")
        expect("budgets are read per shot", shots.read_budgets(budgets) == {"X": 12, "Y": 0})
        expect("no budgets file is no budgets", shots.read_budgets(Path(work) / "none") == {})


test_bmp()
test_differing()
test_settle()
test_steps_and_budgets()
print("shots_compare: " + ("FAIL" if failures else "PASS"))
sys.exit(1 if failures else 0)
