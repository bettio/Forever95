#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/make_pe_fixture.py's verify --place, held on a program the build linked.

A checked image takes its place, a second one with the same bytes leaves the
file there alone, its date included, and one with other bytes replaces it. An
image that does not pass, one with a time stamp among them, never gets there.

  test_pe_place.py TOOLS_DIR PROGRAM_EXE
"""
import os
import struct
import subprocess
import sys
import tempfile

LFANEW_OFFSET = 0x3C
TIME_STAMP_OFFSET = 8  # from the PE signature
STUB_BYTE = 0x40  # in the DOS stub, which no check reads

LONG_AGO = 1_000_000_000


def place(tools, folder, image):
    """The checker's exit status over @p image, asked to put it at folder/APP.EXE."""
    linked = os.path.join(folder, "linked", "APP.EXE")
    os.makedirs(os.path.dirname(linked), exist_ok=True)
    with open(linked, "wb") as out:
        out.write(image)
    done = subprocess.run(
        [sys.executable, "-I", "-B", os.path.join(tools, "make_pe_fixture.py"), "verify", linked,
         "--place", os.path.join(folder, "APP.EXE"), "--profile", "mapping"],
        capture_output=True, text=True, check=False)
    return done.returncode, os.path.exists(linked), done.stderr


def main():
    tools, program = sys.argv[1:3]
    with open(program, "rb") as built:
        image = built.read()
    failures = []

    def check(condition, what):
        if not condition:
            failures.append(what)

    with tempfile.TemporaryDirectory() as folder:
        placed = os.path.join(folder, "APP.EXE")

        def there():
            with open(placed, "rb") as file:
                return file.read()

        status, left, said = place(tools, folder, image)
        if status != 0:
            print("pe_place: FAIL: the program the build linked does not pass: %s" % said.strip())
            return 1
        check(not left and there() == image, "a first image does not take its place")

        os.utime(placed, (LONG_AGO, LONG_AGO))
        status, left, _ = place(tools, folder, image)
        check(status == 0 and not left and there() == image, "the same image again is refused")
        check(os.stat(placed).st_mtime == LONG_AGO, "the same bytes are written again")

        other = bytearray(image)
        other[STUB_BYTE] ^= 0xFF
        status, left, _ = place(tools, folder, bytes(other))
        check(status == 0 and not left and there() == other, "new bytes do not take their place")

        stamped = bytearray(image)
        at = struct.unpack_from("<I", stamped, LFANEW_OFFSET)[0] + TIME_STAMP_OFFSET
        struct.pack_into("<I", stamped, at, LONG_AGO)
        status, _, said = place(tools, folder, bytes(stamped))
        check(status != 0 and "time stamp" in said, "a time stamp is let through")
        check(there() == other, "an image that does not pass takes its place")

    for failure in failures:
        print("pe_place: FAIL: %s" % failure)
    if not failures:
        print("pe_place: PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
