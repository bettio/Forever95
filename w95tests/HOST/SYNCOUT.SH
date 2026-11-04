#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Copy C:\W95T\OUT and RESULTS out of a Windows 95 raw image, read-only. NEVER
# run this while QEMU has the image open. Refuses an existing destination so it
# can never overwrite reference data.
#
# A third argument copies C:\W95T\SHOTS too, the screenshots of the pixel
# comparisons, to a directory of its own. They show Windows 95's own fonts,
# icons and cursors, so they must never land in REF or anywhere git tracks:
# give a fresh directory under local/ (git-ignored), never one inside REF.

set -eu

IMG=${1:?usage: SYNCOUT.SH <image> <dest> [<shots dest>]}
DEST=${2:?usage: SYNCOUT.SH <image> <dest> [<shots dest>]}
SHOTS=${3:-}
[ -e "$DEST" ] && { echo "refusing: $DEST already exists" >&2; exit 1; }
if [ -n "$SHOTS" ]; then
  [ -e "$SHOTS" ] && { echo "refusing: $SHOTS already exists" >&2; exit 1; }
  case "$(cd "$(dirname "$SHOTS")" && pwd)/" in
    */REF/*|*/REF) echo "refusing: screenshots never go into REF ($SHOTS)" >&2; exit 1 ;;
  esac
fi

OFF=$(python3 - "$IMG" <<'PY'
import sys, struct
b = open(sys.argv[1], "rb").read(512)
assert b[510:512] == b"\x55\xaa", "no MBR signature"
ptype = b[450]; lba = struct.unpack("<I", b[454:458])[0]
assert ptype in (0x06, 0x0B, 0x0C, 0x0E), "partition 1 is not FAT"
print(lba * 512)
PY
)

export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1 MTOOLSRC=/dev/null
IMAGE="$IMG@@$OFF"

mkdir -p "$DEST"
mcopy -s -n -i "$IMAGE" ::/W95T/OUT "$DEST/" 2>/dev/null || echo "SYNCOUT: no OUT yet"
mcopy -s -n -i "$IMAGE" ::/W95T/RESULTS "$DEST/" 2>/dev/null || echo "SYNCOUT: no RESULTS yet"
mcopy -n -i "$IMAGE" ::/W95T/REV.TXT "$DEST/" 2>/dev/null || true
( cd "$DEST" && find . -type f ! -name SHA256SUMS -exec sha256sum {} \; | sort > SHA256SUMS )
echo "SYNCOUT: wrote $DEST"
if [ -n "$SHOTS" ]; then
  mkdir -p "$SHOTS"
  mcopy -s -n -i "$IMAGE" '::/W95T/SHOTS/*' "$SHOTS/" 2>/dev/null || echo "SYNCOUT: no SHOTS"
  echo "SYNCOUT: screenshots in $SHOTS"
fi
