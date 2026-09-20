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
import subprocess
import sys
import threading
from pathlib import Path

PASS_MARKER = "TEST_RESULT: PASS"
FAIL_MARKER = "TEST_RESULT: FAIL"
PANIC_MARKER = "PANIC:"
EXCEPTION_MARKER = "CPU_EXCEPTION:"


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

    # -no-shutdown is deliberately absent. It suppresses the exit that
    # isa-debug-exit performs, so every test would run to its timeout instead
    # of terminating when the guest asks to.

    if args.iso:
        command += ["-cdrom", args.iso]
    else:
        command += ["-kernel", args.kernel]
        if args.append:
            command += ["-append", args.append]
        if args.initrd:
            command += ["-initrd", args.initrd]

    return command


def run_guest(command, timeout):
    """Return (output, timed_out).

    Output is drained on a helper thread so that a guest which never terminates
    still leaves behind everything it managed to print before being killed.
    """
    process = subprocess.Popen(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        stdin=subprocess.DEVNULL,
    )

    chunks = []

    def drain():
        for chunk in iter(lambda: process.stdout.read(4096), b""):
            chunks.append(chunk)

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

    return b"".join(chunks).decode("utf-8", errors="replace"), timed_out


def evaluate(output, timed_out, expect, reject):
    """Return a list of failure reasons; empty means the test passed."""
    failures = []

    if timed_out:
        failures.append("HOST_RESULT: TIMEOUT")

    if FAIL_MARKER in output:
        failures.append(f"guest reported {FAIL_MARKER}")

    if PANIC_MARKER in output:
        failures.append(f"guest reported {PANIC_MARKER}")

    if EXCEPTION_MARKER in output:
        failures.append(f"guest reported {EXCEPTION_MARKER}")

    if PASS_MARKER not in output:
        failures.append(f"HOST_RESULT: missing {PASS_MARKER}")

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
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--log", required=True, help="where to save the serial log")
    parser.add_argument("--expect", action="append", default=[],
                        help="substring that must appear (repeatable)")
    parser.add_argument("--reject", action="append", default=[],
                        help="substring that must not appear (repeatable)")
    args = parser.parse_args()

    if not args.iso and not args.kernel:
        parser.error("one of --iso or --kernel is required")

    command = build_command(args)
    output, timed_out = run_guest(command, args.timeout)

    log_path = Path(args.log)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    log_path.write_text(output, encoding="utf-8")

    failures = evaluate(output, timed_out, args.expect, args.reject)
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
