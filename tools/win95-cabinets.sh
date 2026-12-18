#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Takes Windows 95's cabinets from a Windows 95 disk image that keeps its
# CD's \WIN95 folder, as PC makers left it on C:.
#
#   tools/win95-cabinets.sh [--cd] IMAGE [OUTDIR]
#
# IMAGE is a raw hard disk image whose first partition starts at sector 63,
# as the W95T guest's does. It is only read. OUTDIR must be a directory git
# ignores: what it takes is Microsoft's and never leaves this machine.
#
# Without --cd, three cabinets for the local checks of the installer's
# cabinet reader (ADR-453), into OUTDIR (default local/f95/win95cab): MINI.CAB
# (MSZIP), WIN95_02.CAB and WIN95_03.CAB (Quantum, a folder going on from the
# first into the second). With --cd, every cabinet of Windows 95's own, MINI,
# PRECOPY1 and 2 and WIN95_02 on, into OUTDIR/WIN95 (default
# local/f95/win95cd), the folder a Windows 95 CD keeps them in, for Setup's
# local tests (ADR-459); the cabinets of IE4 and others beside them are left.
# Either way MANIFEST beside them holds the SHA-256 of each.
set -eu

cd_mode=0
if [ "${1:-}" = "--cd" ]; then
    cd_mode=1
    shift
fi
if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    sed -n '6,23p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
# mtools comes from opt/tools.
. "$root/tools/env.sh"
image=$1
if [ "$cd_mode" = 1 ]; then
    out=${2:-$root/local/f95/win95cd}
else
    out=${2:-$root/local/f95/win95cab}
fi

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
if [ "$cd_mode" = 1 ]; then
    cabinets=$(MTOOLS_SKIP_CHECK=1 mdir -b -i "$image@@32256" ::/WIN95 | sed 's#.*/##' |
        tr '[:lower:]' '[:upper:]' | grep -E '^(MINI|PRECOPY[0-9]|WIN95_[0-9]+)\.CAB$' | sort)
    folder="$out/WIN95"
else
    cabinets="MINI.CAB WIN95_02.CAB WIN95_03.CAB"
    folder="$out"
fi
if [ -z "$cabinets" ]; then
    echo "win95-cabinets: $image has no Windows 95 cabinets in \\WIN95" >&2
    exit 1
fi
mkdir -p "$folder"

for cabinet in $cabinets; do
    MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" "::/WIN95/$cabinet" "$folder/$cabinet"
done
(
    cd "$folder"
    # shellcheck disable=SC2086 # one name a word
    sha256sum $cabinets
) >"$out/MANIFEST"
echo "win95-cabinets: $folder holds $(wc -l <"$out/MANIFEST") cabinets"
