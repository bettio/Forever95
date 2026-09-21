#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Copy C:\W95T\OUT and RESULTS out of a Windows 95 raw image, read-only. NEVER
# run this while QEMU has the image open. Refuses an existing destination so it
# can never overwrite reference data.

set -eu

IMG=${1:?usage: SYNCOUT.SH <image> <dest>}
DEST=${2:?usage: SYNCOUT.SH <image> <dest>}
[ -e "$DEST" ] && { echo "refusing: $DEST already exists" >&2; exit 1; }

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
