#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Choose the shell a Windows 95 disk image boots into, with mtools, no root
# required. NEVER run this while QEMU has the image open.
#
#   SHELL.SH <image> progman    Program Manager: no taskbar, so the work area
#                               is the whole screen and a minimized window is an
#                               icon on the desktop. It also sets MinOnRun=1 in
#                               PROGMAN.INI, so Program Manager is an icon while
#                               a program started from it runs and cannot take a
#                               probe's stray click or key.
#   SHELL.SH <image> explorer   back to the Windows 95 desktop and taskbar.
#
# SYSTEM.INI and PROGMAN.INI keep their CR LF line ends; each file is read back
# and compared after it is written.

set -eu

IMG=${1:?usage: SHELL.SH <image> progman|explorer}
CHOICE=${2:?usage: SHELL.SH <image> progman|explorer}
case "$CHOICE" in
    progman) SHELL_EXE=progman.exe ;;
    explorer) SHELL_EXE=Explorer.exe ;;
    *) echo "usage: SHELL.SH <image> progman|explorer" >&2; exit 2 ;;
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

export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1 MTOOLSRC=/dev/null
IMAGE="$IMG@@$OFF"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

mcopy -n -i "$IMAGE" ::/WINDOWS/SYSTEM.INI "$WORK/SYSTEM.INI"
mcopy -n -i "$IMAGE" ::/WINDOWS/PROGMAN.INI "$WORK/PROGMAN.INI"

python3 - "$WORK" "$SHELL_EXE" "$CHOICE" <<'PY'
import os, re, sys
work, shell, choice = sys.argv[1], sys.argv[2], sys.argv[3]

def load(name):
    data = open(os.path.join(work, name), "rb").read()
    assert b"\n" not in data.replace(b"\r\n", b""), "%s has a line end without CR" % name
    return data

def save(name, data):
    open(os.path.join(work, name + ".NEW"), "wb").write(data)

system = load("SYSTEM.INI")
lines = re.findall(rb"(?im)^shell=.*\r$", system)
assert len(lines) == 1, "SYSTEM.INI has %d shell= lines" % len(lines)
system = system.replace(lines[0], b"shell=" + shell.encode() + b"\r")
save("SYSTEM.INI", system)

manager = load("PROGMAN.INI")
manager = re.sub(rb"(?im)^MinOnRun=.*\r\n", b"", manager)
if choice == "progman":
    assert manager.count(b"[Settings]\r\n") == 1, "PROGMAN.INI has no [Settings]"
    manager = manager.replace(b"[Settings]\r\n", b"[Settings]\r\nMinOnRun=1\r\n")
save("PROGMAN.INI", manager)
PY

for f in SYSTEM.INI PROGMAN.INI; do
    mcopy -o -i "$IMAGE" "$WORK/$f.NEW" "::/WINDOWS/$f"
    mcopy -n -i "$IMAGE" "::/WINDOWS/$f" "$WORK/$f.BACK"
    cmp "$WORK/$f.NEW" "$WORK/$f.BACK"
done
echo "SHELL: $IMG now boots into $SHELL_EXE"
mtype -i "$IMAGE" ::/WINDOWS/SYSTEM.INI | tr -d '\r' | grep -i '^shell='
