#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Copy a disk image as a sparse file, unless the copy already holds its bytes.

  copy_disk.py DISK COPY

A hand image is a copy of a disk the build makes, for a person to boot. The
copy keeps the disk's zeroed stretches as holes, as cp --sparse=always does.
A copy that already holds the disk's bytes is left as it is, date and all:
nothing is written for nothing, and what depends on the copy is not made
again (ninja's restat). A new copy is written beside the old one and then put
in its place, so a failed copy never leaves half a disk behind.
"""
import os
import sys

BLOCK = 1 << 16


def same_bytes(disk, copy):
    """Whether @p copy exists and holds exactly @p disk's bytes."""
    if not os.path.isfile(copy) or os.path.getsize(copy) != os.path.getsize(disk):
        return False
    with open(disk, "rb") as one, open(copy, "rb") as other:
        while True:
            piece = one.read(BLOCK)
            if piece != other.read(BLOCK):
                return False
            if not piece:
                return True


def copy_sparse(disk, copy):
    zero = bytes(BLOCK)
    made = copy + ".new"
    try:
        with open(disk, "rb") as reader, open(made, "wb") as writer:
            while True:
                piece = reader.read(BLOCK)
                if not piece:
                    break
                if piece == zero[:len(piece)]:
                    writer.seek(len(piece), os.SEEK_CUR)
                else:
                    writer.write(piece)
            writer.truncate()
        os.replace(made, copy)
    finally:
        if os.path.exists(made):
            os.unlink(made)


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    disk, copy = sys.argv[1:]
    try:
        if not same_bytes(disk, copy):
            copy_sparse(disk, copy)
    except OSError as error:
        print(f"copy_disk: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
