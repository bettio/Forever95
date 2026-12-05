#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Make a throwaway copy of a Windows 95 disk image show only what this
# project's shell shows, so that Explorer's pictures (run 9, the SHOTS Explorer
# modes) compare with ours pixel for pixel. With mtools, no root required.
# NEVER run this on the reference image itself, nor while QEMU has the image
# open.
#
#   PRUNE.SH <image> prune      the Start menu keeps Accessories (Calculator,
#                               Notepad, Paint, WordPad, an empty Games) and
#                               StartUp, as hand.shell's Start menu has; the
#                               Desktop, SendTo and Recent folders are emptied;
#                               ShellIconCache goes; C:\GAMES gets Windows NT
#                               4.0's games with their DLLs and C:\GALLERY the
#                               suite's GALLERY.EXE, as on hand.shell; the
#                               pictures of earlier runs leave C:\W95T\SHOTS;
#                               and C:\W95T\COPYB.TXT marks the copy, without
#                               which SHOTS /prune changes nothing.
#   PRUNE.SH <image> run CMD    WIN.INI's [windows] run= line becomes CMD (- to
#                               empty it), to start a program as the desktop
#                               comes up. run= takes no arguments.
#   PRUNE.SH <image> runlist LIST
#                               run= starts TSTRUNW, which takes its arguments
#                               from C:\W95T\TSTRUNW.TXT, written here: the
#                               list LISTS\LIST.LST into RESULTS\AUTO and
#                               RESULTS\LIST.TXT, as RUNAUTO LIST runs it.
#
# The registry's part (policies, the namespace's items, the printers, the
# shortcuts) is SHOTS /prune's, run in the guest under Program Manager.
# WIN.INI keeps its CR LF line ends and is read back after it is written.

set -eu

IMG=${1:?usage: PRUNE.SH <image> prune|run CMD}
WHAT=${2:?usage: PRUNE.SH <image> prune|run CMD}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

case "$IMG" in
    *-done.img)
        echo "refusing: $IMG looks like a finished reference image; prune a copy" >&2
        exit 1
        ;;
esac
if ps -eo comm=,args= | grep '^qemu-system' | grep -F -- "$(basename -- "$IMG")" >/dev/null; then
    echo "refusing: a qemu process appears to have $IMG open" >&2
    exit 1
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
rsvd = struct.unpack("<H", boot[14:16])[0]
fat1 = struct.unpack("<I", b[off + rsvd * 512 + 4: off + rsvd * 512 + 8])[0]
assert fat1 & 0x08000000, "FAT32 clean-shutdown bit is clear; boot and shut down cleanly first"
assert fat1 & 0x04000000, "FAT32 no-hard-error bit is clear"
print(off)
PY
)

export MTOOLS_SKIP_CHECK=1 MTOOLSRC=/dev/null
IMAGE="$IMG@@$OFF"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# Everything in a folder but the names given, deleted; hidden and read-only entries included.
keep_only() {
    folder=$1
    shift
    mdir -i "$IMAGE" -a -b "::/$folder" 2>/dev/null | while IFS= read -r entry; do
        name=${entry%/}
        name=${name##*/}
        keep=0
        for wanted in "$@"; do
            [ "$name" = "$wanted" ] && keep=1
        done
        [ "$keep" = 1 ] && continue
        case "$entry" in
            */)
                mdeltree -i "$IMAGE" "::/$folder/$name"
                echo "PRUNE: removed ::/$folder/$name/"
                ;;
            *)
                mattrib -i "$IMAGE" -r -h -s "::/$folder/$name"
                mdel -i "$IMAGE" "::/$folder/$name"
                echo "PRUNE: removed ::/$folder/$name"
                ;;
        esac
    done
}

put() {
    source=$1
    target=$2
    if [ ! -f "$source" ]; then
        echo "PRUNE: $source is missing" >&2
        exit 1
    fi
    mcopy -o -i "$IMAGE" "$source" "::/$target"
    mcopy -n -i "$IMAGE" "::/$target" "$WORK/back"
    cmp "$source" "$WORK/back"
    echo "PRUNE: put ::/$target"
}

