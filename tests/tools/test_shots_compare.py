#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The screenshot comparison, without QEMU and without Windows 95's pictures.

Writes BMPs of my own, bottom-up and top-down, and reads them back; compares
frames that differ in known pixels inside and outside the shot's areas and
masks; groups the differences into regions with their colour pairs; and lets
a fake driver whose frames change a set number of times settle, then keeps the
frames a blinking caret needs, and wait for a pixel's colour. Then a probe's own shots: a trace, a picture
and a dump of my own, with differences put under windows that overlap, under
the clock and the pointer, and past the screen's edge; the windows' parts,
the CRCs (against a CRC-32 computed bit by bit here), the budgets recorded
and held, a dump taken away once compared, and a stale picture, a changed
window and a missing dump refused.

  test_shots_compare.py TOOLS_DIR
"""
import struct
import subprocess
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


class FakePointer:
    """QEMU's end of Driver.move_to: a pointer on a 640x480 screen that doubles over 2 counts."""

    def __init__(self):
        self.at = [320, 240]

    def execute(self, command, arguments):
        assert command == "input-send-event"
        for event in arguments["events"]:
            axis = "xy".index(event["data"]["axis"])
            count = event["data"]["value"]
            assert abs(count) <= 127
            place = self.at[axis] + (count * 2 if abs(count) > 2 else count)
            self.at[axis] = max(0, min((640, 480)[axis] - 1, place))


def test_move_to():
    shots.STEP_PACING_SECONDS = 0
    pointer = FakePointer()
    driver = shots.Driver(pointer, None)
    for place in ((5, 7), (639, 479), (103, 300), (0, 0), (320, 241)):
        driver.move_to(*place)
        expect(f"the pointer goes to {place}", tuple(pointer.at) == place)
    driver.held = True
    driver.move_to(20, 30)
    expect("with a button held it goes there straight", pointer.at == [20, 30])


def test_wait_for_pixel():
    shots.SETTLE_POLL_SECONDS = 0.001
    driver = FakeDriver(2)
    expect("a pixel is waited for until it shows its colour",
           shots.wait_for_pixel(driver, 0, 0, bytes((3, 0, 0)), shots.time.monotonic() + 5)
           and driver.taken == 3)
    driver = FakeDriver(2)
    expect("a colour that never shows ends the wait at the deadline",
           not shots.wait_for_pixel(driver, 0, 0, bytes((9, 0, 0)),
                                    shots.time.monotonic() + 0.05))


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


def crc32_bits(crc, data):
    crc ^= 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xEDB88320 if crc & 1 else crc >> 1
    return crc ^ 0xFFFFFFFF


def screen_crc(pixels, rect):
    """PROBESH's CRC of @p rect of 640-wide RGB rows: their BGR bytes, top to bottom."""
    crc = 0
    for y in range(rect[1], rect[3]):
        row = pixels[(y * 640 + rect[0]) * 3:(y * 640 + rect[2]) * 3]
        crc = crc32_bits(crc, b"".join(bytes(reversed(row[i:i + 3]))
                                       for i in range(0, len(row), 3)))
    return crc


def screen(changes=()):
    pixels = bytearray(b"\x00\x80\x80" * 640 * 480)
    for left, top, right, bottom, colour in [(100, 100, 200, 200, b"\xFF\xFF\xFF"),
                                             (150, 150, 640, 300, b"\xC0\xC0\xC0")]:
        for y in range(top, bottom):
            pixels[(y * 640 + left) * 3:(y * 640 + right) * 3] = colour * (right - left)
    for x, y in changes:
        pixels[(y * 640 + x) * 3:(y * 640 + x) * 3 + 3] = b"\x12\x34\x56"
    return bytes(pixels)


def test_parts():
    seen = shots.visible_parts([(1, "B", (5, 5, 15, 15), None), (0, "A", (0, 0, 10, 10), None),
                                (2, "C", (-5, 470, 700, 490), None)])
    area = {name: sum((p[2] - p[0]) * (p[3] - p[1]) for p in parts) for _, name, parts in seen}
    expect("a window's part is what the windows above leave of it, on the screen",
           area == {"A": 100, "B": 75, "C": 640 * 10} and [n for _, n, _ in seen] == ["A", "B", "C"])


def test_probe_windows():
    # A probe's own shot (probe_shot) lists its windows as EnumWindows gives
    # them, the topmost first, each its place and its checksum or "off".
    with tempfile.TemporaryDirectory() as work:
        trace = Path(work) / "probe.txt"
        trace.write_text("Q85RISK|shot|f=BF01|file=1|crc=0x0000000A\n"
                         "Q85RISK|shotw|f=BF01|c=#32770|r=273,145,597,476|crc=0x0000000B\n"
                         "Q85RISK|shotw|f=BF01|c=W95T_Q85O|r=-20,150,440,270|crc=off\n"
                         "Q85RISK|shotw|f=BF09|c=Gone|r=0,0,1,1|crc=0x00000001\n",
                         encoding="latin-1")
        read = shots.read_trace(trace)
        expect("a probe's windows are its shot's, the topmost first",
               len(read) == 1 and read[0].name == "BF01" and read[0].tops == [
                   (0, "#32770", (273, 145, 597, 476), 0x0B),
                   (1, "W95T_Q85O", (-20, 150, 440, 270), None)])


