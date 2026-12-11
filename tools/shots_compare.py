#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Replay a program's captured states on a runtime image and compare each with
Windows 95's screenshot of the same state, pixel for pixel; or compare the
shots a probe took here with the ones it took on Windows 95.

  shots_compare.py --iso IMAGE --steps FILE --shots DIR [--shots DIR...]
                   --budgets FILE --out DIR [--qemu PATH] [--rtc WHEN]
                   [--drive DISK] [--timeout SECONDS] [--record]
  shots_compare.py --trace REFERENCE --log LOG --dumps DIR --stem STEM
                   --shots DIR [--shots DIR...] --budgets FILE --out DIR
                   [--until TEXT] [--record]

The image runs the runtime kernel, which prints "RUN: waiting for input" once
the program waits; the steps then drive it through QMP. With --drive, it boots
with a copy of DISK as its IDE disk, made afresh for each run, so that a
program that writes more than the RAM disk keeps (an installer) can run. A step file is one
verb a line, '#' starting a comment:
  at X Y              move the pointer to X,Y on the screen; with no button
                      held it goes to the top left corner first, where the
                      screen's edge stops it, so a packet the guest dropped
                      while busy cannot leave it somewhere else
  settle              wait for the frame to stop changing
  click [right]       press and release a button where the pointer is
  press / release     the left button, for drags
  key Q / down Q / up Q
                      a key by QEMU qcode, tapped, held or let go
  chord M Q           M held around a tap of Q (alt e)
  type TEXT           the rest of the line, letters, digits, spaces, '\\r'
  wait SECONDS        time for something the frame cannot show
  always X0 Y0 X1 Y1  a rectangle left out of every later shot
  mask X0 Y0 X1 Y1    a rectangle left out of the next shot only
  shot ID X0 Y0 X1 Y1 [X0 Y0 X1 Y1...]
                      compare the rectangles (the program's windows in that
                      state) with the screenshot ID.BMP
A rectangle includes its left and top edges and excludes the others. Every
mask line should say why in its comment.

Before a shot the frame is let settle: screendumps every 100 ms until two in a
row are the same outside the masks (up to 5 s). A blinking caret then still
differs between frames, so the best of several frames over 0.6 s is kept: the
reference was taken with the caret shown. A shot passes when it differs in no
more pixels than BUDGETS says ("ID count" lines); with --record the file is
rewritten with this run's counts instead. Each shot leaves OUT/ID.png:
reference, this system and the differing pixels, side by side.

With --trace, nothing is run: SHOTS' trace REFERENCE from Windows 95 names
its shots ("|shot|f=ID|...|crc=" lines, up to the first holding --until's
TEXT), and the harness kept a screendump at each of them here
(DIR/STEM.ID.ppm, run_qemu_test.py's --shot-dumps). Each shot is compared
window by window: a top-level window's part that no window above it covers
in Windows 95's shot ("|shotz|" lines, i=0 the topmost; or a probe's own
windows, "|shotw|" lines in EnumWindows' order), clipped to the
screen; its budget is "ID.i count". Left out of every shot: the clock, and
the pointer's box where the trace last put it and where SHOTS parks it, as
Windows 95's pictures have no pointer. A reference whose rows do not hash
to its shot's CRC (a chained CRC-32 over its BGR rows, top to bottom, as
PROBESH computes it) is stale, and fails; so does a dump in which a window
the pointer does not touch hashes to anything but this run's own CRC for it
in LOG, which would not be the state SHOTS photographed. A missing dump
fails; a missing reference is SHOT_ABSENT. Each dump compared is moved into
OUT, but with --record, so that no later comparison reads it again: a run
that took no dumps leaves none behind to pass for its own.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

# Nothing is written beside the sources when this module is imported from there.
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_qemu_test as harness  # noqa: E402

SCREEN_MIDDLE = (320, 240)
SETTLE_POLL_SECONDS = 0.1
SETTLE_LIMIT_SECONDS = 5.0
CARET_WINDOW_SECONDS = 0.6
STEP_PACING_SECONDS = 0.08
HOME_STEPS = 8
READY_LINE = "RUN: waiting for input"
TYPED = {" ": "spc", "\r": "ret", ",": "comma", ".": "dot", "-": "minus", "=": "equal",
         "+": ("shift", "equal"), "*": ("shift", "8"), "/": "slash"}


