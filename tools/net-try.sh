#!/usr/bin/env bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Tries Forever95's network, in a machine in QEMU with no window:
#
#   net-try.sh fetch info.cern.ch    Forever95 looks the name up, asks the web
#                                    server there for its page and shows how it
#                                    begins; HOST may have :PORT and /PATH
#   net-try.sh answer                Forever95 waits for a call: nc 127.0.0.1 2323
#                                    from another terminal, whose every line comes
#                                    back; Ctrl+C here ends it
#
# The machine is on a network that QEMU makes for it alone (user networking):
# it reaches what this computer reaches, and nobody reaches it, but for
# answer's port, on this computer only. PORT=N takes another port here;
# TREE=DIR another build tree than the first that has what it needs, which it
# builds where none has; QEMU=PATH another QEMU. The whole log stays in LOG,
# forever95-net-try.log in the temporary folder unless given. It ends with 0
# when a page came, or once calls were answered.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
log=${LOG:-${TMPDIR:-/tmp}/forever95-net-try.log}
port=${PORT:-2323}

usage()
{
    sed -n '6,22s/^# \{0,1\}//p' "${BASH_SOURCE[0]}" >&2
    exit 2
}

case ${1:-} in
    fetch) [ $# -eq 2 ] || usage ;;
    answer) [ $# -eq 1 ] || usage ;;
    *) usage ;;
esac
what="$*"

# shellcheck source=tools/env.sh
. "$root/tools/env.sh"

modules=(systems/nettry/START.LST components/boot/{rtl8139,tcpip,nettry}.elf)
built()
{
    for file in forever95.elf "${modules[@]}"; do
        [ -f "$1/$file" ] || return 1
    done
}
if [ -n "${TREE:-}" ]; then
    trees=("$TREE")
else
    trees=("$root/build" "$root"/build-*)
fi
tree=""
for candidate in "${trees[@]}"; do
    if built "$candidate"; then
        tree=$candidate
        break
    fi
done
for candidate in "${trees[@]}"; do
    if [ -z "$tree" ] && [ -f "$candidate/build.ninja" ]; then
        echo "Building what it needs in $candidate first: a minute or two."
        if ! cmake --build "$candidate" --target net-try > "$log" 2>&1 || ! built "$candidate"; then
            echo "net-try.sh: that failed, as $log says" >&2
            exit 2
        fi
        tree=$candidate
    fi
done
if [ -z "$tree" ]; then
    echo "net-try.sh: no build tree in ${trees[*]}: README.md says how to make one" >&2
    exit 2
fi

scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir "$scratch/no-plugins"
printf '%s\n' "$what" > "$scratch/NETTRY.TXT"

# The kernel takes no comma or space in a module's path, nor a long one: they are links here.
initrd="NETTRY.TXT NETTRY.TXT"
ln -s "$(realpath "$tree/forever95.elf")" "$scratch/kernel"
for file in "${modules[@]}"; do
    name=$(basename "$file")
    ln -s "$(realpath "$tree/$file")" "$scratch/$name"
    initrd+=",$name $name"
done

network=user,id=net0
if [ "$what" = answer ]; then
    network+=",hostfwd=tcp:127.0.0.1:$port-:2323"
    echo "Once it waits, in another terminal: nc 127.0.0.1 $port. Ctrl+C here ends it."
fi

# What the network's processes say, one's own lines without its name, and what must not happen.
show()
{
    sed -u -n -E \
        -e '/^COMPONENT_OUT: tcpip: \[/d' \
        -e 's/^COMPONENT_OUT: nettry: \|/   /p' \
        -e 's/^COMPONENT_OUT: nettry: //p' \
        -e 's/^COMPONENT_OUT: ((rtl8139|tcpip): )/\1/p' \
        -e '/^(PANIC|CPU_EXCEPTION|COMPONENT: .* (failed|refused|left))/p'
}

# Ctrl+C is for the machine; the last words here are this script's.
trap 'echo' INT
(cd "$scratch" && QEMU_MODULE_DIR=$scratch/no-plugins exec "${QEMU:-qemu-system-i386}" \
    -kernel kernel -append exit=qemu -initrd "$initrd" \
    -m 64 -display none -audio none -no-reboot \
    -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    -netdev "$network" -device rtl8139,netdev=net0,romfile= \
    -serial stdio < /dev/null) | sed -u 's/\r$//' | tee "$log" | show || true
echo "The whole log is in $log"

# QEMU ends with a status of the machine's own: the log says whether it went well.
case $what in
    answer) grep -q '^COMPONENT_OUT: nettry: waiting for a call' "$log" ;;
    *) grep -q '^COMPONENT_OUT: nettry: [0-9]* bytes in ' "$log" ;;
esac
