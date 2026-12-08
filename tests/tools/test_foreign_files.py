#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The foreign-executable tests' files (ADR-269), read back by a reader of their own.

Each is held to what the classifier and the hosts will look for: where its
new-format header is and what it says, where its code is and what it does.
A second run of the generator writes the same bytes.

Usage: test_foreign_files.py TOOLS_DIRECTORY BUILT_DIRECTORY
"""

import os
import struct
import subprocess
import sys
import tempfile

NAMES = ("HELLO.COM", "HELLO.EXE", "LE.EXE", "HELLO16.EXE", "NEDLL.DLL", "TEXT.COM")


def word(data, at):
    return struct.unpack_from("<H", data, at)[0]


def dword(data, at):
    return struct.unpack_from("<I", data, at)[0]


def ends_with_code(code_bytes, exit_code):
    """mov ax, 4Cxxh; int 21h: the DOS end with a code."""
    return code_bytes.endswith(bytes([0xB8, exit_code, 0x4C, 0xCD, 0x21]))


def printed(data, message_at, base):
    end = data.index(b"$", message_at - base)
    return data[message_at - base:end]


def check(built):
    failures = []

    def expect(name, condition):
        if not condition:
            failures.append(name)

    com = built["HELLO.COM"]
    expect("com_not_mz", com[:2] != b"MZ")
    expect("com_prints", com[0] == 0xBA and printed(com, word(com, 1), 0x100) == b"Hello from a .COM\r\n")
    expect("com_exit", ends_with_code(com[:12], 7))

    mz = built["HELLO.EXE"]
    image = word(mz, 4) * 512 - (512 - word(mz, 2) if word(mz, 2) else 0)
    expect("mz_signature", mz[:2] == b"MZ")
    expect("mz_image", image == len(mz))
    expect("mz_dos_layout", word(mz, 0x18) == 0x1C and dword(mz, 0x3C) == 0)
    header = word(mz, 8) * 16
    expect("mz_entry", word(mz, 0x14) == 0 and word(mz, 0x16) == 0 and mz[header:header + 2] == b"\x0E\x1F")
    expect("mz_exit", ends_with_code(mz[header + 2:header + 14], 8))

    le = built["LE.EXE"]
    expect("le_new_header", word(le, 0x18) == 0x40 and dword(le, 0x3C) == 0x80 and le[0x80:0x82] == b"LE")
    expect("le_stub_exit", ends_with_code(le[0x40 + 2:0x40 + 14], 9))

    for name, library, module in (("HELLO16.EXE", False, b"HELLO16"), ("NEDLL.DLL", True, b"NEDLL")):
        ne_file = built[name]
        at = dword(ne_file, 0x3C)
        expect(name + "_signature", ne_file[at:at + 2] == b"NE" and word(ne_file, 0x18) == 0x40)
        expect(name + "_library", ((word(ne_file, at + 0x0C) & 0x8000) != 0) == library)
        expect(name + "_windows", ne_file[at + 0x36] == 2)
        names_at = at + word(ne_file, at + 0x26)
        expect(name + "_module", ne_file[names_at + 1:names_at + 1 + ne_file[names_at]] == module)
        segments_at = at + word(ne_file, at + 0x22)
        shift = word(ne_file, at + 0x32)
        code_at = word(ne_file, segments_at) << shift
        code_size = word(ne_file, segments_at + 2)
        expect(name + "_code", word(ne_file, at + 0x16) == 1 and
               ends_with_code(ne_file[code_at:code_at + code_size], 0 if library else 5))

    text = built["TEXT.COM"]
    expect("text_is_text", text[:2] != b"MZ" and all(32 <= b < 127 or b in (13, 10) for b in text))

    return failures


def main(argv):
    if len(argv) != 3:
        sys.stderr.write(__doc__)
        return 2
    tools, built_directory = argv[1], argv[2]
    built = {}
    for name in NAMES:
        with open(os.path.join(built_directory, name), "rb") as source:
            built[name] = source.read()

    failures = check(built)

    with tempfile.TemporaryDirectory() as again:
        subprocess.run([sys.executable, "-I", os.path.join(tools, "make_foreign_files.py"), again],
                       check=True)
        for name in NAMES:
            with open(os.path.join(again, name), "rb") as source:
                if source.read() != built[name]:
                    failures.append("same_bytes_" + name)

    for failure in failures:
        print("foreign_files: FAIL " + failure)
    print("foreign_files: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