case "$WHAT" in
    prune)
        keep_only "WINDOWS/Start Menu/Programs" Accessories StartUp
        keep_only "WINDOWS/Start Menu/Programs/Accessories" Calculator.lnk Notepad.lnk Paint.lnk \
            WordPad.lnk Games
        keep_only "WINDOWS/Start Menu/Programs/Accessories/Games"
        keep_only "WINDOWS/Start Menu/Programs/StartUp"
        keep_only "WINDOWS/Desktop"
        keep_only "WINDOWS/SendTo"
        keep_only "WINDOWS/Recent"
        if mdir -i "$IMAGE" -a -b ::/WINDOWS/ShellIconCache >/dev/null 2>&1; then
            mattrib -i "$IMAGE" -r -h -s ::/WINDOWS/ShellIconCache
            mdel -i "$IMAGE" ::/WINDOWS/ShellIconCache
            echo "PRUNE: removed ::/WINDOWS/ShellIconCache"
        fi
        mmd -i "$IMAGE" ::/GAMES 2>/dev/null || true
        for f in FREECELL.EXE WINMINE.EXE SOL.EXE CARDS.DLL; do
            put "$ROOT/local/apps/nt4/$f" "GAMES/$f"
        done
        put "$ROOT/local/sys/MSVCRT40.DLL" GAMES/MSVCRT.DLL
        mmd -i "$IMAGE" ::/GALLERY 2>/dev/null || true
        put "$ROOT/w95tests/REF/OSR2/BIN/GALLERY.EXE" GALLERY/GALLERY.EXE
        mdel -i "$IMAGE" "::/W95T/SHOTS/*.BMP" 2>/dev/null || true
        printf 'Copy B of run 9: Explorer pruned to what our shell shows.\r\n' > "$WORK/COPYB.TXT"
        put "$WORK/COPYB.TXT" W95T/COPYB.TXT
        echo "PRUNE: $IMG pruned"
        ;;
    run|runlist)
        if [ "$WHAT" = runlist ]; then
            LIST=${3:?usage: PRUNE.SH <image> runlist LIST}
            case "$LIST" in
                *[!A-Za-z0-9]*)
                    echo "PRUNE: a list's name is letters and digits" >&2
                    exit 2
                    ;;
            esac
            printf 'LISTS\\%s.LST RESULTS\\AUTO RESULTS\\%s.TXT\r\n' "$LIST" "$LIST" > "$WORK/TSTRUNW.TXT"
            put "$WORK/TSTRUNW.TXT" W95T/TSTRUNW.TXT
            COMMAND='C:\W95T\OUT\BIN\TSTRUNW.EXE'
        else
            COMMAND=${3:?usage: PRUNE.SH <image> run CMD}
            [ "$COMMAND" = "-" ] && COMMAND=
        fi
        mcopy -n -i "$IMAGE" ::/WINDOWS/WIN.INI "$WORK/WIN.INI"
        python3 - "$WORK" "$COMMAND" <<'PY'
import os, re, sys
work, command = sys.argv[1], sys.argv[2]
data = open(os.path.join(work, "WIN.INI"), "rb").read()
assert b"\n" not in data.replace(b"\r\n", b""), "WIN.INI has a line end without CR"
section = re.search(rb"(?ims)^\[windows\]\r\n(.*?)(?=^\[|\Z)", data)
assert section, "WIN.INI has no [windows]"
body = section.group(1)
lines = re.findall(rb"(?im)^run=.*\r\n", body)
assert len(lines) <= 1, "WIN.INI's [windows] has %d run= lines" % len(lines)
new = b"run=" + command.encode() + b"\r\n"
body = body.replace(lines[0], new) if lines else new + body
data = data[:section.start(1)] + body + data[section.end(1):]
open(os.path.join(work, "WIN.INI.NEW"), "wb").write(data)
PY
        mcopy -o -i "$IMAGE" "$WORK/WIN.INI.NEW" ::/WINDOWS/WIN.INI
        mcopy -n -i "$IMAGE" ::/WINDOWS/WIN.INI "$WORK/WIN.INI.BACK"
        cmp "$WORK/WIN.INI.NEW" "$WORK/WIN.INI.BACK"
        echo "PRUNE: WIN.INI run=$COMMAND"
        ;;
    *)
        echo "usage: PRUNE.SH <image> prune|run CMD|runlist LIST" >&2
        exit 2
        ;;
esac
