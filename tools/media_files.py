#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""What the build's disk and CD tools share: they write nothing for nothing.

A tool makes its disk or CD in a scratch folder, in memory when there is
room there (/dev/shm), and install() then puts it in the output's place only
when its bytes differ from what the output holds already. An unchanged
output keeps its date, so ninja makes nothing from it again (it looks at an
output's date after its command), and the disk under the build is not
written at all; a changed one is written once, its zeroed stretches left
holes. Not a program: dos_disk.py and setup_cd.py import it.
"""
import os
import shutil
import tempfile

BLOCK = 1 << 16
MEMORY = "/dev/shm"


def scratch_dir(prefix, room, beside):
    """A new folder to make a medium in: in memory when it has @p room bytes free there,
    else in @p beside, the output's own folder. The caller removes it."""
    if os.path.isdir(MEMORY) and os.access(MEMORY, os.W_OK):
        status = os.statvfs(MEMORY)
        if status.f_bavail * status.f_frsize > room:
            return tempfile.mkdtemp(prefix=prefix, dir=MEMORY)
    return tempfile.mkdtemp(prefix=prefix, dir=beside)


def same_bytes(one, other):
    """Whether @p other exists and holds exactly @p one's bytes."""
    if not os.path.isfile(other) or os.path.getsize(one) != os.path.getsize(other):
        return False
    with open(one, "rb") as first, open(other, "rb") as second:
        while True:
            piece = first.read(BLOCK)
            if piece != second.read(BLOCK):
                return False
            if not piece:
                return True


def copy_sparse(source, destination):
    """Copy a file, its zeroed stretches left holes, as cp --sparse=always does."""
    zero = bytes(BLOCK)
    with open(source, "rb") as reader, open(destination, "wb") as writer:
        while True:
            piece = reader.read(BLOCK)
            if not piece:
                break
            if piece == zero[:len(piece)]:
                writer.seek(len(piece), os.SEEK_CUR)
            else:
                writer.write(piece)
        writer.truncate()


def install(made, out):
    """Put @p made in @p out's place unless @p out already holds its bytes; whether it did.

    A new output is written beside the old one and then put in its place, so a
    failed copy never leaves half a medium behind.
    """
    if same_bytes(made, out):
        return False
    folder = os.path.dirname(os.path.abspath(out))
    if os.stat(os.path.dirname(os.path.abspath(made))).st_dev == os.stat(folder).st_dev:
        os.replace(made, out)
        return True
    copied = out + ".new"
    try:
        copy_sparse(made, copied)
        os.replace(copied, out)
    finally:
        if os.path.exists(copied):
            os.unlink(copied)
    return True


def remove(folder):
    shutil.rmtree(folder, ignore_errors=True)
