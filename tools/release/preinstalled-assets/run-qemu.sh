#!/usr/bin/env bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Starts the preinstalled machine in QEMU: Forever95's desktop from its CD,
# with Windows' programs installed on its C:, which no run writes, so every
# start is a clean machine; and, with --d, a disk of the person's own as D:,
# kept from run to run and from release to release. README.txt beside it says
# what is on it. Local only: Windows' programs are on it.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
qemu=${QEMU:-qemu-system-i386}
run=${RUN_DIR:-$here}

usage()
{
    cat <<'EOF'
usage: run-qemu.sh [--d FILE] [--cd FILE] [--no-network] [--print]
                   [QEMU OPTION]...
  --d FILE    a disk of your own as D:, raw or .qcow2, kept: what is written to
              it stays
  --cd FILE   a CD in the second CD-ROM drive, F: (the machine's own CD is E:)
  --no-network
              leave the network card out of the machine
  --print     print the QEMU command instead of running it
Any other option goes to QEMU as it is (-full-screen, for one).
The window is SDL's where QEMU has one; -display gtk gives GTK's, which stands
still while a sound plays.
QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the machine other than
256 MB; SOUND=pa|pipewire|alsa|none picks the host's sound (pa by default);
RUN_DIR=PATH keeps serial.log and qmp.sock there instead of beside this script.
EOF
}

accelerator=()
# A card on a network of the machine's own, which reaches what the host does and nobody reaches.
network=(-netdev user,id=net0 -device rtl8139,netdev=net0,romfile=)
d_drive=()
second_cd=()
extra=()
print=no
window=ours
while [ $# -gt 0 ]; do
    case $1 in
        --kvm)
            accelerator=(-accel kvm)
            shift ;;
        --d)
            if [ $# -lt 2 ] || [ ! -f "$2" ]; then
                echo "run-qemu.sh: --d needs a disk image that exists" >&2
                exit 2
            fi
            format=raw
            case ${2,,} in
                *.qcow2) format=qcow2 ;;
            esac
            d_drive=(-drive "file=$(realpath "$2"),format=$format,if=ide,index=1")
            shift 2 ;;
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
        -display|-nographic|-vnc|-spice|--display|--nographic|--vnc|--spice)
            window=theirs
            extra+=("$1")
            shift ;;
        -h|--help)
            usage
            exit 0 ;;
        *)
            extra+=("$1")
            shift ;;
    esac
done

# A Sound Blaster 16, and the FM chip that such a card plays its music on: a
# device of its own in QEMU, adlib, which not every QEMU has.
sound=()
case ${SOUND:-pa} in
    none) ;;
    *)
        sound=(-audiodev "${SOUND:-pa},id=sound0" -device sb16,audiodev=sound0)
        if [[ $("$qemu" -device help 2>/dev/null) == *'name "adlib"'* ]]; then
            sound+=(-device adlib,audiodev=sound0)
        fi ;;
esac

# QEMU's usual window, GTK's, paints nothing while the Sound Blaster plays: SDL's
# is taken where this QEMU has one, unless an option says where the picture
# goes. SDL then gives the mouse's movements as they are: QEMU itself divides
# them by how much its window enlarges the picture.
sdl=()
display=()
if [ "$window" = ours ] &&
    [[ $'\n'$("$qemu" -display help 2>/dev/null)$'\n' == *$'\nsdl\n'* ]]; then
    sdl=(env "SDL_MOUSE_RELATIVE_SCALING=${SDL_MOUSE_RELATIVE_SCALING-0}"
        "SDL_MOUSE_RELATIVE_SPEED_SCALE=${SDL_MOUSE_RELATIVE_SPEED_SCALE-1}")
    display=(-display sdl)
fi

# QEMU leaves its monitor out once there is a -qmp: -monitor vc puts it back in
# its window, for README.txt's saved points.
command=(${sdl[@]+"${sdl[@]}"} "$qemu" ${accelerator[@]+"${accelerator[@]}"}
    -m "${MEMORY:-256}" -vga std ${display[@]+"${display[@]}"}
    -drive "file=$here/c.img,format=raw,if=ide,index=0,snapshot=on"
    ${d_drive[@]+"${d_drive[@]}"}
    -drive "file=$here/forever95.iso,format=raw,if=ide,index=2,media=cdrom,readonly=on"
    ${second_cd[@]+"${second_cd[@]}"}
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
