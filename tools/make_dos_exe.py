#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Wrap one of our 16-bit DOS programs' flat images in an MZ header (ADR-454).

The image is linked to run at offset 0x100 of a segment whose first 256
bytes are the PSP, as a .COM program does (programs/dos16/dos16.ld). DOS loads
an MZ program's image 16 paragraphs past its PSP, so a header whose CS and SS
are those 16 paragraphs back, 0xFFF0 as DOS adds them, starts it at PSP:0100
with its stack at the segment's top: every segment register is the PSP's, as
DOS sets them for a .COM program. The header asks for the rest of the 64 KiB
segment as its least memory, and all there is as its most, as a .COM program
gets; there is nothing to relocate.

  make_dos_exe.py IMAGE EXE
"""
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True

HEADER_PARAGRAPHS = 2
SEGMENT_PARAGRAPHS = 0x1000
PSP_PARAGRAPHS = 0x10
# The image's place in its segment, past the PSP.
ENTRY = 0x100
STACK_TOP = 0xFFFE
PSP_BACK = 0x10000 - PSP_PARAGRAPHS
# What the image may take of its segment: all but the PSP.
IMAGE_MAX = (SEGMENT_PARAGRAPHS - PSP_PARAGRAPHS) * 16


def header(image_size):
    """The 32 bytes before an image of image_size bytes."""
    if image_size > IMAGE_MAX:
        raise ValueError(f"an image of {image_size} bytes does not fit its segment's "
                         f"{IMAGE_MAX}")
    file_size = HEADER_PARAGRAPHS * 16 + image_size
    image_paragraphs = (image_size + 15) // 16
    least = SEGMENT_PARAGRAPHS - PSP_PARAGRAPHS - image_paragraphs
    fields = struct.pack("<2s13H", b"MZ",
                         file_size % 512,              # bytes in the last page
                         (file_size + 511) // 512,     # pages
                         0,                            # relocations
                         HEADER_PARAGRAPHS,
                         least, 0xFFFF,                # least and most memory, in paragraphs
                         PSP_BACK, STACK_TOP,          # SS:SP
                         0,                            # checksum
                         ENTRY, PSP_BACK,              # IP, CS
                         0x1C,                         # where relocations would be
                         0)                            # overlay
    return fields + bytes(HEADER_PARAGRAPHS * 16 - len(fields))


def main():
    if len(sys.argv) != 3:
        sys.stderr.write(__doc__)
        return 2
    image = Path(sys.argv[1]).read_bytes()
    try:
        Path(sys.argv[2]).write_bytes(header(len(image)) + image)
    except ValueError as error:
        sys.stderr.write(f"make_dos_exe: {error}\n")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
