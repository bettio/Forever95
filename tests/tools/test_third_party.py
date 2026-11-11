#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/third_party.py, held on records of my own and on FatFs's.

A record that pins its files lets them through and copies them as they are;
a file changed by one byte, a name the record does not pin, a missing file
and a malformed record are each refused for that reason, and a refused copy
writes nothing. Last, FatFs's own record must hold for every file it pins.

  test_third_party.py TOOLS_DIR FATFS_DIR
"""
import contextlib
import hashlib
import importlib.util
import io
import os
import sys
import tempfile

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


failures = []


def expect(condition, what):
    if not condition:
        failures.append(what)
        print("FAIL: %s" % what)


def refused(tool, argv, reason, what):
    """Runs the tool, which must answer 1 and name REASON."""
    stream = io.StringIO()
    with contextlib.redirect_stderr(stream):
        status = tool.main(argv)
    expect(status == 1 and reason in stream.getvalue(),
           "%s: status %d, said %r" % (what, status, stream.getvalue().strip()))


def write(path, data):
    with open(path, "wb") as handle:
        handle.write(data)


def pin_line(name, data):
    return "sha256 %s %s\n" % (hashlib.sha256(data).hexdigest(), name)


def main():
    tool = load(sys.argv[1], "third_party")
    fatfs = sys.argv[2]
    with tempfile.TemporaryDirectory() as work:
        alpha = b"alpha\r\nline ends kept\r\n"
        beta = b"beta\n"
        write(os.path.join(work, "a.txt"), alpha)
        write(os.path.join(work, "b.txt"), beta)
        record = os.path.join(work, "SOURCE.txt")
        with open(record, "w", encoding="utf-8") as handle:
            handle.write("Something, by someone\n\nFiles:\n\n")
            handle.write(pin_line("a.txt", alpha) + pin_line("b.txt", beta))

        expect(tool.main(["verify", record]) == 0, "a record that holds verifies")
        expect(tool.main(["verify", record, "b.txt"]) == 0, "one named file verifies")
        out = os.path.join(work, "out")
        expect(tool.main(["copy", record, out, "a.txt", "b.txt"]) == 0, "a copy that holds")
        with open(os.path.join(out, "a.txt"), "rb") as handle:
            expect(handle.read() == alpha, "the copy keeps the bytes, line ends and all")
        expect(sorted(os.listdir(out)) == ["a.txt", "b.txt"], "the copy leaves nothing else")

        refused(tool, ["verify", record, "c.txt"], "does not pin c.txt", "an unpinned name")

        # A patch applies to the copy alone, CR LF and all; one that does not
        # apply leaves the copy as it was, and nothing aside.
        patch = os.path.join(work, "01-alpha.patch")
        write(patch, b"Why: a test.\n\n--- a/a.txt\n+++ b/a.txt\n@@ -1,2 +1,2 @@\n-alpha\r\n"
                     b"+ALPHA\r\n line ends kept\r\n")
        expect(tool.main(["copy", record, out, "a.txt", "b.txt", "--patch", patch]) == 0,
               "a patched copy")
        with open(os.path.join(out, "a.txt"), "rb") as handle:
            expect(handle.read() == b"ALPHA\r\nline ends kept\r\n", "the copy is patched")
        with open(os.path.join(work, "a.txt"), "rb") as handle:
            expect(handle.read() == alpha, "the tree's file is not")
        expect(sorted(os.listdir(out)) == ["a.txt", "b.txt"], "a patched copy leaves nothing else")
        stale = os.path.join(work, "02-stale.patch")
        write(stale, b"--- a/b.txt\n+++ b/b.txt\n@@ -1 +1 @@\n-gamma\n+delta\n")
        refused(tool, ["copy", record, out, "a.txt", "b.txt", "--patch", stale], "does not apply",
                "a patch that does not apply")
        with open(os.path.join(out, "a.txt"), "rb") as handle:
            expect(handle.read() == b"ALPHA\r\nline ends kept\r\n",
                   "a refused patch leaves the copy as it was")
        expect(sorted(os.listdir(out)) == ["a.txt", "b.txt"], "and nothing aside")

        write(os.path.join(work, "b.txt"), b"betA\n")
        refused(tool, ["verify", record], "has SHA-256", "a file changed by one byte")
        fresh = os.path.join(work, "fresh")
        refused(tool, ["copy", record, fresh, "a.txt", "b.txt"], "b.txt has SHA-256",
                "a copy of a changed file")
        expect(not os.path.exists(fresh), "a refused copy writes nothing")
        write(os.path.join(work, "b.txt"), beta)

        os.remove(os.path.join(work, "a.txt"))
        refused(tool, ["verify", record], "a.txt", "a missing file")
        write(os.path.join(work, "a.txt"), alpha)

        short = os.path.join(work, "SHORT.txt")
        with open(short, "w", encoding="utf-8") as handle:
            handle.write("sha256 1234 a.txt\n")
        refused(tool, ["verify", short], "a pin is", "a short hash")
        twice = os.path.join(work, "TWICE.txt")
        with open(twice, "w", encoding="utf-8") as handle:
            handle.write(pin_line("a.txt", alpha) * 2)
        refused(tool, ["verify", twice], "pinned twice", "a name pinned twice")
        empty = os.path.join(work, "EMPTY.txt")
        with open(empty, "w", encoding="utf-8") as handle:
            handle.write("Nothing pinned here.\n")
        refused(tool, ["verify", empty], "pins no file", "a record with no pins")

    expect(tool.main(["verify", os.path.join(fatfs, "SOURCE.txt")]) == 0,
           "FatFs's files are the ones its record pins")
    with tempfile.TemporaryDirectory() as work:
        patches = sorted(os.path.join(fatfs, "patches", name)
                         for name in os.listdir(os.path.join(fatfs, "patches")))
        arguments = ["copy", os.path.join(fatfs, "SOURCE.txt"), work, "ff.c", "ff.h", "diskio.h",
                     "ffunicode.c"]
        for patch in patches:
            arguments += ["--patch", patch]
        expect(tool.main(arguments) == 0, "FatFs's patches apply, in order")
    if failures:
        print("third_party: FAIL (%d)" % len(failures))
        return 1
    print("third_party: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
