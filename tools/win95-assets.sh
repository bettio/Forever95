#!/bin/bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Takes Windows 95's own pictures, fonts and about box from a Windows 95 disk
# image, for a local build that shows them (FOREVER95_WIN95_ASSETS, presets
# *-gui-win95).
#
#   tools/win95-assets.sh IMAGE [OUTDIR]
#
# IMAGE is a raw hard disk image with a FAT partition at sector 63, as the
# W95T guest's. It is only read. OUTDIR (default local/win95) must be a
# directory git ignores: what it takes is Microsoft's and never leaves this
# machine. It receives USER.EXE, one .ico per system icon, one .cur per
# system cursor in cursors/, and MANIFEST, the SHA-256 of each; fonts/: the
# raster font files Windows 95 loads and their own MANIFEST; shell32/:
# SHELL32.DLL and REGISTRY, what the about box says, and theirs; console/:
# WINOA386.MOD, the console window's toolbar pictures and icon taken from it,
# and theirs; shell/: EXPLORER.EXE and the shell's pictures taken from it and
# from SHELL32.DLL, and theirs; comdlg32/: COMDLG32.DLL, whose sentences
# our COMDLG32 shows, and its; and desk/: Display Properties' icon, words,
# monitor and patterns, and theirs.
set -eu

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    sed -n '6,18p' "$0" | sed 's/^# \{0,1\}//'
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