def test_trace():
    # Window 0's differences, three alone and five where window 1 is below it;
    # window 1's ten, its part past the screen's edge left out; the desktop's
    # seven; and differences under the clock, where the pointer was put and
    # where it is parked, which no window counts.
    counted = [(110, 110), (111, 110), (112, 110)] + [(160 + i, 160) for i in range(5)] + \
        [(250 + i, 250) for i in range(10)] + [(10 + i, 10) for i in range(7)]
    left_out = [(600, 470), (55, 65), (639, 250)]
    reference = screen()
    ours = screen(counted + left_out)
    with tempfile.TemporaryDirectory() as work:
        work = Path(work)
        (work / "shots").mkdir()
        (work / "dumps").mkdir()
        rows = [reference[y * 1920:(y + 1) * 1920] for y in range(480)]
        bgr = b"".join(b"".join(bytes(reversed(r[i:i + 3])) for i in range(0, 1920, 3))
                       for r in reversed(rows))
        (work / "shots" / "S1.BMP").write_bytes(
            struct.pack("<2sIHHI", b"BM", 54 + len(bgr), 0, 0, 54) +
            struct.pack("<IiiHHIIiiII", 40, 640, 480, 1, 24, 0, len(bgr), 0, 0, 0, 0) + bgr)
        dump = work / "dumps" / "w95t.x.S1.ppm"
        dumped = b"P6\n640 480\n255\n" + ours
        dump.write_bytes(dumped)
        tops = [("TopWnd", (100, 100, 200, 200)), ("#32768", (150, 150, 700, 300)),
                ("Progman", (0, 0, 640, 480))]

        def trace(crc, our_crcs=None):
            lines = ["SHOTSX|at|want=50,60|got=50,60", "SHOTSX|shot|f=S1|file=1|crc=0x%08X" % crc]
            for index, (name, rect) in enumerate(tops):
                value = our_crcs[index] if our_crcs else 0
                lines.append("SHOTSX|shotz|f=S1|i=%d|c=%s|p=e|r=%d,%d,%d,%d|crc=0x%08X"
                             % ((index, name) + rect + (value,)))
            lines.append("SHOTSX|shotc|f=S1|t=0|i=2|c=TrayClockWClass|id=303|r=577,458,638,478|v=1")
            lines += ["SHOTSX|shot|f=S2|file=1|crc=0x00000000", "SHOTSX|cut here",
                      "SHOTSX|shot|f=S3|file=1|crc=0x00000000"]
            return "\n".join(lines) + "\n"

        right = trace(screen_crc(reference, (0, 0, 640, 480)))
        clipped = [(100, 100, 200, 200), (150, 150, 640, 300), (0, 0, 640, 480)]
        mine = "".join("APP_STDOUT: " + line + "\n" for line in
                       trace(0, [screen_crc(ours, rect) for rect in clipped]).splitlines())
        (work / "ref.txt").write_text(right, encoding="latin-1")
        (work / "serial.log").write_text(mine, encoding="latin-1")
        budgets = work / "x.budgets"

        def compare(*extra, reference_trace="ref.txt", log="serial.log", fresh=True):
            if fresh:
                dump.write_bytes(dumped)
            done = subprocess.run(
                [sys.executable, "-I", str(Path(sys.argv[1]) / "shots_compare.py"),
                 "--trace", str(work / reference_trace), "--log", str(work / log),
                 "--dumps", str(work / "dumps"), "--stem", "w95t.x",
                 "--shots", str(work / "shots"), "--budgets", str(budgets),
                 "--out", str(work / "out"), "--until", "|cut here"] + list(extra),
                capture_output=True, text=True)
            return done.returncode, done.stdout

        code, out = compare("--record")
        expect("recording passes and says S2 has no picture",
               code == 0 and "SHOT_ABSENT: S2" in out and "S3" not in out)
        expect("each window counts its own part's differences, none masked",
               shots.read_budgets(budgets) == {"S1.0": 8, "S1.1": 10, "S1.2": 7})
        expect("a report is drawn", (work / "out" / "S1.png").exists())
        code, out = compare()
        expect("the recorded budgets hold", code == 0 and "SHOT: S1.1 #32768 PASS" in out)
        expect("a dump compared is taken into the report's place",
               not dump.exists() and (work / "out" / "S1.ppm").exists())
        code, out = compare(fresh=False)
        expect("a dump compared once is not compared again", code == 1 and "SHOT_MISSING: S1" in out)
        budgets.write_text("S1.0 8\nS1.1 9\nS1.2 7\n", encoding="utf-8")
        code, out = compare()
        expect("a window past its budget fails", code == 1 and "SHOT: S1.1 #32768 FAIL" in out)
        budgets.write_text("S1.0 8\nS1.1 10\nS1.2 7\n", encoding="utf-8")
        (work / "stale.txt").write_text(trace(screen_crc(reference, (0, 0, 640, 480)) ^ 1),
                                        encoding="latin-1")
        code, out = compare(reference_trace="stale.txt")
        expect("a picture that is not the trace's fails", code == 1 and "SHOT_STALE: S1" in out)
        (work / "moved.log").write_text(mine.replace(
            "c=TopWnd|p=e|r=100,100,200,200|crc=0x%08X" % screen_crc(ours, clipped[0]),
            "c=TopWnd|p=e|r=100,100,200,200|crc=0x%08X" % (screen_crc(ours, clipped[0]) ^ 1)),
            encoding="latin-1")
        code, out = compare(log="moved.log")
        expect("a window that changed after its shot fails",
               code == 1 and "SHOT_UNSTABLE: S1: window 0 TopWnd" in out)
        dump.unlink(missing_ok=True)
        code, out = compare(fresh=False)
        expect("a missing dump fails", code == 1 and "SHOT_MISSING: S1" in out)


test_bmp()
test_differing()
test_settle()
test_move_to()
test_wait_for_pixel()
test_steps_and_budgets()
test_parts()
test_probe_windows()
test_trace()
print("shots_compare: " + ("FAIL" if failures else "PASS"))
sys.exit(1 if failures else 0)