def read_bmp(path):
    """Return (width, height, rgb bytes, top row first) of a 24-bit BMP."""
    data = Path(path).read_bytes()
    if data[:2] != b"BM":
        raise ValueError(f"{path} is not a BMP")
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    if bits != 24:
        raise ValueError(f"{path} has {bits} bits a pixel, not 24")
    bottom_up = height > 0
    height = abs(height)
    stride = (width * 3 + 3) & ~3
    rows = []
    for y in range(height):
        source = height - 1 - y if bottom_up else y
        row = data[offset + source * stride:offset + source * stride + width * 3]
        rgb = bytearray(len(row))
        rgb[0::3], rgb[1::3], rgb[2::3] = row[2::3], row[1::3], row[0::3]
        rows.append(bytes(rgb))
    return width, height, b"".join(rows)


class Frame:
    def __init__(self, width, height, pixels):
        self.width, self.height, self.pixels = width, height, pixels

    def pixel(self, x, y):
        at = (y * self.width + x) * 3
        return self.pixels[at:at + 3]


def bounds(areas):
    return (min(a[0] for a in areas), min(a[1] for a in areas),
            max(a[2] for a in areas), max(a[3] for a in areas))


def masked_rows(frame, areas, masks):
    """The areas' bounding rows, every pixel masked or in no area zeroed."""
    x0, y0, x1, y1 = bounds(areas)
    rows = []
    for y in range(y0, y1):
        base = y * frame.width * 3
        row = bytearray((x1 - x0) * 3)
        for ax0, ay0, ax1, ay1 in areas:
            if ay0 <= y < ay1:
                row[(ax0 - x0) * 3:(ax1 - x0) * 3] = frame.pixels[base + ax0 * 3:base + ax1 * 3]
        for mx0, my0, mx1, my1 in masks:
            if my0 <= y < my1:
                left, right = max(mx0, x0), min(mx1, x1)
                if left < right:
                    row[(left - x0) * 3:(right - x0) * 3] = bytes((right - left) * 3)
        rows.append(bytes(row))
    return rows


