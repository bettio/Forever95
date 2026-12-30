#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/run_qemu_test.py's prefix mode (--stdout-until), its interleaved
streams (--stdout-interleaved), its allowed faults (--allow-fault) and its
boots (--boots, --expect-boot), its two IDE disks (--drive,
--slave-drive), its sound cards (--sound, --fm), each run's copy of a disk and
the command it saves beside the log, held without QEMU.

A guest of my own, a Python process, prints program lines and then hangs: the
run ends at the first whole line that holds the text, long before its
timeout, and not when that line has only begun, in the same piece of output
as a whole line before it. The program's lines are held
only up to that line, with skips and masks as before; a run that never
printed it fails. With no done marker, the guest's verdict is not looked for.

A parent's line and its child's, in either order around each other, compare
equal when they are in different streams; a stream's own order, and a line's
place against the lines no stream holds, still count. Each allowed fault lets
exactly one USER_EXCEPTION line through, and has to be used. An input script's
wait is a pause between its steps, in milliseconds, and its type is a text's
keys on the US keyboard, one after the other.

A guest that photographs as SHOTS does (--shot-dumps) gets a screendump at
each whole line saying it took a shot, in order and as the line comes, a
line cut in two only once whole, and none for a line that is no shot; a
dump that fails is a failure. An earlier run's dumps go before a run,
another test's stay, and --shot-dumps refuses what needs QMP for itself.

A script may end the guest with a press: the releases after it, a key's or a
button's, then find QEMU gone, or still there and saying that its guest no
longer runs, and that is no failure. A press that does is one, and so is a
release with a press still to come, or one QEMU refuses for another reason.

Booted several times, a guest that counts its boots in a file finds each time
what the boot before it wrote. Each boot is held as a run of its own, with the
markers given its number and the markers rejected, and one that runs out of
time ends the series. A boot given a done text ends when the text comes, and
that is its line for having finished well. A disk boot starts the master
through the BIOS, with no ISO and no kernel of QEMU's.

A run's copy of a disk reads back as its source, whatever an earlier run left
under its name, and only the blocks that hold data are written: the free space
stays holes, so the work directory has to be on a file system that keeps them.

An input script's until waits for its text past what the step before matched,
so the byte that ends the script comes only once the guest has printed it,
twice for two; a guest that ends first is a failure. Every boot's CDs are
read-only drives on the secondary channel, the slave alone beside a booted
ISO, and an empty one is a drive with no disc; a script's cd steps change a
drive's disc over QMP, from --cd-media's folder. Folders and files put on a
disk's copy (--disk-put, --disk-file) need a disk. A slave the run only reads
(--slave-snapshot) is the build's own, opened with QEMU's snapshot=on, and
needs a slave.

The time a guest only waits through is skipped when a test allows it
(--may-skip-idle) and the environment asks for it (FOREVER95_SKIP_IDLE), never
for one of the two alone, and the PC's clock then goes with the guest's time,
whatever date it starts from. A test that measures time has it always
(--guest-time). A kernel is told how many times slower its clocks are to go
(--slow-clock), on either.

  test_run_qemu_test.py TOOLS_DIR WORK_DIR
"""
import argparse
import hashlib
import importlib.util
import io
import json
import os
import shlex
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


GUEST = """
import sys, time
out = sys.stdout
out.write("APP_STDOUT: P|start|00|S|SIZE\\r\\n")
out.write("APP_STDOUT: P|env|bpp=24\\r\\n")
out.flush()
time.sleep(0.3)
out.write("APP_STDOUT: P|shot|crc=0x1234\\r\\nAPP_STDOUT: P|list|00|S|NOT")
out.flush()
time.sleep(0.3)
out.write("IFY\\r\\n")
out.write("APP_STDOUT: P|after|the cut\\r\\n")
out.flush()
time.sleep(60)
"""

# A guest that photographs as SHOTS does: whole shot lines, one cut in two, and lines that
# are no shot (a window's readout, a name too long, a line not the program's).
SHOTS = """
import sys, time
out = sys.stdout
out.write("APP_STDOUT: SHOTSW19|shot|f=V17|file=0|crc=0x7C147F41\\r\\n")
out.write("APP_STDOUT: SHOTSW19|shotz|f=V17|i=0|c=Shell_TrayWnd|crc=0x22A9E0C2\\r\\n")
out.write("APP_STDOUT: SHOTSW19|shot|f=NINECHARS|file=0|crc=0x00000001\\r\\n")
out.write("SHOTSW19|shot|f=V19|file=0|crc=0x00000001\\r\\n")
out.write("APP_STDOUT: SHOTSW19|shot|f=V1")
out.flush()
time.sleep(0.3)
out.write("8|file=0|crc=0x7C147F41\\r\\nAPP_STDOUT: SHOTSW19|done|\\r\\n")
out.flush()
time.sleep(60)
"""

# A guest that counts its boots in the file it is given, and hangs at the third.
BOOTED = """
import sys, time
try:
    with open(sys.argv[1]) as file:
        boots = int(file.read())
except OSError:
    boots = 0
boots += 1
with open(sys.argv[1], "w") as file:
    file.write(str(boots))
print(f"booted {boots} times")
sys.stdout.flush()
if boots == 3:
    time.sleep(60)