# USER.EXE's group icons and group cursors, by the number Windows 95 gives
# each: they are the pictures LoadIconA and LoadCursorA answer with (Q37ICON
# system, every checksum). The application's and the logo's carry a 16x16
# picture too.
icons="application:100 exclamation:101 question:102 hand:103 asterisk:104 winlogo:105"
for pair in $icons; do
    name=${pair%%:*}
    group=${pair#*:}
    python3 -I "$root/tools/ne_resources.py" icons "$out/USER.EXE" "$group" "$out/$name.ico"
done
cursors="arrow:100 ibeam:101 wait:102 cross:103 up:104 sizenwse:105 sizenesw:106 sizewe:107"
cursors="$cursors sizens:108 sizeall:109 no:110 appstart:111 help:112"
mkdir -p "$out/cursors"
for pair in $cursors; do
    name=${pair%%:*}
    group=${pair#*:}
    python3 -I "$root/tools/ne_resources.py" cursor "$out/USER.EXE" "$group" "$out/cursors/$name.cur"
done

(
    cd "$out"
    sha256sum USER.EXE
    for pair in $icons; do sha256sum "${pair%%:*}.ico"; done
    for pair in $cursors; do sha256sum "cursors/${pair%%:*}.cur"; done
) >"$out/MANIFEST"

# The raster fonts, as tools/font_table.py lists them in the order Windows 95
# loads them; the build converts them and draws text in them (ADR-144).
fonts="VGASYS VGAFIX VGAOEM DOSAPP SERIFE SSERIFE COURE SYMBOLE SMALLE"
mkdir -p "$out/fonts"
for name in $fonts; do
    MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" "::/WINDOWS/FONTS/$name.FON" \
        "$out/fonts/$name.FON"
done
(cd "$out/fonts" && for name in $fonts; do sha256sum "$name.FON"; done) >"$out/fonts/MANIFEST"

# The about box (tools/shell32_about.py): SHELL32.DLL, whose template and
# strings say most of it, and the three values of the registry Windows 95
# fills it with, which are all that is taken from the registry.
mkdir -p "$out/shell32"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/SHELL32.DLL \
    "$out/shell32/SHELL32.DLL"
registry=$(mktemp -d)
trap 'rm -rf "$registry"' EXIT
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM.DAT "$registry/SYSTEM.DAT"
python3 -I "$root/tools/shell32_about.py" registry "$registry/SYSTEM.DAT" "$out/shell32/REGISTRY"
(cd "$out/shell32" && sha256sum SHELL32.DLL REGISTRY) >"$out/shell32/MANIFEST"

# The console window's own pictures (programs/console): WINOLDAP's toolbar
# strip, BITMAP 5's eight 16-pixel pictures, and the icon its caption shows,
# GROUP_ICON 2, the MS-DOS logo (K01; group 1 is an MS-DOS window).
mkdir -p "$out/console"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/WINOA386.MOD \
    "$out/console/WINOA386.MOD"
python3 -I "$root/tools/ne_resources.py" bitmap "$out/console/WINOA386.MOD" 5 \
    "$out/console/toolbar.bmp"
python3 -I "$root/tools/ne_resources.py" icons "$out/console/WINOA386.MOD" 2 \
    "$out/console/console.ico"
(cd "$out/console" && sha256sum WINOA386.MOD toolbar.bmp console.ico) >"$out/console/MANIFEST"
# The shell's pictures (programs/shell): My Computer's, Explorer's first
# icon group (100); SHELL32's for the Recycle Bin, empty (32) and full (33), the Start
# menu's rows (20-22, 24, 25, 28), the folders and documents of its cascades
# (4, 1), Settings' Taskbar (40), the arrow a shortcut's picture has (30), the
# open folder (5), the hard disk (9) and the batch files (153) the folder windows
# show, and the Desktop (35) and Network Neighborhood (18) the folder box's tree shows; and
# Explorer's Start button logo and Start menu banner, BITMAPs 143 and 157
# (tools/pe_resources.py); and the folder windows' toolbar pictures, COMCTL32's
# standard and view strips (BITMAPs 120 and 124) side by side.
mkdir -p "$out/shell"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/EXPLORER.EXE "$out/shell/EXPLORER.EXE"
python3 -I "$root/tools/pe_resources.py" icons "$out/shell/EXPLORER.EXE" 100 "$out/shell/computer.ico"
shell_icons="bin:32 programs:20 documents:21 settings:22 help:24 run:25 shutdown:28 folder:4"
shell_icons="$shell_icons document:1 taskbar:40 binfull:33 link:30 folder_open:5 drive:9"
shell_icons="$shell_icons desktop:35 network:18 batch:153"
for pair in $shell_icons; do
    python3 -I "$root/tools/pe_resources.py" icons "$out/shell32/SHELL32.DLL" "${pair#*:}" \
        "$out/shell/${pair%%:*}.ico"
done
python3 -I "$root/tools/pe_resources.py" bitmap "$out/shell/EXPLORER.EXE" 143 "$out/shell/logo.bmp"
python3 -I "$root/tools/pe_resources.py" bitmap "$out/shell/EXPLORER.EXE" 157 "$out/shell/banner.bmp"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/COMCTL32.DLL \
    "$registry/COMCTL32.DLL"
python3 -I "$root/tools/pe_resources.py" strip "$registry/COMCTL32.DLL" "$out/shell/toolbar.bmp" \
    120 124
(
    cd "$out/shell"
    sha256sum EXPLORER.EXE computer.ico
    for pair in $shell_icons; do sha256sum "${pair%%:*}.ico"; done
    sha256sum logo.bmp banner.bmp toolbar.bmp
) >"$out/shell/MANIFEST"

# COMDLG32's sentences (programs/comdlg32/strings.txt), which a local build
# takes from the string table of Windows 95's own (tools/shell_helps.py), and
# the Open box's toolbar pictures, COMCTL32's view strip (BITMAP 124).
mkdir -p "$out/comdlg32"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/COMDLG32.DLL \
    "$out/comdlg32/COMDLG32.DLL"
python3 -I "$root/tools/pe_resources.py" strip "$registry/COMCTL32.DLL" \
    "$out/comdlg32/toolbar.bmp" 124
(cd "$out/comdlg32" && sha256sum COMDLG32.DLL toolbar.bmp) >"$out/comdlg32/MANIFEST"

# Display Properties' pictures and words (programs/desk): DESK.CPL's icon
# (group 100), name and comment; DESKCP16.DLL's sentences (tools/shell_helps.py)
# and its monitor, BITMAP 1250, its yellow surround made the dialog's grey; and
# CONTROL.INI, whose [Patterns] are Windows 95's nineteen.
mkdir -p "$out/desk"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/DESK.CPL "$out/desk/DESK.CPL"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/SYSTEM/DESKCP16.DLL \
    "$out/desk/DESKCP16.DLL"
MTOOLS_SKIP_CHECK=1 mcopy -o -n -i "$image@@32256" ::/WINDOWS/CONTROL.INI "$out/desk/CONTROL.INI"
python3 -I "$root/tools/pe_resources.py" icons "$out/desk/DESK.CPL" 100 "$out/desk/display.ico"
python3 -I "$root/tools/ne_resources.py" bitmap "$out/desk/DESKCP16.DLL" 1250 \
    "$out/desk/monitor.bmp" C0C0C0
(
    cd "$out/desk"
    sha256sum DESK.CPL DESKCP16.DLL CONTROL.INI display.ico monitor.bmp
) >"$out/desk/MANIFEST"

echo "win95-assets: wrote $out"
cat "$out/MANIFEST" "$out/fonts/MANIFEST" "$out/shell32/MANIFEST" "$out/console/MANIFEST" \
    "$out/shell/MANIFEST" "$out/comdlg32/MANIFEST" "$out/desk/MANIFEST"