def differing(reference, ours, areas, masks):
    """The differing pixels of the areas outside the masks, as (x, y) pairs."""
    x0, y0, _, _ = bounds(areas)
    found = []
    for index, (a, b) in enumerate(zip(masked_rows(reference, areas, masks),
                                       masked_rows(ours, areas, masks))):
        if a == b:
            continue
        for column in range(len(a) // 3):
            if a[column * 3:column * 3 + 3] != b[column * 3:column * 3 + 3]:
                found.append((x0 + column, y0 + index))
    return found


def regions(points, reference, ours):
    """Group differing pixels that touch (eight ways) into boxes with their colour pairs."""
    left = set(points)
    boxes = []
    while left:
        seed = left.pop()
        todo = [seed]
        members = [seed]
        while todo:
            x, y = todo.pop()
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    near = (x + dx, y + dy)
                    if near in left:
                        left.remove(near)
                        todo.append(near)
                        members.append(near)
        pairs = {}
        for x, y in members:
            pair = (reference.pixel(x, y).hex().upper(), ours.pixel(x, y).hex().upper())
            pairs[pair] = pairs.get(pair, 0) + 1
        xs = [x for x, _ in members]
        ys = [y for _, y in members]
        top = sorted(pairs.items(), key=lambda item: -item[1])[:2]
        boxes.append((min(xs), min(ys), max(xs) + 1, max(ys) + 1, len(members), top))
    return sorted(boxes, key=lambda box: (box[1], box[0]))


def write_report(path, reference, ours, areas, points):
    """Reference, ours and the differing pixels (red on grey) side by side."""
    x0, y0, x1, y1 = bounds(areas)
    width, height = x1 - x0, y1 - y0
    marked = set(points)
    out = bytearray()
    for y in range(y0, y1):
        a = reference.pixels[(y * reference.width + x0) * 3:(y * reference.width + x1) * 3]
        b = ours.pixels[(y * ours.width + x0) * 3:(y * ours.width + x1) * 3]
        mask = bytearray()
        for x in range(x0, x1):
            mask += b"\xFF\x00\x00" if (x, y) in marked else b"\x60\x60\x60"
        out += a + b"\x00\x00\x00" * 4 + b + b"\x00\x00\x00" * 4 + mask
    harness.write_png(path, width * 3 + 8, height, bytes(out))


def read_steps(path):
    steps = []
    for number, raw in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        text = raw.split("#", 1)[0].rstrip()
        words = text.split()
        if not words:
            continue
        if words[0] == "type":
            steps.append((number, "type", text.split(None, 1)[1].replace("\\r", "\r")))
        else:
            steps.append((number, words[0], words[1:]))
    return steps


def read_budgets(path):
    budgets = {}
    if Path(path).exists():
        for raw in Path(path).read_text(encoding="utf-8").splitlines():
            words = raw.split("#", 1)[0].split()
            if len(words) == 2:
                budgets[words[0]] = int(words[1])
    return budgets


class Driver:
    def __init__(self, qmp, screendump_path):
        self.qmp = qmp
        self.screendump_path = screendump_path
        self.x, self.y = SCREEN_MIDDLE
        self.held = False

    def send(self, events):
        self.qmp.execute("input-send-event", {"events": events})
        time.sleep(STEP_PACING_SECONDS)

    def key(self, qcode, down):
        self.send([harness.key_event(qcode, down)])

    def tap(self, qcode):
        self.key(qcode, True)
        self.key(qcode, False)

    def move_to(self, x, y):
        if not self.held:
            for _ in range(HOME_STEPS):
                self.send([{"type": "rel", "data": {"axis": "x", "value": -100}},
                           {"type": "rel", "data": {"axis": "y", "value": -100}}])
            self.x, self.y = 0, 0
        # PS/2 packets carry 9-bit deltas, so a long way goes in steps.
        while (x, y) != (self.x, self.y):
            dx = max(-100, min(100, x - self.x))
            dy = max(-100, min(100, y - self.y))
            self.send([{"type": "rel", "data": {"axis": "x", "value": dx}},
                       {"type": "rel", "data": {"axis": "y", "value": dy}}])
            self.x += dx
            self.y += dy

    def type_text(self, text):
        for character in text:
            name = TYPED.get(character)
            if isinstance(name, tuple):
                self.key(name[0], True)
                self.tap(name[1])
                self.key(name[0], False)
            elif name is not None:
                self.tap(name)
            elif character.isupper():
                self.key("shift", True)
                self.tap(character.lower())
                self.key("shift", False)
            else:
                self.tap(character)

    def frame(self):
        self.qmp.execute("screendump", {"filename": str(self.screendump_path)})
        return Frame(*harness.read_ppm(self.screendump_path))


def wait_for_pixel(driver, x, y, colour, deadline):
    """Whether the pixel at @p x, @p y shows @p colour (RGB bytes) before @p deadline."""
    while driver.frame().pixel(x, y) != colour:
        if time.monotonic() > deadline:
            return False
        time.sleep(SETTLE_POLL_SECONDS)
    return True


def settled_frames(driver, areas, masks, keep=True):
    """Frames once two in a row agree outside the masks, then the caret's window."""
    previous = driver.frame()
    limit = time.monotonic() + SETTLE_LIMIT_SECONDS
    while time.monotonic() < limit:
        time.sleep(SETTLE_POLL_SECONDS)
        current = driver.frame()
        if masked_rows(current, areas, masks) == masked_rows(previous, areas, masks):
            break
        previous = current
    if not keep:
        return [previous]
    frames = [previous]
    end = time.monotonic() + CARET_WINDOW_SECONDS
    while time.monotonic() < end:
        time.sleep(SETTLE_POLL_SECONDS)
        frames.append(driver.frame())
    return frames


def run(args):
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    budgets = read_budgets(args.budgets)
    steps = read_steps(args.steps)
    # A Unix socket's path is short (108 bytes), so the work directory is not
    # put under OUT, which a build tree's path can make long.
    work = Path(tempfile.mkdtemp(prefix="shots-"))
    qmp_socket = work / "qmp.sock"
    log_path = out / "serial.log"
    module_dir = Path(tempfile.gettempdir()) / "qemu-nomods"
    module_dir.mkdir(exist_ok=True)
    env = dict(os.environ, QEMU_MODULE_DIR=str(module_dir))
    drive = []
    if args.drive:
        disk = work / "c.img"
        subprocess.run(["cp", "--sparse=always", args.drive, str(disk)], check=True)
        drive = ["-drive", f"file={disk},format=raw,if=ide,index=0", "-boot", "d"]
    process = subprocess.Popen(
        [args.qemu, "-cdrom", args.iso, "-m", "64", "-display", "none", "-audio", "none",
         "-serial", f"file:{log_path}", "-no-reboot", "-qmp", f"unix:{qmp_socket},server,nowait"]
        + drive + (["-rtc", f"base={args.rtc}"] if args.rtc else []), env=env)
    deadline = time.monotonic() + args.timeout
    results = []
    failed = False
    try:
        while READY_LINE not in (log_path.read_text(errors="replace") if log_path.exists() else ""):
            if time.monotonic() > deadline or process.poll() is not None:
                print(f"SHOTS_ERROR: no '{READY_LINE}'")
                return 1
            time.sleep(0.1)
        qmp = harness.Qmp(str(qmp_socket), deadline)
        driver = Driver(qmp, work / "frame.ppm")
        always, masks = [], []
        settled_frames(driver, [(0, 0, 640, 480)], always, keep=False)
        for number, verb, words in steps:
            if time.monotonic() > deadline:
                print(f"SHOTS_ERROR: timed out at line {number}")
                return 1
            if verb == "at":
                driver.move_to(int(words[0]), int(words[1]))
            elif verb == "click":
                button = words[0] if words else "left"
                driver.send([harness.button_event(button, True)])
                driver.send([harness.button_event(button, False)])
            elif verb in ("press", "release"):
                driver.send([harness.button_event("left", verb == "press")])
                driver.held = verb == "press"
            elif verb == "settle":
                settled_frames(driver, [(0, 0, 640, 480)], always, keep=False)
            elif verb == "key":
                driver.tap(words[0])
            elif verb in ("down", "up"):
                driver.key(words[0], verb == "down")
            elif verb == "chord":
                driver.key(words[0], True)
                driver.tap(words[1])
                driver.key(words[0], False)
            elif verb == "type":
                driver.type_text(words)
            elif verb == "wait":
                time.sleep(float(words[0]))
            elif verb == "until":
                if not wait_for_pixel(driver, int(words[0]), int(words[1]),
                                      bytes.fromhex(words[2]), deadline):
                    print(f"SHOTS_ERROR: line {number}: {words[0]},{words[1]} never {words[2]}")
                    return 1
            elif verb in ("always", "mask"):
                (always if verb == "always" else masks).append(tuple(int(w) for w in words))
            elif verb == "shot":
                ident = words[0]
                numbers = [int(w) for w in words[1:]]
                if not numbers or len(numbers) % 4 != 0:
                    print(f"SHOTS_ERROR: {args.steps}:{number}: a shot needs rectangles")
                    return 1
                areas = [tuple(numbers[i:i + 4]) for i in range(0, len(numbers), 4)]
                all_masks = always + masks
                masks = []
                reference_path = next((Path(d) / f"{ident}.BMP" for d in args.shots
                                       if (Path(d) / f"{ident}.BMP").exists()), None)
                if reference_path is None:
                    print(f"SHOT_ABSENT: {ident}")
                    continue
                reference = Frame(*read_bmp(reference_path))
                best = None
                for candidate in settled_frames(driver, areas, all_masks):
                    points = differing(reference, candidate, areas, all_masks)
                    if best is None or len(points) < len(best[1]):
                        best = (candidate, points)
                ours, points = best
                write_report(out / f"{ident}.png", reference, ours, areas, points)
                budget = budgets.get(ident)
                verdict = "PASS" if budget is not None and len(points) <= budget else "FAIL"
                if args.record:
                    verdict = "RECORDED"
                elif budget is not None and len(points) < budget:
                    print(f"SHOT_BETTER: {ident} {len(points)} < {budget}")
                print(f"SHOT: {ident} {verdict} differ={len(points)} budget={budget}")
                for box in regions(points, reference, ours):
                    pairs = " ".join(f"{a}>{b}x{n}" for (a, b), n in box[5])
                    print(f"  region {box[0]},{box[1]},{box[2]},{box[3]} px={box[4]} {pairs}")
                results.append((ident, len(points)))
                failed |= verdict == "FAIL"
            else:
                print(f"SHOTS_ERROR: {args.steps}:{number}: cannot read '{verb}'")
                return 1
        qmp.close()
    finally:
        process.terminate()
        process.wait()
        shutil.rmtree(work, ignore_errors=True)
    if args.record:
        Path(args.budgets).write_text("".join(f"{i} {n}\n" for i, n in results), encoding="utf-8")
    print("SHOTS: " + ("FAIL" if failed else "PASS"))
    return 1 if failed else 0


# ---- a probe's own shots (ADR-234) --------------------------------------------------------

SHOT_LINE = re.compile(r"\|shot\|f=([A-Za-z0-9]{1,8})\|file=[^|]*\|crc=0x([0-9A-Fa-f]{8})$")
TOP_LINE = re.compile(r"\|shotz\|f=([A-Za-z0-9]{1,8})\|i=(\d+)\|c=([^|]*)\|p=[^|]*\|"
                      r"r=(-?\d+),(-?\d+),(-?\d+),(-?\d+)\|crc=(0x[0-9A-Fa-f]{8}|off)$")
# A probe's own windows (probe_shot), in EnumWindows' order: the topmost first.
WINDOW_LINE = re.compile(r"\|shotw\|f=([A-Za-z0-9]{1,8})\|c=([^|]*)\|"
                         r"r=(-?\d+),(-?\d+),(-?\d+),(-?\d+)\|crc=(0x[0-9A-Fa-f]{8}|off)$")
CLOCK_LINE = re.compile(r"\|shotc\|f=([A-Za-z0-9]{1,8})\|.*\|c=TrayClockWClass\|.*"
                        r"\|r=(-?\d+),(-?\d+),(-?\d+),(-?\d+)\|")
AT_LINE = re.compile(r"\|at\|want=-?\d+,-?\d+\|got=(-?\d+),(-?\d+)$")
SCREEN = (0, 0, 640, 480)
# Where SHOTS parks the pointer in Explorer's session, and how far a pointer
# drawn from its hot spot reaches.
PARK = (639, 240)
POINTER_REACH = 32


class Shot:
    def __init__(self, name, crc, pointer):
        self.name, self.crc, self.pointer = name, crc, pointer
        self.tops = []
        self.clock = None


def read_trace(path, until=None):
    """A SHOTS trace's shots, in order, with their windows, clock and last pointer place."""
    shots = {}
    pointer = None
    for raw in Path(path).read_text(encoding="latin-1").splitlines():
        line = raw.rstrip()
        if until is not None and until in line:
            break
        found = AT_LINE.search(line)
        if found:
            pointer = (int(found[1]), int(found[2]))
            continue
        found = SHOT_LINE.search(line)
        if found:
            shots[found[1]] = Shot(found[1], int(found[2], 16), pointer)
            continue
        found = TOP_LINE.search(line)
        if found and found[1] in shots:
            crc = None if found[8] == "off" else int(found[8], 16)
            shots[found[1]].tops.append((int(found[2]), found[3],
                                         tuple(int(v) for v in found.group(4, 5, 6, 7)), crc))
            continue
        found = WINDOW_LINE.search(line)
        if found and found[1] in shots:
            crc = None if found[7] == "off" else int(found[7], 16)
            tops = shots[found[1]].tops
            tops.append((len(tops), found[2], tuple(int(v) for v in found.group(3, 4, 5, 6)), crc))
            continue
        found = CLOCK_LINE.search(line)
        if found and found[1] in shots:
            shots[found[1]].clock = tuple(int(v) for v in found.group(2, 3, 4, 5))
    return list(shots.values())


def clipped(rect, to=SCREEN):
    left, top = max(rect[0], to[0]), max(rect[1], to[1])
    right, bottom = min(rect[2], to[2]), min(rect[3], to[3])
    return (left, top, right, bottom) if left < right and top < bottom else None


def without(rect, cut):
    """The parts of @p rect outside @p cut, as at most four rectangles."""
    inside = clipped(cut, rect)
    if inside is None:
        return [rect]
    left, top, right, bottom = rect
    parts = [(left, top, right, inside[1]), (left, inside[3], right, bottom),
             (left, inside[1], inside[0], inside[3]), (inside[2], inside[1], right, inside[3])]
    return [part for part in parts if part[0] < part[2] and part[1] < part[3]]


def visible_parts(tops):
    """Each window's (index, class, parts no window above it covers), topmost first."""
    seen = []
    above = []
    for index, name, rect, _ in sorted(tops):
        parts = [part for part in [clipped(rect)] if part is not None]
        for cover in above:
            parts = [piece for part in parts for piece in without(part, cover)]
        seen.append((index, name, parts))
        above.append(rect)
    return seen


def rect_crc(frame, rect):
    """PROBESH's CRC of a rectangle: CRC-32 chained over its BGR rows, top to bottom."""
    crc = 0
    for y in range(rect[1], rect[3]):
        row = frame.pixels[(y * frame.width + rect[0]) * 3:(y * frame.width + rect[2]) * 3]
        bgr = bytearray(len(row))
        bgr[0::3], bgr[1::3], bgr[2::3] = row[2::3], row[1::3], row[0::3]
        crc = zlib.crc32(bytes(bgr), crc)
    return crc


def pointer_boxes(shot):
    places = [PARK] + ([shot.pointer] if shot.pointer is not None else [])
    return [(x - 1, y - 1, x + POINTER_REACH + 1, y + POINTER_REACH + 1) for x, y in places]


def compare_trace(args):
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    budgets = read_budgets(args.budgets)
    ours_by_name = {shot.name: shot for shot in read_trace(args.log)}
    recorded = []
    failed = False
    for shot in read_trace(args.trace, args.until):
        reference_path = next((Path(d) / f"{shot.name}.BMP" for d in args.shots
                               if (Path(d) / f"{shot.name}.BMP").exists()), None)
        if reference_path is None:
            print(f"SHOT_ABSENT: {shot.name}")
            continue
        reference = Frame(*read_bmp(reference_path))
        if rect_crc(reference, SCREEN) != shot.crc:
            print(f"SHOT_STALE: {shot.name}: {reference_path} is not the shot of the trace")
            failed = True
            continue
        dump = Path(args.dumps) / f"{args.stem}.{shot.name}.ppm"
        if not dump.exists():
            print(f"SHOT_MISSING: {shot.name}: no {dump}")
            failed = True
            continue
        ours = Frame(*harness.read_ppm(dump))
        boxes = pointer_boxes(shot)
        here = ours_by_name.get(shot.name)
        for index, name, rect, crc in (here.tops if here is not None else []):
            part = clipped(rect)
            if part is None or crc is None or any(clipped(box, part) for box in boxes):
                continue
            if rect_crc(ours, part) != crc:
                print(f"SHOT_UNSTABLE: {shot.name}: window {index} {name} changed after its shot")
                failed = True
        masks = boxes + ([shot.clock] if shot.clock is not None else [])
        every = []
        all_parts = []
        for index, name, parts in visible_parts(shot.tops):
            if not parts:
                continue
            points = differing(reference, ours, parts, masks)
            every += points
            all_parts += parts
            key = f"{shot.name}.{index}"
            budget = budgets.get(key)
            verdict = "PASS" if budget is not None and len(points) <= budget else "FAIL"
            if args.record:
                verdict = "RECORDED"
            elif budget is not None and len(points) < budget:
                print(f"SHOT_BETTER: {key} {len(points)} < {budget}")
            print(f"SHOT: {key} {name} {verdict} differ={len(points)} budget={budget}")
            for box in regions(points, reference, ours):
                pairs = " ".join(f"{a}>{b}x{n}" for (a, b), n in box[5])
                print(f"  region {box[0]},{box[1]},{box[2]},{box[3]} px={box[4]} {pairs}")
            recorded.append((key, len(points), name))
            failed |= verdict == "FAIL"
        if all_parts:
            write_report(out / f"{shot.name}.png", reference, ours, all_parts, every)
        if not args.record:
            dump.replace(out / f"{shot.name}.ppm")
    if args.record:
        Path(args.budgets).write_text("".join(f"{key} {count}  # {name}\n"
                                              for key, count, name in recorded),
                                      encoding="utf-8")
    print("SHOTS: " + ("FAIL" if failed else "PASS"))
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--qemu", default="qemu-system-i386")
    parser.add_argument("--iso")
    parser.add_argument("--steps")
    parser.add_argument("--trace")
    parser.add_argument("--log")
    parser.add_argument("--dumps")
    parser.add_argument("--stem")
    parser.add_argument("--until")
    parser.add_argument("--shots", action="append", required=True)
    parser.add_argument("--budgets", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--rtc")
    parser.add_argument("--drive")
    parser.add_argument("--timeout", type=float, default=180.0)
    parser.add_argument("--record", action="store_true")
    args = parser.parse_args()
    if args.trace is not None:
        if args.log is None or args.dumps is None or args.stem is None:
            parser.error("--trace takes --log, --dumps and --stem")
        return compare_trace(args)
    if args.iso is None or args.steps is None:
        parser.error("--iso and --steps are needed without --trace")
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
