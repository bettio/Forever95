#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Make the two scratch disks Q111VW32 locks and writes, with mtools, no root
# required, always the same bytes:
#
#   Q111B.IMG   64 MiB, one active FAT32 partition from sector 2048, where
#               disks have put it since Windows 95, 512-byte clusters, the
#               label Q111B, the serial 1995-0825
#   Q111A.IMG   32 MiB, one active FAT16 partition from sector 63, where
#               Windows 95's FDISK puts it, 1 KiB clusters, the label Q111A,
#               the serial 1995-0826
#
# Each partition stops a cylinder before its disk's end, so that a write past
# the volume lands on nothing.
#
#   DISK111.SH <folder>
#
# Attach the first as the primary slave and the second on the secondary
# channel (the reference machine's floppy controller gives Windows 95 no A:):
#   -drive file=Q111B.IMG,format=raw,if=ide,index=1
#   -drive file=Q111A.IMG,format=raw,if=ide,index=2

set -eu

DIR=${1:?usage: DISK111.SH <folder>}
for disk in "$DIR/Q111B.IMG" "$DIR/Q111A.IMG"; do
    [ -e "$disk" ] && { echo "refusing: $disk already exists" >&2; exit 1; }
done
export MTOOLS_SKIP_CHECK=1 MTOOLSRC=/dev/null SOURCE_DATE_EPOCH=820497600

# disk_with <image> <cylinders> <first sector> <partition type>: prints the partition's sectors
disk_with() {
    python3 - "$@" <<'PY'
import struct
import sys

HEADS, SECTORS = 16, 63
out, cylinders, start, kind = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4], 16)
size = (cylinders - 1) * HEADS * SECTORS - start


def chs(lba):
    cylinder, rest = divmod(lba, HEADS * SECTORS)
    head, sector = divmod(rest, SECTORS)
    return bytes((head, ((cylinder >> 2) & 0xC0) | (sector + 1), cylinder & 0xFF))


record = bytearray(512)
record[446:462] = (b"\x80" + chs(start) + bytes((kind,)) + chs(start + size - 1) +
                   struct.pack("<II", start, size))
record[510:512] = b"\x55\xaa"
with open(out, "xb") as disk:
    disk.write(record)
    disk.truncate(cylinders * HEADS * SECTORS * 512)
print(size)
PY
}

SIZE=$(disk_with "$DIR/Q111B.IMG" 130 2048 0C)
mformat -i "$DIR/Q111B.IMG@@1048576" -F -T "$SIZE" -h 16 -s 63 -H 2048 -c 1 -v Q111B -N 19950825 ::
SIZE=$(disk_with "$DIR/Q111A.IMG" 65 63 06)
mformat -i "$DIR/Q111A.IMG@@32256" -T "$SIZE" -h 16 -s 63 -H 63 -c 2 -r 32 -v Q111A -N 19950826 ::
echo "DISK111: wrote $DIR/Q111B.IMG and $DIR/Q111A.IMG"
