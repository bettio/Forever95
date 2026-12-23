#!/usr/bin/env bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Starts Forever95's live CD in QEMU: a PC with no hard disk that boots the CD,
# whose C: is in memory, so nothing outlives the run. README.txt beside it
# says what is on it.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
qemu=${QEMU:-qemu-system-i386}
run=${RUN_DIR:-$here}

usage()
{
    cat <<'EOF'
usage: run-qemu.sh [--cd FILE] [--no-network] [--print] [QEMU OPTION]...
  --cd FILE   another CD in the second CD-ROM drive
  --no-network
              leave the network card out of the machine
  --print     print the QEMU command instead of running it
Any other option goes to QEMU as it is (-display sdl, for one).
QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the PC other than
256 MB; SOUND=pa|pipewire|alsa|none picks the host's sound (pa by default);
RUN_DIR=PATH keeps serial.log and qmp.sock there instead of beside this script.
EOF
}

accelerator=()
# A card on a network of the machine's own, which reaches what the host does and nobody reaches.
network=(-netdev user,id=net0 -device rtl8139,netdev=net0,romfile=)
second_cd=()
extra=()
print=no
while [ $# -gt 0 ]; do
    case $1 in
        --kvm)
            accelerator=(-accel kvm)
            shift ;;
        --cd)
            if [ $# -lt 2 ] || [ ! -f "$2" ]; then
                echo "run-qemu.sh: --cd needs a CD image that exists" >&2
                exit 2
            fi
            second_cd=(-drive "file=$(realpath "$2"),format=raw,if=ide,index=3,media=cdrom,readonly=on")
            shift 2 ;;
        --no-network)
            network=(-nic none)
            shift ;;
        --print)
            print=yes
            shift ;;
        -h|--help)
            usage
            exit 0 ;;
        *)
            extra+=("$1")
            shift ;;
    esac
done

sound=()
case ${SOUND:-pa} in
    none) ;;
    *) sound=(-audiodev "${SOUND:-pa},id=sound0" -device sb16,audiodev=sound0) ;;
esac

# QEMU leaves its monitor out once there is a -qmp: -monitor vc puts it back in
# its window, for README.txt's saved points. They need a disk to go to, and the
# PC has none: QEMU gets one the PC does not see, in a temporary file.
command=("$qemu" ${accelerator[@]+"${accelerator[@]}"}
    -m "${MEMORY:-256}" -vga std
    -drive "file=$here/forever95-live.iso,format=raw,if=ide,index=2,media=cdrom,readonly=on"
    ${second_cd[@]+"${second_cd[@]}"}
    -drive "if=none,file=null-co://,format=raw,snapshot=on"
    -boot d
    ${sound[@]+"${sound[@]}"}
    "${network[@]}"
    -chardev "stdio,id=serial0,logfile=$run/serial.log" -serial chardev:serial0
    -qmp "unix:$run/qmp.sock,server=on,wait=off" -monitor vc
    ${extra[@]+"${extra[@]}"})

if [ "$print" = yes ]; then
    printf '%q ' "${command[@]}"
    printf '\n'
    exit 0
fi
exec "${command[@]}"
