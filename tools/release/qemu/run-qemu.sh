#!/usr/bin/env bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Boots Forever95 in QEMU straight into one program, given as its .EXE or .COM
# file or as a folder holding one: README.txt beside it says how. The kernel
# and the modules a boot needs are in boot/, MODULES.TXT naming each as the
# kernel finds it; the program, the DLLs of its folder and any other file named
# join them, each linked under a short name in a scratch folder, since the
# kernel takes at most 255 bytes of a module's line and no comma or space in
# it. The blank C: is never written: every start is a clean machine.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
qemu=${QEMU:-qemu-system-i386}
run=${RUN_DIR:-$here}

usage()
{
    cat <<'EOF'
usage: run-qemu.sh [OPTION]... PROGRAM [FILE]... [-- ARGUMENT...]
PROGRAM is an .EXE or .COM file, or a folder holding one, whose DLLs come
with it; each FILE is another file the program loads (a DLL); the ARGUMENTs
go to the program.
  --cd FILE   a CD in the CD-ROM drive (D:)
  --list      list the folders under local/ that hold a program
  --messages  show Forever95's messages as it starts, not its small window
  --no-network
              leave the network card out of the machine
  --port PORT let this computer reach the machine's PORT, at 127.0.0.1:PORT
  --setting NAME=VALUE
              one of Forever95's own options, a line in SYSTEM.INI's section
              [Forever95]; once for each. README.txt has their names
  --print     print the QEMU command instead of running it
Any other option before PROGRAM goes to QEMU as it is (-full-screen, for one).
The window is SDL's where QEMU has one; -display gtk gives GTK's, which stands
still while a sound plays.
QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the machine other than
256 MB; SOUND=pa|pipewire|alsa|none picks the host's sound (pa by default);
RUN_DIR=PATH keeps serial.log and qmp.sock there instead of beside this script.
EOF
}

is_program()
{
    case ${1,,} in
        *.exe|*.com) [ -f "$1" ] ;;
        *) return 1 ;;
    esac
}

accelerator=()
# A card on a network of the machine's own, which reaches what the host does and nobody reaches.
network=(-netdev user,id=net0 -device rtl8139,netdev=net0,romfile=)
cd_drive=()
qemu_options=()
program=""
files=()
arguments=()
print=no
window=ours
settings=""
kernel_words="exit=qemu"
while [ $# -gt 0 ]; do
    if [ -n "$program" ]; then
        if [ "$1" = -- ]; then
            shift
            arguments=("$@")
            break
        fi
        files+=("$1")
        shift
        continue
    fi
    case $1 in
        --kvm)
            accelerator=(-accel kvm)
            shift ;;
        --cd)
            if [ $# -lt 2 ] || [ ! -f "$2" ]; then
                echo "run-qemu.sh: --cd needs a CD image that exists" >&2
                exit 2
            fi
            cd_drive=(-drive "file=$(realpath "$2"),format=raw,if=ide,index=2,media=cdrom,readonly=on")
            shift 2 ;;
        --list)
            if [ -d "$here/local" ]; then
                find "$here/local" -type f \( -iname '*.exe' -o -iname '*.com' \) -printf '%h\n' |
                    sort -u | sed "s|^$here/||"
            fi
            exit 0 ;;
        --messages)
            kernel_words="exit=qemu messages"
            shift ;;
        --no-network)
            network=(-nic none)
            shift ;;
        --port)
            if [[ ! ${2:-} =~ ^[1-9][0-9]{0,4}$ ]] || [ "$2" -gt 65535 ]; then
                echo "run-qemu.sh: --port needs a port's number" >&2
                exit 2
            fi
            network[1]+=",hostfwd=tcp:127.0.0.1:$2-:$2"
            shift 2 ;;
        --setting)
            if [[ ${2:-} != ?*=* ]]; then
                echo "run-qemu.sh: --setting needs NAME=VALUE" >&2
                exit 2
            fi
            settings+=$2$'\r\n'
            shift 2 ;;
        --print)
            print=yes
            shift ;;
        -display|-nographic|-vnc|-spice|--display|--nographic|--vnc|--spice)
            window=theirs
            qemu_options+=("$1")
            shift ;;
        -h|--help)
            usage
            exit 0 ;;
        *)
            if [ -d "$1" ] || is_program "$1"; then
                program=$1
            else
                qemu_options+=("$1")
            fi
            shift ;;
    esac
