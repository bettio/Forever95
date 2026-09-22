#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Boot a Forever95 image under QEMU and turn its serial log into a test verdict.

The serial log is authoritative. QEMU's own exit status cannot be a plain 0
because isa-debug-exit reports ``(value << 1) | 1``, so this wrapper converts
the guest's behaviour into a conventional status for CTest.
"""

import argparse
import hashlib
import json
import os
import re
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib
from pathlib import Path

PASS_MARKER = "TEST_RESULT: PASS"
FAIL_MARKER = "TEST_RESULT: FAIL"
PANIC_MARKER = "PANIC:"
EXCEPTION_MARKER = "CPU_EXCEPTION:"
USER_EXCEPTION_MARKER = "USER_EXCEPTION:"

# The guest's frame protocol (ADR-070): it reports the hash of what it drew,
# says the frame is ready, and waits for one byte on its serial line.
FRAME_READY_MARKER = "GUI_FRAME_READY:"
FRAME_HASH_LINE = re.compile(r"GUI_FRAME_HASH: scene=(\S+) fmt=rgb24 w=(\d+) h=(\d+) sha256=([0-9a-f]{64})")
FRAME_READY_LINE = re.compile(r"GUI_FRAME_READY: scene=(\S+)")
GOLDEN_MISMATCH = "screendump does not match the golden hash"


def build_command(args):
    command = [
        args.qemu,
        "-m", str(args.memory),
        "-display", "none",
        "-monitor", "none",
        "-serial", "stdio",
        "-no-reboot",
        "-device", "isa-debug-exit,iobase=0xf4,iosize=0x04",
    ]

    if args.cpu:
        command += ["-cpu", args.cpu]

    # -no-shutdown is deliberately absent. It suppresses the exit that
    # isa-debug-exit performs, so every test would run to its timeout instead
    # of terminating when the guest asks to.

    if args.qmp_socket:
        command += ["-qmp", f"unix:{args.qmp_socket},server=on,wait=off"]

    if args.iso:
        command += ["-cdrom", args.iso]
    else:
        command += ["-kernel", args.kernel]
        if args.append:
            command += ["-append", args.append]
        if args.initrd:
            command += ["-initrd", args.initrd]

    return command


class Qmp:
    """Just enough of the QEMU Machine Protocol to take a screenshot."""

    def __init__(self, path, deadline):
        while True:
            try:
                self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                self.socket.connect(path)
                break
            except OSError:
                self.socket.close()
                if time.monotonic() > deadline:
                    raise
                time.sleep(0.05)
        self.socket.settimeout(max(deadline - time.monotonic(), 0.1))
        self.reader = self.socket.makefile("r", encoding="utf-8")
        self.reply()
        self.execute("qmp_capabilities")

    def reply(self):
        while True:
            message = json.loads(self.reader.readline())
            if "event" not in message:
                return message

    def execute(self, command, arguments=None):
        request = {"execute": command}
        if arguments:
            request["arguments"] = arguments
        self.socket.sendall((json.dumps(request) + "\n").encode("utf-8"))
        reply = self.reply()
        if "error" in reply:
            raise RuntimeError(f"{command}: {reply['error']}")
        return reply

    def close(self):
        self.reader.close()
        self.socket.close()


def take_screendump(process, qmp_socket, path, deadline):
    """Capture the display once the guest says its frame is ready, then let it go on."""
    qmp = Qmp(qmp_socket, deadline)
    try:
        qmp.execute("screendump", {"filename": str(path)})
    finally:
        qmp.close()
    process.stdin.write(b"\n")
    process.stdin.flush()


def run_guest(command, timeout, screendump=None, qmp_socket=None):
    """Return (output, timed_out, screendump_error).

    Output is drained on a helper thread so that a guest which never terminates
    still leaves behind everything it managed to print before being killed.
    """
    deadline = time.monotonic() + timeout
    process = subprocess.Popen(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        stdin=subprocess.PIPE if screendump else subprocess.DEVNULL,
    )

    chunks = []
    screendump_errors = []

    def drain():
        captured = False
        for chunk in iter(lambda: process.stdout.read1(4096), b""):
            chunks.append(chunk)
            if screendump and not captured and FRAME_READY_MARKER.encode() in b"".join(chunks):
                captured = True
                try:
                    take_screendump(process, qmp_socket, screendump, deadline)
                except (OSError, RuntimeError, ValueError) as error:
                    screendump_errors.append(f"screendump failed: {error}")

    reader = threading.Thread(target=drain, daemon=True)
    reader.start()

    timed_out = False
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        timed_out = True
        process.kill()
        process.wait()

    reader.join(timeout=5)
    process.stdout.close()
    if process.stdin:
        process.stdin.close()

    output = b"".join(chunks).decode("utf-8", errors="replace")
    return output, timed_out, screendump_errors


def read_ppm(path):
    """Return (width, height, rgb bytes) of a binary PPM with 8-bit channels."""
    data = Path(path).read_bytes()
    fields = []
    position = 0
    while len(fields) < 4:
        while data[position:position + 1].isspace():
            position += 1
        if data[position:position + 1] == b"#":
            position = data.index(b"\n", position)
            continue
        end = position
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[position:end])
        position = end
    if fields[0] != b"P6" or fields[3] != b"255":
        raise ValueError(f"{path} is not an 8-bit binary PPM")
    width, height = int(fields[1]), int(fields[2])
    pixels = data[position + 1:position + 1 + width * height * 3]
    if len(pixels) != width * height * 3:
        raise ValueError(f"{path} is truncated")
    return width, height, pixels


def write_png(path, width, height, pixels):
    """Write the frame as a PNG, which anything can show, next to the PPM."""
    rows = b"".join(b"\x00" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF))

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                          chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def check_screendump(output, path, golden):
    """Return (failures, summary line) for the captured frame."""
    failures = []
    # A boot may hash several scenes; the capture is of the one it held.
    ready = FRAME_READY_LINE.search(output)
    reported = None
    for line in FRAME_HASH_LINE.finditer(output):
        if ready is None or line.group(1) == ready.group(1):
            reported = line
            break
    if not reported:
        return ["no GUI_FRAME_HASH line to compare the screendump with"], None
    if not Path(path).exists():
        return ["no screendump was taken"], None

    width, height, pixels = read_ppm(path)
    write_png(Path(path).with_suffix(".png"), width, height, pixels)
    actual = hashlib.sha256(pixels).hexdigest()
    summary = f"SCREENDUMP: w={width} h={height} sha256={actual}"

    if (width, height) != (int(reported.group(2)), int(reported.group(3))):
        failures.append(f"screendump is {width}x{height}, the guest drew "
                        f"{reported.group(2)}x{reported.group(3)}")
    if actual != reported.group(4):
        failures.append("screendump does not match the guest's frame hash")
    if actual != golden:
        failures.append(GOLDEN_MISMATCH)

    return failures, summary


STDOUT_PREFIX = "APP_STDOUT: "


def check_stdout(output, expected_path, skips):
    """Hold the program's output lines to a file of them, in order.

    Each line of the file is "=" and the whole line, or "^" and a prefix the
    line has to start with. Program lines matching a skip pattern are left out
    before comparing, as the file already left them out. Unordered markers
    cannot see a line that repeats one already expected, or one that should
    not be there at all; this can.
    """
    patterns = [re.compile(skip) for skip in skips]
    actual = [line[len(STDOUT_PREFIX):] for line in output.splitlines()
              if line.startswith(STDOUT_PREFIX)]
    actual = [line for line in actual if not any(p.search(line) for p in patterns)]
    wanted = Path(expected_path).read_text(encoding="latin-1").splitlines()

    for index, line in enumerate(wanted):
        if index >= len(actual):
            return [f"program output ended at line {index + 1}, before: {line[1:]}"]
        matched = actual[index].startswith(line[1:]) if line.startswith("^") \
            else actual[index] == line[1:]
        if not matched:
            return [f"program output line {index + 1} is: {actual[index]}",
                    f"where Windows 95 printed: {line[1:]}"]

    if len(actual) > len(wanted):
        return [f"program output has a line past the reference: {actual[len(wanted)]}"]

    return []


def evaluate(output, timed_out, expect, reject, expect_failure, done_marker):
    """Return a list of failure reasons; empty means the test passed.

    A marker named in expect is never also treated as an automatic failure, so
    a test can assert on the very diagnostics that normally end a run.
    """
    failures = []

    if timed_out:
        failures.append("HOST_RESULT: TIMEOUT")

    def asserted(marker):
        return any(marker in wanted for wanted in expect)

    for marker in (FAIL_MARKER, PANIC_MARKER, EXCEPTION_MARKER, USER_EXCEPTION_MARKER):
        if marker in output and not asserted(marker) and not expect_failure:
            failures.append(f"guest reported {marker}")

    if expect_failure:
        # The guest has to reach a conclusion; it just must not be success.
        if done_marker in output:
            failures.append(f"HOST_RESULT: unexpected {done_marker}")
    elif done_marker not in output:
        failures.append(f"HOST_RESULT: missing {done_marker}")

    for wanted in expect:
        if wanted not in output:
            failures.append(f"missing expected marker: {wanted}")

    for unwanted in reject:
        if unwanted in output:
            failures.append(f"found rejected marker: {unwanted}")

    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", default="qemu-system-i386")
    parser.add_argument("--iso", help="bootable ISO to start through GRUB")
    parser.add_argument("--kernel", help="Multiboot kernel, when booting without GRUB")
    parser.add_argument("--initrd", help="boot module, when booting without GRUB")
    parser.add_argument("--append", help="kernel command line, when booting without GRUB")
    parser.add_argument("--memory", type=int, default=64)
    parser.add_argument("--cpu", help="QEMU CPU model; QEMU's default when absent")
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--log", required=True, help="where to save the serial log")
    parser.add_argument("--expect", action="append", default=[],
                        help="substring that must appear (repeatable)")
    parser.add_argument("--reject", action="append", default=[],
                        help="substring that must not appear (repeatable)")
    parser.add_argument("--expect-failure", action="store_true",
                        help="the guest must terminate without reporting success")
    parser.add_argument("--screendump", metavar="PPM",
                        help="capture the display here when the guest's frame is ready, "
                             "and hold it to the guest's hash and to --golden")
    parser.add_argument("--golden", help="the SHA-256 the captured frame's pixels must have")
    parser.add_argument("--expect-golden-mismatch", action="store_true",
                        help="pass only when the capture differs from --golden and "
                             "nothing else fails, to show the comparison can fail")
    parser.add_argument("--stdout-exact", metavar="FILE",
                        help="the program's APP_STDOUT lines, in order and nothing else")
    parser.add_argument("--stdout-skip", action="append", default=[], metavar="REGEX",
                        help="program lines that --stdout-exact leaves out (repeatable)")
    parser.add_argument("--done-marker", default=PASS_MARKER,
                        help="what the guest prints when it has finished well; a "
                             "kernel without the test controller has no verdict "
                             "line of its own")
    args = parser.parse_args()

    if not args.iso and not args.kernel:
        parser.error("one of --iso or --kernel is required")

    if args.screendump and not args.golden:
        parser.error("--screendump needs --golden")

    socket_dir = None
    args.qmp_socket = None
    if args.screendump:
        # A Unix socket path is short, which a build tree's path may not be.
        socket_dir = tempfile.mkdtemp(prefix="f95-qmp-")
        args.qmp_socket = os.path.join(socket_dir, "qmp.sock")
        screendump = Path(args.screendump)
        screendump.parent.mkdir(parents=True, exist_ok=True)
        screendump.unlink(missing_ok=True)

    command = build_command(args)
    try:
        output, timed_out, failures = run_guest(command, args.timeout,
                                                args.screendump, args.qmp_socket)
    finally:
        if socket_dir:
            for name in os.listdir(socket_dir):
                os.unlink(os.path.join(socket_dir, name))
            os.rmdir(socket_dir)

    if args.screendump:
        if FRAME_READY_MARKER not in output:
            failures.append(f"missing {FRAME_READY_MARKER}")
        elif not failures:
            try:
                frame_failures, summary = check_screendump(output, args.screendump, args.golden)
            except ValueError as error:
                frame_failures, summary = [str(error)], None
            failures += frame_failures
            if summary:
                output += summary + "\n"

    log_path = Path(args.log)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    log_path.write_text(output, encoding="utf-8")

    failures += evaluate(output, timed_out, args.expect, args.reject,
                         args.expect_failure, args.done_marker)

    if args.stdout_exact:
        failures += check_stdout(output, args.stdout_exact, args.stdout_skip)

    if args.expect_golden_mismatch:
        if failures == [GOLDEN_MISMATCH]:
            return 0
        failures.append("expected the screendump to differ from the golden hash, and only that")

    if not failures:
        return 0

    print("command: " + " ".join(command), file=sys.stderr)
    for failure in failures:
        print(f"FAILED: {failure}", file=sys.stderr)
    print(f"--- serial log ({log_path}) ---", file=sys.stderr)
    print(output, file=sys.stderr)

    return 1


if __name__ == "__main__":
    sys.exit(main())
