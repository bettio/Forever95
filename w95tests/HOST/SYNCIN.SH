#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Write the W95T guest tree into a Windows 95 raw disk image with mtools, no
# root required. NEVER run this while QEMU has the image open. GUEST/ becomes
# C:\W95T (OUT and RESULTS are preserved); ROOT/MAKEALL.BAT becomes C:\MAKEALL.BAT.
#
# A second argument names a directory of programs that are not ours to publish
# (other Windows versions' accessories the probes drive): each entry in it is
# copied into C:\W95T as it is, after the tree. Such files must never be
# tracked, so the directory has to lie outside the repository or be one git
# ignores. SYNCOUT copies only OUT, RESULTS and SHOTS back, never these.

set -eu

IMG=${1:?usage: SYNCIN.SH <image> [local-directory]}
EXTRA=${2:-}
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)

if [ -n "$EXTRA" ]; then
    [ -d "$EXTRA" ] || { echo "refusing: $EXTRA is not a directory" >&2; exit 1; }
    EXTRA=$(CDPATH= cd -- "$EXTRA" && pwd)
    if git -C "$ROOT" rev-parse --show-toplevel >/dev/null 2>&1; then
        TOP=$(git -C "$ROOT" rev-parse --show-toplevel)
        case "$EXTRA/" in
            "$TOP"/*)
                if ! git -C "$TOP" check-ignore -q "$EXTRA"; then
                    echo "refusing: $EXTRA is inside the repository and not ignored" >&2
                    exit 1
                fi ;;
        esac
    fi
fi

if command -v pgrep >/dev/null 2>&1; then
    if pgrep -f "qemu.*$(basename -- "$IMG")" >/dev/null 2>&1; then
        echo "refusing: a qemu process appears to have $IMG open" >&2
        exit 1
    fi
fi

OFF=$(python3 - "$IMG" <<'PY'
import sys, struct
b = open(sys.argv[1], "rb").read(1024 * 1024)
assert b[510:512] == b"\x55\xaa", "no MBR signature"
ptype = b[450]
lba = struct.unpack("<I", b[454:458])[0]
assert ptype in (0x06, 0x0B, 0x0C, 0x0E), "partition 1 type 0x%02X is not FAT" % ptype
off = lba * 512
boot = b[off:off + 512]
assert b"FAT" in boot[0x36:0x3F] or b"FAT" in boot[0x52:0x5B], "boot sector is not FAT"
# FAT32 clean-shutdown / no-error live in the FAT[1] entry
rsvd = struct.unpack("<H", boot[14:16])[0]
fat1 = struct.unpack("<I", b[off + rsvd * 512 + 4: off + rsvd * 512 + 8])[0]
assert fat1 & 0x08000000, "FAT32 clean-shutdown bit is clear; boot and shut down cleanly first"
assert fat1 & 0x04000000, "FAT32 no-hard-error bit is clear"
print(off)
PY
)

export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1 MTOOLSRC=/dev/null
IMAGE="$IMG@@$OFF"

echo "SYNCIN: checking the guest tree ..."
python3 "$ROOT/HOST/CHECK.PY" --image "$IMG"

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT

echo "SYNCIN: staging (LF -> CRLF for text) ..."
( cd "$ROOT/GUEST" && find . -type f | sed 's#^\./##' | while IFS= read -r f; do
    mkdir -p "$STAGE/$(dirname -- "$f")"
    case "$f" in
        *.C|*.CPP|*.H|*.DEF|*.LST|*.TXT|*.TSV|*.BAT|*.RC|MAKEFILE)
            sed 's/$/\r/' "$f" > "$STAGE/$f" ;;
        *)
            cp -- "$f" "$STAGE/$f" ;;
    esac
done )

{
    ( cd "$ROOT" && (git describe --always --dirty 2>/dev/null || echo "nogit") )
    ( cd "$STAGE" && find . -type f -exec sha256sum {} \; | sort | sha256sum | cut -d' ' -f1 )
} | sed 's/$/\r/' > "$STAGE/REV.TXT"

sed 's/$/\r/' "$ROOT/ROOT/MAKEALL.BAT" > "$STAGE/../MAKEALL.STAGED"

echo "SYNCIN: replacing C:\\W95T (keeping OUT and RESULTS) ..."
if mdir -i "$IMAGE" ::/W95T >/dev/null 2>&1; then
    mdir -b -i "$IMAGE" ::/W95T 2>/dev/null | while IFS= read -r path; do
        entry=$(basename -- "$path")
        case "$entry" in OUT|RESULTS|.|..|"") continue ;; esac
        mdeltree -i "$IMAGE" "::/W95T/$entry" >/dev/null 2>&1 \
            || mdel -i "$IMAGE" "::/W95T/$entry" >/dev/null 2>&1 || true
    done
else
    mmd -i "$IMAGE" ::/W95T
fi

for entry in "$STAGE"/*; do
    mcopy -s -m -o -i "$IMAGE" "$entry" ::/W95T/
done
mcopy -m -o -i "$IMAGE" "$STAGE/../MAKEALL.STAGED" ::/MAKEALL.BAT
rm -f "$STAGE/../MAKEALL.STAGED"

EXCLUDES="--exclude OUT --exclude RESULTS"
if [ -n "$EXTRA" ]; then
    echo "SYNCIN: copying the local files of $EXTRA ..."
    for entry in "$EXTRA"/*; do
        [ -e "$entry" ] || continue
        mcopy -s -m -o -i "$IMAGE" "$entry" ::/W95T/
        EXCLUDES="$EXCLUDES --exclude $(basename -- "$entry")"
    done
fi

echo "SYNCIN: verifying the read-back ..."
READBACK=$(mktemp -d)
mcopy -s -n -i "$IMAGE" ::/W95T "$READBACK/" >/dev/null 2>&1
# shellcheck disable=SC2086
if diff -r $EXCLUDES "$STAGE" "$READBACK/W95T" >/dev/null 2>&1; then
    echo "SYNCIN: OK"
else
    echo "SYNCIN: WARNING: read-back differs from what was staged" >&2
    # shellcheck disable=SC2086
    diff -r $EXCLUDES "$STAGE" "$READBACK/W95T" | head -20 >&2
fi
rm -rf "$READBACK"
sync
echo "SYNCIN: done. Boot Windows 95 and double-click C:\\MAKEALL.BAT."