done
if [ -z "$program" ]; then
    usage >&2
    exit 2
fi

# A folder brings its one program and its DLLs; a file brings itself.
if [ -d "$program" ]; then
    folder=$program
    found=()
    while IFS= read -r -d '' file; do
        found+=("$file")
    done < <(find "$folder" -maxdepth 1 -type f \( -iname '*.exe' -o -iname '*.com' \) -print0 | sort -z)
    if [ ${#found[@]} -ne 1 ]; then
        echo "run-qemu.sh: $folder holds ${#found[@]} programs; name one of them" >&2
        printf '  %s\n' ${found[@]+"${found[@]}"} >&2
        exit 2
    fi
    program=${found[0]}
    while IFS= read -r -d '' file; do
        files+=("$file")
    done < <(find "$folder" -maxdepth 1 -type f \( -iname '*.dll' -o -iname '*.drv' \) -print0 | sort -z)
fi
for file in ${files[@]+"${files[@]}"}; do
    if [ ! -f "$file" ]; then
        echo "run-qemu.sh: no file $file" >&2
        exit 2
    fi
done

scratch=$(mktemp -d "${TMPDIR:-/tmp}/forever95.XXXXXX")
trap 'rm -rf "$scratch"' EXIT

ln -s "$here/boot/forever95.elf" "$scratch/k"
name=$(basename "$program")
# The program's name, then its arguments: INIT starts what SYSTEM.INI's shell names.
printf '[boot]\r\nshell=%s%s\r\n' "$name" "${arguments[*]+ ${arguments[*]}}" > "$scratch/SYSTEM.INI"
if [ -n "$settings" ]; then
    printf '\r\n[Forever95]\r\n%s' "$settings" >> "$scratch/SYSTEM.INI"
fi

modules=()
taken=" ${name^^} SYSTEM.INI "
count=0
add_module()
{
    count=$((count + 1))
    ln -s "$(realpath "$1")" "$scratch/$count"
    modules+=("$scratch/$count $2")
}
add_module "$program" "$name"
for file in ${files[@]+"${files[@]}"}; do
    file_name=$(basename "$file")
    add_module "$file" "$file_name"
    taken+="${file_name^^} "
done
while read -r file words; do
    [ -n "$file" ] || continue
    last=${words##* }
    case $taken in
        *" ${last^^} "*) continue ;;
    esac
    add_module "$here/boot/$file" "$words"
done < "$here/boot/MODULES.TXT"
modules+=("$scratch/SYSTEM.INI SYSTEM.INI")
initrd=$(IFS=,; printf '%s' "${modules[*]}")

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
    -kernel "$scratch/k" -append "$kernel_words" -initrd "$initrd"
    -drive "file=$here/c.img,format=raw,if=ide,index=0,snapshot=on"
    ${cd_drive[@]+"${cd_drive[@]}"}
    ${sound[@]+"${sound[@]}"}
    "${network[@]}"
    -chardev "stdio,id=serial0,logfile=$run/serial.log" -serial chardev:serial0
    -qmp "unix:$run/qmp.sock,server=on,wait=off" -monitor vc
    ${qemu_options[@]+"${qemu_options[@]}"})

if [ "$print" = yes ]; then
    printf '%q ' "${command[@]}"
    printf '\n'
    printf '# SYSTEM.INI: %s\n' "$(tr -d '\r' < "$scratch/SYSTEM.INI" | tr '\n' ' ')"
    exit 0
fi
"${command[@]}"
