#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Takes a Windows 95 installation from a Windows 95 disk image, for the
# local tests in which Setup takes over a Windows 95 machine (ADR-459):
# C:\WINDOWS and C:\Program Files, whole, with their long names.
#
#   tools/win95-machine.sh IMAGE [OUTDIR]
#
# IMAGE is a raw hard disk image whose first partition starts at sector 63,
# as the W95T guest's does. It is only read. OUTDIR (default
# local/f95/win95machine) must be a directory git ignores: what it takes is
# Microsoft's and never leaves this machine. It receives WINDOWS and
# "Program Files", and MANIFEST, the SHA-256 of every file.
set -eu

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    sed -n '6,17p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
# mtools comes from opt/tools.
. "$root/tools/env.sh"
image=$1
out=${2:-$root/local/f95/win95machine}

if [ ! -f "$image" ]; then
    echo "win95-machine: no image $image" >&2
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
    echo "win95-machine: $out is not ignored by git; refusing to write Windows 95's files there" >&2
    exit 1
fi
rm -rf "$out"
mkdir -p "$out"

for folder in WINDOWS "Program Files"; do
    MTOOLS_SKIP_CHECK=1 mcopy -s -n -i "$image@@32256" "::/$folder" "$out/"
done
(
    cd "$out"
    find WINDOWS "Program Files" -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum
) >"$out/MANIFEST"
echo "win95-machine: $out holds $(wc -l <"$out/MANIFEST") files, $(du -sh "$out" | cut -f1)"
