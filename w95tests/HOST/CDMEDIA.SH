#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The two CD-ROM images Q77DRV's /media mode (Q77MED) asks for, one after the
# other, in the guest's empty CD-ROM drive: W95TCD1 and W95TCD2, plain ISO 9660
# with 8.3 names, each with a MEDIA.TXT of its own length and a DIR of files.
# Whoever drives the run puts them in over QMP when the probe's window says so
# (Q77 INSERT, then Q77 SWAP), and takes the second out at Q77 EJECT.
#
# usage: CDMEDIA.SH OUTDIR      (writes OUTDIR/W95TCD1.ISO and OUTDIR/W95TCD2.ISO)
set -eu
[ $# -eq 1 ] || { echo "usage: $0 OUTDIR" >&2; exit 2; }
out=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
make_one() # label media-text files...
{
    local label=$1 text=$2
    shift 2
    mkdir -p "$work/$label/DIR"
    printf '%s\r\n' "$text" > "$work/$label/MEDIA.TXT"
    for f in "$@"; do
        printf 'x\r\n' > "$work/$label/DIR/$f"
    done
    # A fixed date, so that the images are the same at every build.
    find "$work/$label" -exec touch -d '1995-08-24 12:00:00' {} +
    xorriso -as mkisofs -quiet -iso-level 1 -V "$label" -o "$out/$label.ISO" "$work/$label"
}
make_one W95TCD1 "W95TCD1 MEDIA" A.TXT B.TXT C.TXT
make_one W95TCD2 "W95TCD2 MEDIA IS LONGER" D.TXT E.TXT
