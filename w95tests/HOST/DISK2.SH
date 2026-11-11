#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Make the small second IDE disk Q72FLOP measures, with mtools, no root
# required. The reference machine's floppy controller gives Windows 95 no A:,
# so the floppy's volume moves to a disk of its own: 4 MB (8 cylinders, 16
# heads, 63 sectors), one FAT12 partition from LBA 63 to the end of cylinder
# 2 (2961 sectors), formatted as a 1.44 MB floppy is: 512-byte clusters, 224
# root entries, the label W95TFLOP and the serial 1995-0824. Windows 95 gives
# it D: and moves the CD-ROM to E:.
#
#   DISK2.SH <new image>
#
# Attach it as the primary slave:
#   -drive file=<image>,format=raw,if=ide,index=1
# and read D:\KEEP back afterwards with the partition at byte 32256
# (mtools at that offset).

set -eu

IMG=${1:?usage: DISK2.SH <new image>}
[ -e "$IMG" ] && { echo "refusing: $IMG already exists" >&2; exit 1; }

python3 - "$IMG" <<'PY'
import struct
import sys

HEADS, SECTORS, CYLINDERS = 16, 63, 8
START = SECTORS
SIZE = 3 * HEADS * SECTORS - START


def chs(lba):
    cylinder, rest = divmod(lba, HEADS * SECTORS)
    head, sector = divmod(rest, SECTORS)
    return bytes((head, ((cylinder >> 2) & 0xC0) | (sector + 1), cylinder & 0xFF))


image = bytearray(CYLINDERS * HEADS * SECTORS * 512)
entry = b"\x00" + chs(START) + b"\x01" + chs(START + SIZE - 1) + struct.pack("<II", START, SIZE)
image[446:462] = entry
image[510:512] = b"\x55\xaa"
with open(sys.argv[1], "xb") as out:
    out.write(image)
PY

export MTOOLS_SKIP_CHECK=1 MTOOLSRC=/dev/null
mformat -i "$IMG@@32256" -T 2961 -h 16 -n 63 -H 63 -c 1 -r 14 -v W95TFLOP -N 19950824 ::
mdir -i "$IMG@@32256" ::
echo "DISK2: wrote $IMG"
