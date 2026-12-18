#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Takes MS-DOS 7.1, Windows 95's own DOS, from a Windows 95 disk image, for
# the local disks that start Forever95 from MS-DOS through F95 (ADR-450).
#
#   tools/msdos-files.sh IMAGE [OUTDIR]
#
# IMAGE is a raw hard disk image whose first partition starts at sector 63
# and holds FAT32, as the W95T guest's does. It is only read. OUTDIR (default
# local/msdos) must be a directory git ignores: what it takes is Microsoft's
# and never leaves this machine. It receives IO.SYS, COMMAND.COM, HIMEM.SYS
# and IFSHLP.SYS, the two drivers IO.SYS loads from the Windows folder by
# itself; MBR.BIN, the master boot record's code (its first 446 bytes);
# VBR.BIN, the partition's FAT32 boot sector, and VBR2.BIN, the sector two
# past it where that boot code goes on; and MANIFEST, the SHA-256 of each.
set -eu

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    sed -n '6,18p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
# mtools comes from opt/tools.
. "$root/tools/env.sh"
image=$1
out=${2:-$root/local/msdos}
sector=512
partition=63

if [ ! -f "$image" ]; then
    echo "msdos-files: no image $image" >&2
    exit 1
fi
out=$(realpath -m -s "$out")
# The folder's first part in the tree, not followed through a link: a
# worktree's local/ is a link to the main tree's.
inside=$(realpath -m -s --relative-to="$root" "$out")
case "$inside" in
    .. | ../* | /*) inside="" ;;
esac
if [ -z "$inside" ] || ! git -C "$root" check-ignore -q --no-index "${inside%%/*}"; then
    echo "msdos-files: $out is not ignored by git; refusing to write Windows 95's files there" >&2
    exit 1
fi
mkdir -p "$out"

copy() {
    MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@$((partition * sector))" "::/$1" "$out/$2"
}
copy IO.SYS IO.SYS
copy COMMAND.COM COMMAND.COM
copy WINDOWS/HIMEM.SYS HIMEM.SYS
copy WINDOWS/IFSHLP.SYS IFSHLP.SYS

dd if="$image" of="$out/MBR.BIN" bs=1 count=446 status=none
dd if="$image" of="$out/VBR.BIN" bs=$sector skip=$partition count=1 status=none
dd if="$image" of="$out/VBR2.BIN" bs=$sector skip=$((partition + 2)) count=1 status=none

# The boot sector has to be MS-DOS 7.1's own FAT32 one, which loads IO.SYS.
if [ "$(dd if="$out/VBR.BIN" bs=1 skip=3 count=8 status=none)" != "MSWIN4.1" ] ||
   [ "$(dd if="$out/VBR.BIN" bs=1 skip=82 count=8 status=none)" != "FAT32   " ]; then
    echo "msdos-files: $image's first partition is not MS-DOS 7.1's FAT32" >&2
    exit 1
fi

(
    cd "$out"
    sha256sum IO.SYS COMMAND.COM HIMEM.SYS IFSHLP.SYS MBR.BIN VBR.BIN VBR2.BIN
) >"$out/MANIFEST"
echo "msdos-files: $out holds $(wc -l <"$out/MANIFEST") files"