print("TEST_RESULT: PASS")
"""


# A guest that has nothing to say after the line that an input script waits for.
LAST_WORD = """
import time
print("ready", flush=True)
time.sleep(0.3)
print("APP_STDOUT: P|last|", flush=True)
time.sleep(60)
"""

# A guest that says when the harness's byte came: before its first prompt, between its
# two, or after both, as an input script that waits for each lets it.
PROMPTED = """
import select, sys, time
out = sys.stdout
def early():
    if select.select([sys.stdin], [], [], 0.3)[0]:
        out.write("early\\n")
        out.flush()
        sys.stdin.readline()
        return True
    return False
out.write("ready\\n")
out.flush()
if not early():
    out.write("prompt\\n")
    out.flush()
    if not early():
        out.write("prompt\\n")
        out.flush()
        sys.stdin.readline()
        out.write("answered\\n")
out.write("TEST_RESULT: PASS\\n")
out.flush()
"""

# A guest that has stopped for good, its machine on, without a hash of its screen. What it
# prints before is no reason to look yet.
STOPPED = """
import time
print("GUI_FRAME_READY: scene=other", flush=True)
time.sleep(0.3)
print("stopped", flush=True)
time.sleep(60)
"""


def main():
    tools, work = sys.argv[1], sys.argv[2]
    harness = load(tools, "run_qemu_test")
    failures = []

    def expect(what, condition):
        if not condition:
            failures.append(what)

    os.makedirs(work, exist_ok=True)
    reference = os.path.join(work, "stdout.txt")
    with open(reference, "w", encoding="latin-1") as file:
        file.write("=P|start|00|S|SIZE\n=P|shot|crc=*\n")

    started = time.monotonic()
    output, timed_out, errors = harness.run_guest([sys.executable, "-c", GUEST], 30,
                                                  until="P|list|00|")
    took = time.monotonic() - started
    expect("the run ends at the line, not at its timeout", not timed_out and took < 10)
    expect("the line that ends it was printed whole", "P|list|00|S|NOTIFY" in output)
    expect("nothing the guest had no time to print", errors == [])

    masks = [(r"(\|crc=)0x[0-9A-F]+", r"\1*")]
    expect("the lines up to it are held",
           harness.check_stdout(output, reference, [r"\|env\|"], masks=masks,
                                until="P|list|00|") == [])
    expect("a line before it that differs is seen",
           harness.check_stdout(output, reference, [], masks=masks, until="P|list|00|") != [])
    expect("without the cut, the lines after it are seen",
           harness.check_stdout(output, reference, [r"\|env\|"], masks=masks) != [])
    expect("a line never printed fails",
           harness.check_stdout(output, reference, [r"\|env\|"], masks=masks,
                                until="P|tree|00|") != [])

    printed = harness.STDOUT_PREFIX + "words of another's"
    for name, line in (("said", "words of another's"), ("unsaid", "words of anothers")):
        with open(os.path.join(work, name + ".txt"), "w", encoding="latin-1") as file:
            file.write("#" + hashlib.sha256(line.encode()).hexdigest() + "\n")
    expect("a line is held by its digest",
           harness.check_stdout(printed, os.path.join(work, "said.txt"), []) == [])
    expect("and another has another",
           harness.check_stdout(printed, os.path.join(work, "unsaid.txt"), []) != [])
    odd = b"\x9c".decode("utf-8", errors="replace")
    expect("so has a byte that is no character",
           harness.check_stdout(harness.STDOUT_PREFIX + odd, os.path.join(work, "said.txt"), []) != [])

    expect("no done marker: the verdict is not looked for",
           harness.evaluate(output, False, [], [], False, None) == [])
    expect("with one, it is",
           harness.evaluate(output, False, [], [], False, harness.PASS_MARKER) != [])

    def program(*lines):
        return "".join(f"APP_STDOUT: {line}\r\n" for line in lines)

    interleaved = os.path.join(work, "interleaved.txt")
    with open(interleaved, "w", encoding="latin-1") as file:
        file.write("=P|spawn|child=1\n=P|child|n=1\n=P|c_start|cb=68\n=P|c_cmd|len=28\n"
                   "=P|reaped|case=one\n")
    streams = [r"\|(child|c_[a-z]+)\|", r"\|spawn\|"]
    child_first = program("P|child|n=1", "P|c_start|cb=68", "P|c_cmd|len=28", "P|spawn|child=1",
                          "P|reaped|case=one")
    expect("a parent's line moved across three of its child's compares equal",
           harness.check_stdout(child_first, interleaved, [], interleaved=streams) == [])
    expect("without the streams that order counts",
           harness.check_stdout(child_first, interleaved, []) != [])
    across = program("P|spawn|child=1", "P|child|n=1", "P|c_start|cb=68", "P|reaped|case=one",
                     "P|c_cmd|len=28")
    expect("a child's line moved across a line no stream holds is seen",
           harness.check_stdout(across, interleaved, [], interleaved=streams) != [])
    swapped = program("P|spawn|child=1", "P|c_start|cb=68", "P|child|n=1", "P|c_cmd|len=28",
                      "P|reaped|case=one")
    expect("a stream's own two lines swapped are seen",
           harness.check_stdout(swapped, interleaved, [], interleaved=streams) != [])
    three = [r"\|a\|", r"\|b\|", r"\|c\|"]
    with open(interleaved, "w", encoding="latin-1") as file:
        file.write("=P|a|1\n=P|b|1\n=P|c|1\n=P|a|2\n")
    expect("three streams",
           harness.check_stdout(program("P|c|1", "P|a|1", "P|b|1", "P|a|2"), interleaved, [],
                                interleaved=three) == [])

    fault = "USER_EXCEPTION: pid=4 tid=5 raised code=80000003\n"
    faulted = fault + "PROCESS_EXIT: pid=4\n" + harness.PASS_MARKER + "\n"
    allowed = ["raised code=80000003"]
    expect("an allowed fault passes",
           harness.evaluate(faulted, False, [], [], False, harness.PASS_MARKER, allowed) == [])
    expect("unallowed, the same fault fails",
           harness.evaluate(faulted, False, [], [], False, harness.PASS_MARKER) != [])
    expect("an allowance that covers another fault fails",
           harness.evaluate(faulted, False, [], [], False, harness.PASS_MARKER,
                            ["vector=0E"]) != [])
    twice = fault + faulted
    expect("a second fault one allowance does not cover fails",
           harness.evaluate(twice, False, [], [], False, harness.PASS_MARKER, allowed) != [])
    expect("two allowances, two faults",
           harness.evaluate(twice, False, [], [], False, harness.PASS_MARKER,
                            allowed + allowed) == [])
    expect("an allowance nothing used fails",
           harness.evaluate(harness.PASS_MARKER + "\n", False, [], [], False,
                            harness.PASS_MARKER, allowed) != [])

    script = os.path.join(work, "wait.script")
    with open(script, "w", encoding="utf-8") as file:
        file.write("tap a\nwait 1500 # for a window\ndown b\n")
    batches = harness.read_input_script(script)
    expect("a wait is a pause of its own between the steps",
           len(batches) == 4 and batches[2] == {"wait": 1.5})
    with open(script, "w", encoding="utf-8") as file:
        file.write("type a:\\  B? # and no Enter\ntap shift 5\n")
    keys = [(event["data"]["key"]["data"], event["data"]["down"])
            for batch in harness.read_input_script(script) for event in batch]
    expect("a text is typed a key at a time, Shift held where a character needs it",
           keys == [("a", True), ("a", False),
                    ("shift", True), ("semicolon", True), ("semicolon", False), ("shift", False),
                    ("backslash", True), ("backslash", False),
                    ("spc", True), ("spc", False), ("spc", True), ("spc", False),
                    ("shift", True), ("b", True), ("b", False), ("shift", False),
                    ("shift", True), ("slash", True), ("slash", False), ("shift", False),
                    ("shift", True), ("5", True), ("5", False), ("shift", False)])
    typed = [harness.typed_keys(chr(code)) for code in range(0x20, 0x7F)]
    expect("each printable character has keys of its own",
           len(set(map(tuple, typed))) == len(typed))
    for bad in ("type", "type \u00e9"):
        with open(script, "w", encoding="utf-8") as file:
            file.write(bad + "\n")
        try:
            harness.read_input_script(script)
            expect("type needs a text there are keys for: " + bad, False)
        except ValueError:
            pass
    with open(script, "w", encoding="utf-8") as file:
        file.write("wait soon\n")
    try:
        harness.read_input_script(script)
        expect("a wait needs milliseconds", False)
    except ValueError:
        pass

    def rel(axis, value):
        return {"type": "rel", "data": {"axis": axis, "value": value}}

    with open(script, "w", encoding="utf-8") as file:
        file.write("counts 3 -127\ncounts -1 0 press left\ncounts 0 2 release right\n")
    expect("counts are one report as it is, with a button's change in it when one is named",
           harness.read_input_script(script) == [
               [rel("x", 3), rel("y", -127)],
               [rel("x", -1), rel("y", 0), harness.button_event("left", True)],
               [rel("x", 0), rel("y", 2), harness.button_event("right", False)]])

    def turn(way, notches):
        return [harness.button_event(way, True)] * notches

    with open(script, "w", encoding="utf-8") as file:
        file.write("wheel 1 -2\ncounts 4 0 wheel 3\ncounts 0 1 press middle wheel -1\n")
    expect("the wheel turns a report a number, away from the hand above 0, or in a report's counts",
           harness.read_input_script(script) == [
               turn("wheel-up", 1), turn("wheel-down", 2),
               [rel("x", 4), rel("y", 0)] + turn("wheel-up", 3),
               [rel("x", 0), rel("y", 1), harness.button_event("middle", True)]
               + turn("wheel-down", 1)])
    expect("and a turn is no release", not harness.only_releases(turn("wheel-up", 1)))

    def goes(reports):
        """Where reports take a pointer that doubles more than two counts on an axis."""
        far = [[count * 2 if abs(count) > 2 else count for count in report] for report in reports]
        return sum(x for x, _ in far), sum(y for _, y in far)

    ways = [harness.move_reports(x, y) for x in range(-1300, 1301) for y in (0, x, -x // 3, 7)]
    ends = [(x, y) for x in range(-1300, 1301) for y in (0, x, -x // 3, 7)]
    expect("a move's reports take the pointer just as many pixels", [goes(way) for way in ways] == ends)
    expect("and each fits one report",
           all(abs(count) <= 127 for way in ways for report in way for count in report))
    with open(script, "w", encoding="utf-8") as file:
        file.write("move -41 20\n")
    expect("an odd pixel is a report of its own, well after the rest",
           harness.read_input_script(script) == [
               [rel("x", -20), rel("y", 10)], {"wait": harness.FEW_COUNTS_APART_SECONDS},
               [rel("x", -1), rel("y", 0)]])
    with open(script, "w", encoding="utf-8") as file:
        file.write("move 600 0\n")
    expect("long reports follow one another", harness.read_input_script(script) == [
        [rel("x", 127), rel("y", 0)], [rel("x", 127), rel("y", 0)], [rel("x", 46), rel("y", 0)]])

    for bad in ("counts 128 0", "counts 0 -128", "counts 1", "counts 1 2 press", "counts 1 2 tap a",
                "counts 1 2 wheel 0", "counts 1 2 wheel 128", "counts 1 2 wheel 1 press left",
                "wheel", "wheel 0", "wheel 128", "wheel 1 up"):
        with open(script, "w", encoding="utf-8") as file:
            file.write(bad + "\n")
        try:
            harness.read_input_script(script)
            expect("counts fit one report, with a button or none, and so does a turn: " + bad, False)
        except ValueError:
            pass

    with open(script, "w", encoding="utf-8") as file:
        file.write("until SETUP: press  ENTER # its prompt\n")
    expect("until keeps its text whole, up to a comment",
           harness.read_input_script(script) == [{"until": b"SETUP: press  ENTER"}])
    with open(script, "w", encoding="utf-8") as file:
        file.write("until\n")
    try:
        harness.read_input_script(script)
        expect("until needs a text", False)
    except ValueError:
        pass

    def prompted(batches):
        return harness.run_guest([sys.executable, "-c", PROMPTED], 30, input_batches=batches,
                                 input_ready="ready")

    output, _, errors = prompted([{"until": b"prompt"}, {"until": b"prompt"}])
    expect("two untils wait for both prompts before the byte",
           "answered" in output and "early" not in output and errors == [])
    output, _, errors = prompted([])
    expect("without them the byte comes at once", "early" in output and "answered" not in output)
    _, _, errors = harness.run_guest([sys.executable, "-c", "print('ready', flush=True)"], 30,
                                     input_batches=[{"until": b"never"}], input_ready="ready")
    expect("a guest that ends before the text is a failure",
           errors == ["input injection failed: the guest ended before it printed never"])
    started = time.monotonic()
    output, timed_out, errors = harness.run_guest(
        [sys.executable, "-c", LAST_WORD], 30, input_batches=[{"until": b"P|last|"}],
        input_ready="ready", until="P|last|")
    expect("a run ends at its last line, though the script has read that",
           not timed_out and time.monotonic() - started < 10 and errors == [] and
           "P|last|" in output)

    taken = []

    def note(name):
        taken.append((name, time.monotonic()))

    _, _, errors = harness.run_guest([sys.executable, "-c", SHOTS], 30, until="SHOTSW19|done|",
                                     shot_dump=note)
    expect("a dump at each whole shot line, in order, none at what is no shot",
           [name for name, _ in taken] == ["V17", "V18"] and errors == [])
    expect("a shot line cut in two is dumped once whole",
           len(taken) == 2 and taken[1][1] - taken[0][1] >= 0.25)

    def broken(name):
        raise OSError("no display")

    _, _, errors = harness.run_guest([sys.executable, "-c", SHOTS], 30, until="SHOTSW19|done|",
                                     shot_dump=broken)
    expect("a dump that fails is a failure",
           errors == ["shot V17: screendump failed: no display",
                      "shot V18: screendump failed: no display"])

    captures = []

    def capture(process, _socket, path, _deadline):
        captures.append(process.poll())
        Path(path).write_bytes(b"P6\n2 1\n255\n" + bytes(6))

    screen = os.path.join(work, "last.ppm")
    taken_by_qmp, harness.take_screendump = harness.take_screendump, capture
    try:
        output, timed_out, errors = harness.run_guest([sys.executable, "-c", STOPPED], 30, screen,
                                                      screendump_at="stopped")
    finally:
        harness.take_screendump = taken_by_qmp
    expect("a capture at a text is taken once, of a guest that still runs, and ends it",
           captures == [None] and errors == [] and not timed_out and "stopped" in output)
    black = hashlib.sha256(bytes(6)).hexdigest()
    expect("it is held to the pinned hash alone",
           harness.check_screendump(output, screen, black, False)[0] == [])
    expect("another picture is seen",
           harness.check_screendump(output, screen, "0" * 64, False)[0] ==
           [harness.GOLDEN_MISMATCH])
    expect("at a ready frame, the guest's own hash has to be there",
           harness.check_screendump(output, screen, black)[0] != [])

    shots = os.path.join(work, "shots")
    os.makedirs(shots, exist_ok=True)
    for name in ("w95t.shotsw19.V17.ppm", "w95t.shotsw19.V18.ppm", "w95t.shotsw1.W13.ppm",
                 "w95t.shotsw19.log"):
        Path(shots, name).write_bytes(b"")
    harness.clear_shots(shots, "w95t.shotsw19")
    expect("an earlier run's dumps go, another test's stay",
           sorted(os.listdir(shots)) == ["w95t.shotsw1.W13.ppm", "w95t.shotsw19.log"])
    expect("a shot's dump is named after the test and the shot",
           harness.shot_path(shots, "w95t.shotsw19", "V17") ==
           Path(shots, "w95t.shotsw19.V17.ppm"))
    refusal = subprocess.run(
        [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--kernel", "k", "--log",
         os.path.join(work, "refused.log"), "--shot-dumps", shots, "--boots", "2", "--drive",
         reference], capture_output=True, text=True)
    expect("--shot-dumps refuses --boots, which needs QMP for itself",
           refusal.returncode == 2 and "--shot-dumps takes no" in refusal.stderr)

    count = os.path.join(work, "boots.txt")

    def boot(times, markers, reject=(), timeout=30, done=None):
        if os.path.exists(count):
            os.unlink(count)
        args = argparse.Namespace(boots=times, timeout=timeout, expect_boot=markers,
                                  reject=list(reject), expect_failure=False,
                                  done_marker=harness.PASS_MARKER, allow_fault=[],
                                  boot_batches={}, boot_done=done or {}, qmp_socket=None)
        return harness.run_boots(args, [sys.executable, "-c", BOOTED, count])

    output, timed_out, found = boot(2, [(1, "booted 1 times"), (2, "booted 2 times")])
    expect("two boots, each finding what the one before wrote", found == [] and not timed_out)
    expect("each boot's output after its own line",
           0 <= output.find("HOST: boot 1\n") < output.find("booted 1 times") <
           output.find("HOST: boot 2\n") < output.find("booted 2 times"))
    _, _, found = boot(2, [(2, "booted 1 times")])
    expect("a marker another boot printed is not this boot's",
           found == ["boot 2: missing expected marker: booted 1 times"])
    _, _, found = boot(2, [], reject=["booted 2 times"])
    expect("a rejected marker is looked for in each boot",
           found == ["boot 2: found rejected marker: booted 2 times"])
    _, _, found = boot(2, [(3, "booted 3 times")])
    expect("a marker for a boot past the last fails",
           found == ["--expect-boot names boot 3, of 2"])
    output, timed_out, found = boot(4, [], timeout=2)
    expect("a boot out of time ends the series",
           timed_out and "HOST: boot 3\n" in output and "HOST: boot 4" not in output and
           "boot 3: HOST_RESULT: TIMEOUT" in found)
    output, timed_out, found = boot(3, [], done={3: "booted 3 times"}, timeout=10)
    expect("a boot ends at its done text, its line for having finished well",
           not timed_out and found == [] and output.endswith("booted 3 times\n"))
    # A single boot that names its own end is held as a series of one: a guest
    # such as Forever95's desktop never stops by itself.
    guest = os.path.join(work, "guest.sh")
    with open(guest, "w", encoding="utf-8") as script:
        script.write("#!/bin/sh\necho 'the desktop is up'\nexec sleep 60\n")
    os.chmod(guest, 0o755)
    started = time.monotonic()
    single = subprocess.run(
        [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--qemu", guest, "--disk-boot",
         "--drive", reference, "--log", os.path.join(work, "single.log"), "--timeout", "30",
         "--boot-done", "1", "the desktop is up"], capture_output=True, text=True)
    expect("one boot ends at its done text, as each of several does",
           single.returncode == 0 and time.monotonic() - started < 20 and
           "the desktop is up" in Path(work, "single.log").read_text())

    # The IDE disks (ADR-194, ADR-195): each drive the copy made for the run, and an
    # ISO booted first whenever a disk is there.
    def command(drive, slave, iso, vga=None):
        args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                                  drive_copy=drive, slave_copy=slave, iso=iso, kernel="k",
                                  append=None, initrd=None, vga=vga)
        return harness.build_command(args)

    both = command("c.img", "d.img", "x.iso")
    expect("the master and the slave, an ISO booted first",
           both[both.index("-drive") + 1] == "file=c.img,format=raw,if=ide,index=0" and
           "file=d.img,format=raw,if=ide,index=1" in both and both.count("-boot") == 1 and
           both[both.index("-boot") + 1] == "d")
    slave_only = command(None, "d.img", "x.iso")
    expect("the slave alone still boots the ISO first",
           "file=d.img,format=raw,if=ide,index=1" in slave_only and
           "index=0" not in " ".join(slave_only) and "-boot" in slave_only)
    expect("a disk with -kernel needs no boot order",
           "-boot" not in command("c.img", "d.img", None))
    # The display card a test names (ADR-403), and QEMU's own when it names none.
    with_card = command(None, None, None, "cirrus")
    expect("the card named", with_card[with_card.index("-vga") + 1] == "cirrus")
    expect("no card unless named", "-vga" not in command(None, None, None))

    # The sound cards (ADR-380, ADR-729): one output for both, which only a tune records.
    def sounding(sound, fm, wav=None, tune=None):
        args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                                  drive_copy=None, slave_copy=None, iso=None, kernel="k",
                                  append=None, initrd=None, vga=None, sound=sound, fm=fm,
                                  sound_wav=wav, sound_tune=tune)
        built = harness.build_command(args)
        return [word for at, word in enumerate(built)
                if at > 0 and built[at - 1] in ("-audiodev", "-device") and "audiodev" in word or
                at > 0 and built[at - 1] == "-audiodev"]

    expect("no sound card and no output unless asked for", sounding(None, False) == [])
    expect("a sound card alone",
           sounding("sb16", False) == ["none,id=sound", "sb16,audiodev=sound"])
    expect("an FM chip alone", sounding(None, True) == ["none,id=sound", "adlib,audiodev=sound"])
    heard = argparse.Namespace(rate=44100)
    expect("both on one output, recorded",
           sounding("sb16", True, "x.wav", heard) == [
               "wav,id=sound,path=x.wav,out.frequency=44100,out.channels=2,out.format=s16",
               "sb16,audiodev=sound", "adlib,audiodev=sound"])

    # The time a guest only waits through (ADR-633).
    def clocked(may_skip_idle, asked, rtc=None, guest_time=False, slow_clock=None, command=False):
        args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=rtc, qmp_socket=None,
                                  drive_copy=None, slave_copy=None, iso=None, kernel="k",
                                  append=None, initrd=None, vga=None,
                                  may_skip_idle=may_skip_idle, guest_time=guest_time,
                                  slow_clock=slow_clock)
        os.environ.pop("FOREVER95_SKIP_IDLE", None)
        if asked:
            os.environ["FOREVER95_SKIP_IDLE"] = "1"
        built = harness.build_command(args)
        os.environ.pop("FOREVER95_SKIP_IDLE", None)
        if command:
            return " ".join(built)
        return (built[built.index("-icount") + 1] if "-icount" in built else None,
                [built[at + 1] for at, word in enumerate(built) if word == "-rtc"])

    date = "2026-11-19T10:04:00"
    expect("idle time is skipped, the PC's clock with it, where a test allows it and it is asked",
           clocked(True, True) == ("shift=0,sleep=off", ["clock=vm"]) and
           clocked(True, True, date) == ("shift=0,sleep=off", [f"base={date},clock=vm"]))
    expect("idle time is kept for a test that does not allow it, and when nobody asks",
           clocked(False, True, date) == (None, [f"base={date}"]) and
           clocked(True, False, date) == (None, [f"base={date}"]) and
           clocked(True, False) == (None, []))
    expect("a test that measures time has the guest's, asked for or not",
           clocked(True, False, None, True) == ("shift=0,sleep=off", ["clock=vm"]) and
           clocked(True, True, None, True) == ("shift=0,sleep=off", ["clock=vm"]))
    slower = "-fw_cfg name=opt/forever95/slow_clock,string=4"
    expect("a slower clock is asked for on the guest's time and on the host's",
           slower in clocked(True, False, None, True, 4, command=True) and
           slower in clocked(False, False, None, False, 4, command=True))
    expect("and not by itself", "slow_clock" not in clocked(True, True, None, True, command=True))

    # A run's disk copy: 4 MiB with two blocks of data and free space at its
    # end, copied over a longer file an earlier run left there.
    disk = Path(work, "disk.img")
    with open(disk, "wb") as writer:
        writer.seek(3 * 4096)
        writer.write(b"\xEB\x3C\x90FOREVER95")
        writer.seek(2 << 20)
        writer.write(b"the last data")
        writer.truncate(4 << 20)
    copy = Path(work, "disk.copy.img")
    copy.write_bytes(b"x" * (8 << 20))
    harness.copy_disk(disk, copy)
    expect("a run's disk copy reads back as its source",
           copy.read_bytes() == disk.read_bytes())
    expect("a run's disk copy writes only the blocks that hold data",
           os.stat(copy).st_blocks * 512 < (1 << 20))

    # The command beside the log, which a shell takes back as it was run; an
    # earlier run's file goes first, so that only this run's can be read.
    run = ["qemu", "-kernel", "k", "-initrd", "a.exe APP.EXE -- x,b.dll B.DLL"]
    Path(work, "saved.qemu").unlink(missing_ok=True)
    saved = harness.save_command(os.path.join(work, "saved.log"), run)
    expect("the command beside the log, as a shell takes it back",
           saved == Path(work, "saved.qemu") and saved.exists() and
           shlex.split(saved.read_text(encoding="utf-8")) == run)

    snapshot_args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                                       drive_copy="c.img", slave_copy="d.img", slave_snapshot=True,
                                       iso=None, kernel="k", append=None, initrd=None,
                                       vga=None)
    expect("a slave the run only reads is the build's own, its writes thrown away",
           "file=d.img,format=raw,if=ide,index=1,snapshot=on" in
           harness.build_command(snapshot_args))
    refusal = subprocess.run(
        [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--kernel", "k", "--log",
         os.path.join(work, "refused.log"), "--slave-snapshot"], capture_output=True, text=True)
    expect("--slave-snapshot needs a slave",
           refusal.returncode == 2 and "--slave-snapshot needs --slave-drive" in refusal.stderr)
    # A slave made outside the build may be a qcow2 image: QEMU reads it in place,
    # through its snapshot alone, and the harness never copies it.
    made = Path(work, "made.qcow2")
    made.write_bytes(b"QFI\xfb" + bytes(508))
    made_args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                                   drive_copy="c.img", slave_copy=str(made), slave_snapshot=True,
                                   iso=None, kernel="k", append=None, initrd=None, vga=None)
    expect("a qcow2 slave is read as one, through the snapshot",
           f"file={made},format=qcow2,if=ide,index=1,snapshot=on" in
           harness.build_command(made_args))
    # A copy an older harness made of it would answer for this one.
    Path(work, "refused.slave.img").unlink(missing_ok=True)
    refusal = subprocess.run(
        [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--kernel", "k", "--log",
         os.path.join(work, "refused.log"), "--slave-drive", str(made)], capture_output=True,
        text=True)
    expect("a qcow2 slave needs --slave-snapshot",
           refusal.returncode == 2 and "is a qcow2 image" in refusal.stderr and
           not Path(work, "refused.slave.img").exists())

    args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                              drive_copy="c.img", slave_copy=None, iso=None, kernel=None,
                              append=None, initrd=None, vga=None, disk_boot=True)
    disk = harness.build_command(args)
    expect("a disk boot starts the master through the BIOS",
           "-boot" in disk and disk[disk.index("-boot") + 1] == "c" and
           "-cdrom" not in disk and "-kernel" not in disk)

    # A disk boot's CDs (ADR-459): read only, on the secondary channel, the disk booted.
    args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                              drive_copy="c.img", slave_copy=None, iso=None, kernel=None,
                              append=None, initrd=None, vga=None, disk_boot=True,
                              cd=["setup.iso", "win95.iso"])
    disk = harness.build_command(args)
    expect("a disk boot's two CDs, read only, the disk booted",
           "file=setup.iso,format=raw,if=ide,index=2,media=cdrom,readonly=on" in disk and
           "file=win95.iso,format=raw,if=ide,index=3,media=cdrom,readonly=on" in disk and
           "-boot" in disk and disk[disk.index("-boot") + 1] == "c" and "-cdrom" not in disk)

    # Every boot's CD drives (ADR-468): a kernel booted direct reads them too, an empty one
    # has no disc, and beside a booted ISO, in the master's drive, a CD is the slave.
    args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                              drive_copy=None, slave_copy=None, iso=None, kernel="k",
                              append=None, initrd=None, vga=None, cd=["data.iso", "empty"])
    direct = harness.build_command(args)
    expect("a kernel booted direct gets its CDs, a disc and an empty drive",
           "-kernel" in direct and
           "file=data.iso,format=raw,if=ide,index=2,media=cdrom,readonly=on" in direct and
           "if=ide,index=3,media=cdrom" in direct)
    args.iso, args.cd = "boot.iso", ["data.iso"]
    booted = harness.build_command(args)
    expect("beside a booted ISO a CD is the slave",
           booted[booted.index("-cdrom") + 1] == "boot.iso" and
           "file=data.iso,format=raw,if=ide,index=3,media=cdrom,readonly=on" in booted)
    for refused in (["--kernel", "k", "--cd", "a.iso", "--cd", "b.iso", "--cd", "c.iso"],
                    ["--iso", "boot.iso", "--cd", "a.iso", "--cd", "b.iso"]):
        refusal = subprocess.run(
            [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--log",
             os.path.join(work, "refused.log")] + refused, capture_output=True, text=True)
        expect("--cd refuses more drives than the channel has: " + " ".join(refused),
               refusal.returncode == 2 and "--cd takes at most" in refusal.stderr)

    # PCI cards (ADR-690): each in a slot of its own from the first free one on, no network
    # behind them, and QEMU's own network card left out so that the slots are theirs.
    args = argparse.Namespace(qemu="qemu", memory=64, cpu=None, rtc=None, qmp_socket=None,
                              drive_copy=None, slave_copy=None, iso=None, kernel="k",
                              append=None, initrd=None, vga=None, pci_card=["rtl8139", "ne2k_pci"])
    cards = harness.build_command(args)
    expect("two PCI cards in the first free slots, and no other",
           cards[cards.index("-nic") + 1] == "none" and
           "rtl8139,addr=3,romfile=" in cards and "ne2k_pci,addr=4,romfile=" in cards)
    args.pci_card = None
    expect("no PCI card asked for, QEMU's machine as it is",
           "-nic" not in harness.build_command(args))

    # A test's network (ADR-693): its card has the first of those slots.
    args.net = "user"
    args.pci_card = ["ne2k_pci"]
    cards = harness.build_command(args)
    expect("a card on QEMU's network, which reaches nothing outside, before the others",
           cards[cards.index("-netdev") + 1].startswith(
               "user,id=net,restrict=on,guestfwd=tcp:10.0.2.100:7-cmd:") and
           cards[cards.index("-netdev") + 1].endswith("/net_service.py") and
           "rtl8139,netdev=net,mac=52:54:00:95:00:01,addr=3,romfile=" in cards and
           "ne2k_pci,addr=4,romfile=" in cards and "-nic" not in cards)
    args.net = "peer"
    args.net_socket = "/s/net.sock"
    cards = harness.build_command(args)
    expect("a card whose network is the peer's socket",
           cards[cards.index("-netdev") + 1] ==
           "stream,id=net,server=off,addr.type=unix,addr.path=/s/net.sock")

    # A script changes a CD drive's disc as a person does: over QMP, from --cd-media's folder.
    cd_script = os.path.join(work, "cd.script")
    with open(cd_script, "w", encoding="utf-8") as file:
        file.write("cd 0 W95TCD1.ISO\ncd 1 eject # the slave emptied\n")
    discs = harness.read_input_script(cd_script, "/media")
    expect("cd steps name a drive and a disc from the media folder, or eject it",
           discs == [{"cd": 0, "disc": "/media/W95TCD1.ISO"}, {"cd": 1, "disc": None}])
    for bad in ("cd 2 X.ISO\n", "cd 0\n"):
        with open(cd_script, "w", encoding="utf-8") as file:
            file.write(bad)
        try:
            harness.read_input_script(cd_script, "/media")
            expect("a cd step needs drive 0 or 1 and a disc: " + bad.strip(), False)
        except ValueError:
            pass
    with open(cd_script, "w", encoding="utf-8") as file:
        file.write("cd 0 W95TCD1.ISO\n")
    try:
        harness.read_input_script(cd_script)
        expect("a disc needs --cd-media", False)
    except ValueError:
        pass
    # And pulls the network's cable out, or puts it back.
    with open(cd_script, "w", encoding="utf-8") as file:
        file.write("link down\nlink up\n")
    cable = harness.read_input_script(cd_script)
    expect("link steps say which way", cable == [{"link": False}, {"link": True}])
    for bad in ("link\n", "link off\n"):
        with open(cd_script, "w", encoding="utf-8") as file:
            file.write(bad)
        try:
            harness.read_input_script(cd_script)
            expect("a link step needs up or down: " + bad.strip(), False)
        except ValueError:
            pass
    asked = []
    sock = os.path.join(work, "cd.qmp")
    Path(sock).unlink(missing_ok=True)
    server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    server.bind(sock)
    server.listen(1)

    def serve():
        connection, _ = server.accept()
        reader = connection.makefile("r", encoding="utf-8")
        connection.sendall(b'{"QMP": {}}\n')
        for line in reader:
            asked.append(json.loads(line))
            connection.sendall(b'{"return": {}}\n')
        connection.close()

    serving = threading.Thread(target=serve)
    serving.start()

    class Guest:
        stdin = io.BytesIO()

    harness.inject_input(Guest, sock, discs + cable, time.monotonic() + 10)
    serving.join(10)
    server.close()
    expect("the steps go to QEMU as a medium changed, a tray emptied, and the link set",
           asked[1:] == [{"execute": "blockdev-change-medium",
                          "arguments": {"device": "ide1-cd0", "filename": "/media/W95TCD1.ISO",
                                        "format": "raw", "read-only-mode": "read-only"}},
                         {"execute": "eject", "arguments": {"device": "ide1-cd1", "force": True}},
                         {"execute": "set_link", "arguments": {"name": "net", "up": False}},
                         {"execute": "set_link", "arguments": {"name": "net", "up": True}}])

    def ends_after(presses, steps, says=None):
        """Whether the script fails with a QEMU that ends once it has taken that many events.

        With @p says, it lives on and refuses every later one in these words.
        """
        with open(cd_script, "w", encoding="utf-8") as file:
            file.write(steps)
        Path(sock).unlink(missing_ok=True)
        ending = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        ending.bind(sock)
        ending.listen(1)

        def take():
            connection, _ = ending.accept()
            reader = connection.makefile("r", encoding="utf-8")
            connection.sendall(b'{"QMP": {}}\n')
            for _ in range(1 + presses):
                reader.readline()
                connection.sendall(b'{"return": {}}\n')
            while says is not None and reader.readline():
                refused = {"error": {"class": "GenericError", "desc": says}}
                connection.sendall((json.dumps(refused) + "\n").encode("utf-8"))
            reader.close()
            connection.close()

        taking = threading.Thread(target=take)
        taking.start()
        try:
            harness.inject_input(Guest, sock, harness.read_input_script(cd_script),
                                 time.monotonic() + 10)
            return False
        except (OSError, RuntimeError, ValueError):
            return True
        finally:
            taking.join(10)
            ending.close()

    expect("the releases a script ends with may find the guest gone",
           not ends_after(2, "tap ctrl c\n") and not ends_after(1, "click left\n"))
    expect("a press may not", ends_after(1, "tap ctrl c\n"))
    expect("nor a release with a press still to come", ends_after(1, "tap a\ntap b\n"))
    stopped = "VM not running"
    expect("the same releases may find the guest stopped, and QEMU still there",
           not ends_after(2, "tap ctrl c\n", stopped) and not ends_after(1, "click left\n", stopped))
    expect("a press may not find it stopped either", ends_after(1, "tap ctrl c\n", stopped))
    expect("nor a release before another press", ends_after(1, "tap a\ntap b\n", stopped))
    expect("a last release QEMU refuses for another reason is a failure",
           ends_after(2, "tap ctrl c\n", "Input handler not found for event type key"))
    refusal = subprocess.run(
        [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--kernel", "k", "--log",
         os.path.join(work, "refused.log"), "--disk-put", "SETUP=F95SETUP"],
        capture_output=True, text=True)
    expect("--disk-put refuses a run with no disk",
           refusal.returncode == 2 and "--disk-put and --disk-file need --drive" in refusal.stderr)
    refusal = subprocess.run(
        [sys.executable, os.path.join(tools, "run_qemu_test.py"), "--kernel", "k", "--log",
         os.path.join(work, "refused.log"), "--disk-file", "WINDOWS\\F95.COM=F95.COM"],
        capture_output=True, text=True)
    expect("and so does --disk-file",
           refusal.returncode == 2 and "--disk-put and --disk-file need --drive" in refusal.stderr)

    for failure in failures:
        print(f"FAIL {failure}")
    print("run_qemu_test: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
