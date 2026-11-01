#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Takes Windows 95's own pictures from a Windows 95 disk image, for a local
# build that draws them (FOREVER95_WIN95_ASSETS, presets *-gui-win95).
#
#   tools/win95-assets.sh IMAGE [OUTDIR]
#
# IMAGE is a raw hard disk image with a FAT partition at sector 63, as the
# W95T guest's. It is only read. OUTDIR (default local/win95) must be a
# directory git ignores: the pictures are Microsoft's and never leave this
# machine. It receives USER.EXE, one .ico per system icon and MANIFEST, the
# SHA-256 of each.
set -eu

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    sed -n '7,15p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
# mtools comes from opt/tools.
. "$root/tools/env.sh"
image=$1
out=${2:-$root/local/win95}

if [ ! -f "$image" ]; then
    echo "win95-assets: no image $image" >&2
    exit 1
fi
out=$(realpath -m "$out")
if ! git -C "$root" check-ignore -q "$out/MANIFEST"; then
    echo "win95-assets: $out is not ignored by git; refusing to write Windows 95's files there" >&2
    exit 1
fi
mkdir -p "$out"

MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/USER.EXE "$out/USER.EXE"

# USER.EXE's group icons, by the number Windows 95 gives each.
for pair in exclamation:101 question:102 hand:103 asterisk:104; do
    name=${pair%%:*}
    group=${pair#*:}
    python3 -I "$root/tools/ne_resources.py" icon "$out/USER.EXE" "$group" "$out/$name.ico"
done

(cd "$out" && sha256sum USER.EXE hand.ico question.ico exclamation.ico asterisk.ico) >"$out/MANIFEST"
echo "win95-assets: wrote $out"
cat "$out/MANIFEST"
