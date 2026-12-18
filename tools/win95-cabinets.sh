#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Takes three of Windows 95's cabinets from a Windows 95 disk image that
# keeps its CD's \WIN95 folder, as PC makers left it on C:, for the local
# checks of the installer's cabinet reader (ADR-453).
#
#   tools/win95-cabinets.sh IMAGE [OUTDIR]
#
# IMAGE is a raw hard disk image whose first partition starts at sector 63,
# as the W95T guest's does. It is only read. OUTDIR (default
# local/f95/win95cab) must be a directory git ignores: what it takes is
# Microsoft's and never leaves this machine. It receives MINI.CAB (MSZIP),
# WIN95_02.CAB and WIN95_03.CAB (Quantum, a folder going on from the first
# into the second), and MANIFEST, the SHA-256 of each.
set -eu

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    sed -n '6,17p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
# mtools comes from opt/tools.
. "$root/tools/env.sh"
image=$1
out=${2:-$root/local/f95/win95cab}

if [ ! -f "$image" ]; then
    echo "win95-cabinets: no image $image" >&2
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
    echo "win95-cabinets: $out is not ignored by git; refusing to write Windows 95's files there" >&2
    exit 1
fi
mkdir -p "$out"

for cabinet in MINI.CAB WIN95_02.CAB WIN95_03.CAB; do
    MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" "::/WIN95/$cabinet" "$out/$cabinet"
done
(
    cd "$out"
    sha256sum MINI.CAB WIN95_02.CAB WIN95_03.CAB
) >"$out/MANIFEST"
echo "win95-cabinets: $out holds $(wc -l <"$out/MANIFEST") cabinets"
