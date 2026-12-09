#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The DOS programs M0 runs (ADR-273), as assembled from their sources.

HELLO.COM is the program Windows 95 ran in the exploration run W1, byte
for byte. HELLO.EXE is an MZ program whose header the loader can trust: its
image as the header measures it, one relocation that names its data
segment's paragraph, a stack segment of its own, and code that prints the
data segment's message and ends with code 8.

Usage: test_dos_programs.py BUILT_DIRECTORY
"""

import os
import struct
import sys

HELLO_COM = bytes.fromhex("b409ba0c01cd21b8074ccd21") + b"Hello, world!\r\n$"


def check_exe(data):
    """Each fault found in HELLO.EXE, as a sentence."""
    faults = []
    (sig, last, pages, count, header, _minimum, _maximum, ss, sp, _sum, ip, cs,
     table, _overlay) = struct.unpack_from("<2s13H", data, 0)
    image = (pages - 1) * 512 + (last or 512)
    if sig != b"MZ":
        faults.append("no MZ signature")
    if image != len(data):
        faults.append(f"the header measures {image} bytes, the file is {len(data)}")
    if count != 1:
        faults.append(f"{count} relocations, not 1")
        return faults
    load = header * 16
    offset, segment = struct.unpack_from("<HH", data, table)
    data_paragraph = struct.unpack_from("<H", data, load + segment * 16 + offset)[0]
    message_at = load + data_paragraph * 16
    if data[message_at:message_at + 16] != b"Hello, world!\r\n$":
        faults.append("the relocated paragraph holds no message")
    if ss == cs or sp == 0 or load + ss * 16 + sp > len(data):
        faults.append("no stack segment of its own inside the image")
    code = data[load + cs * 16 + ip:message_at]
    if b"\xb8\x08\x4c\xcd\x21" not in code:
        faults.append("the code does not end with code 8")
    return faults


def main():
    built = sys.argv[1]
    with open(os.path.join(built, "HELLO.COM"), "rb") as f:
        com = f.read()
    with open(os.path.join(built, "HELLO.EXE"), "rb") as f:
        exe = f.read()
    faults = []
    if com != HELLO_COM:
        faults.append("HELLO.COM is not W1's")
    faults += check_exe(exe)
    for fault in faults:
        print(f"dos_programs: {fault}")
    print("dos_programs: " + ("FAIL" if faults else "PASS"))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
