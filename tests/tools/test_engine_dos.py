#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""A DOS program run by an engine (tests/engine/dos_box.c), held to its lines.

The lines are those of a file in tests/dos/expect, "=" before each, or the
ones given with --line. What the program's run under QEMU masks is masked here
too, on both sides, and so is what --leave-out names left out of both. The box
says on its error stream which of DOS's calls it has none for: those have to
be the ones given with --stub, no more and no fewer.

Usage: test_engine_dos.py BOX PROGRAM EXIT_CODE [--tail TAIL] [--expect FILE]
           [--session] [--line TEXT]... [--stub NAME]... [--leave-out REGEX]...
           [--mask REGEX TEXT]...

--session is for a file that a session's test wrote: of its lines only those
of the program's own file count, without what the session put around them.
"""

import argparse
import re
import subprocess
import sys

SESSION = "SESSION:text|"
SESSION_END = "\\x0D\\x0A"
STUB = "DLL_STUB: "
SECONDS_MOST = 25


def expected(args):
    """The lines that the program has to print."""
    lines = list(args.line)
    if args.expect:
        with open(args.expect, encoding="latin-1") as file:
            lines += [line[1:] for line in file.read().splitlines()]
    if args.session:
        lines = [line[len(SESSION):].removesuffix(SESSION_END)
                 for line in lines if line.startswith(SESSION)]
    return lines


def shown(lines, args):
    """@p lines as they are compared."""
    kept = [line for line in lines
            if not any(re.search(pattern, line) for pattern in args.leave_out)]
    for pattern, text in args.mask:
        kept = [re.sub(pattern, text, line) for line in kept]
    return kept


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("box")
    parser.add_argument("program")
    parser.add_argument("exit_code", type=int)
    parser.add_argument("--tail", default="")
    parser.add_argument("--expect")
    parser.add_argument("--session", action="store_true")
    parser.add_argument("--line", action="append", default=[])
    parser.add_argument("--stub", action="append", default=[])
    parser.add_argument("--leave-out", action="append", default=[])
    parser.add_argument("--mask", action="append", default=[], nargs=2)
    args = parser.parse_args()

    run = subprocess.run([args.box, args.program, args.tail], stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE, timeout=SECONDS_MOST, check=False)
    printed = shown(run.stdout.decode("latin-1").replace("\r", "").splitlines(), args)
    wanted = shown(expected(args), args)
    said = run.stderr.decode("latin-1").splitlines()
    faults = []
    for number in range(max(len(printed), len(wanted))):
        got = printed[number] if number < len(printed) else "(nothing)"
        want = wanted[number] if number < len(wanted) else "(nothing)"
        if got != want:
            faults.append(f"line {number + 1} is      {got}\n        and has to be {want}")
            break
    if run.returncode != args.exit_code:
        faults.append(f"it ended with {run.returncode}, not {args.exit_code}")
    if sorted(said) != sorted(STUB + name for name in args.stub):
        faults.append("the box said: " + "; ".join(said or ["nothing"]))
    for fault in faults:
        print(f"FAILED: {fault}")
    if not faults:
        print(f"engine_dos: PASS, {len(printed)} lines")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
