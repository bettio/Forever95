#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make a cabinet from files, written only where its bytes change.

The cabinet is laid out as Microsoft's MSCF 1.3 lays one out, in the form
Setup's tests need (ADR-469): one folder, stored without compression in
blocks of at most 32 KiB, the files in the order given under the names given,
each stamped at the manifests' epoch. A block's checksum is 0, which the
format reads as none computed. The same files make the same bytes, and
tools/media_files.py puts the cabinet in OUT's place only when they differ.

  cab_image.py OUT NAME=FILE...
"""
import os
import struct
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import disk_image  # noqa: E402
import media_files  # noqa: E402

HEADER_SIZE = 36
FOLDER_SIZE = 8
FILE_FIXED_SIZE = 16
BLOCK_HEADER_SIZE = 8
BLOCK_BYTES = 32768
VERSION = 0x0103
COMPRESSION_NONE = 0
ATTRIBUTE_ARCHIVE = 0x20


class CabinetError(Exception):
    pass


def dos_stamp(seconds):
    """A DOS date and time, as a cabinet's file entry keeps them."""
    when = time.gmtime(seconds)
    date = ((when.tm_year - 1980) << 9) | (when.tm_mon << 5) | when.tm_mday
    clock = (when.tm_hour << 11) | (when.tm_min << 5) | (when.tm_sec // 2)
    return date, clock


def cabinet(files):
    """The bytes of a cabinet holding @p files, a list of (name, bytes), in that order."""
    if not files:
        raise CabinetError("a cabinet holds at least one file")
    data = b"".join(contents for _, contents in files)
    blocks = [data[at:at + BLOCK_BYTES] for at in range(0, len(data), BLOCK_BYTES)] or [b""]
    date, clock = dos_stamp(disk_image.EPOCH)
    entries = b""
    offset = 0
    for name, contents in files:
        encoded = name.encode("ascii")
        if not encoded or b"\0" in encoded:
            raise CabinetError("%r: not a name a cabinet can hold" % name)
        entries += struct.pack("<IIHHHH", len(contents), offset, 0, date, clock,
                               ATTRIBUTE_ARCHIVE) + encoded + b"\0"
        offset += len(contents)
    files_at = HEADER_SIZE + FOLDER_SIZE
    blocks_at = files_at + len(entries)
    stored = b"".join(struct.pack("<IHH", 0, len(block), len(block)) + block for block in blocks)
    size = blocks_at + len(stored)
    if len(files) > 0xFFFF or len(blocks) > 0xFFFF or size > 0xFFFFFFFF:
        raise CabinetError("too much for one cabinet")
    header = struct.pack("<4sIIIIIHHHHHH", b"MSCF", 0, size, 0, files_at, 0, VERSION, 1,
                         len(files), 0, 0, 0)
    folder = struct.pack("<IHH", blocks_at, len(blocks), COMPRESSION_NONE)
    return header + folder + entries + stored


def make(out, pairs):
    files = []
    for pair in pairs:
        name, equals, path = pair.partition("=")
        if not equals or not path:
            raise CabinetError("a file to hold takes NAME=FILE, not %s" % pair)
        with open(path, "rb") as handle:
            files.append((name, handle.read()))
    work = media_files.scratch_dir("cab_image-", 64 << 20, os.path.dirname(os.path.abspath(out)))
    try:
        made = os.path.join(work, "made.cab")
        with open(made, "wb") as handle:
            handle.write(cabinet(files))
        return media_files.install(made, out)
    finally:
        media_files.remove(work)


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip().splitlines()[-1].strip(), file=sys.stderr)
        return 2
    try:
        make(argv[0], argv[1:])
    except (CabinetError, OSError) as error:
        print("cab_image: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
