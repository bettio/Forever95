#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Installs qemu-system-i386, grub-mkrescue, xorriso and mtools into
# $PROJECT_ROOT/opt/tools without root, by extracting distribution packages,
# and Open Watcom 2.0 into $PROJECT_ROOT/opt/watcom.
#
# Package paths are resolved from the archive index at run time rather than
# hardcoded, so the script keeps working as the host distribution moves on.
# Open Watcom is the opposite: one snapshot, pinned by its digest, because the
# 16-bit test programs it builds are held to their bytes.

set -eu

PROJECT_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TOOLS_DIR="${TOOLS_DIR:-$PROJECT_ROOT/opt/tools}"
CACHE_DIR="${CACHE_DIR:-$PROJECT_ROOT/opt/.cache-tools}"
MIRROR="${MIRROR:-http://archive.ubuntu.com/ubuntu}"

PACKAGES="${PACKAGES:-qemu-system-x86 grub-common grub2-common grub-pc-bin xorriso libisoburn1t64 libisofs6t64 libburn4t64 libefiboot1t64 libefivar1t64 mtools}"

# Open Watcom builds the 16-bit Windows test programs and nothing else: the
# kernel, the VM hosts and the DLLs never need it. Only its Linux tools, its
# headers and its 16-bit libraries are unpacked.
WATCOM_DIR="${WATCOM_DIR:-$PROJECT_ROOT/opt/watcom}"
WATCOM_URL="https://github.com/open-watcom/open-watcom-v2/releases/download/2026-12-05-Build/ow-snapshot.tar.xz"
WATCOM_SHA256="04dad87fb4193e697cdfb6ad3a32c92c8ea58ae1e4aa2dddddfedd52b25753d5"
WATCOM_PARTS="./binl64 ./h ./lib286 ./license.txt ./readme.txt"

log() {
    printf '=== %s\n' "$*"
}

if [ -z "${SUITE:-}" ]; then
    SUITE=$(. /etc/os-release 2>/dev/null && printf '%s' "${VERSION_CODENAME:-}")
fi
if [ -z "$SUITE" ]; then
    printf 'cannot determine distribution codename; set SUITE=<codename>\n' >&2
    exit 1
fi

for tool in curl dpkg-deb xzcat tar sha256sum; do
    command -v "$tool" >/dev/null 2>&1 || {
        printf 'missing prerequisite: %s\n' "$tool" >&2
        exit 1
    }
done

mkdir -p "$TOOLS_DIR" "$CACHE_DIR"

INDEX="$CACHE_DIR/Packages-$SUITE"
if [ ! -s "$INDEX" ]; then
    log "fetching package index for $SUITE"
    curl -fSL --no-progress-meter "$MIRROR/dists/$SUITE/main/binary-amd64/Packages.xz" \
        | xzcat > "$INDEX.part"
    mv "$INDEX.part" "$INDEX"
fi

# Emit the pool path of the newest stanza for the named binary package.
resolve_package() {
    awk -v want="$1" '
        /^Package: /  { pkg = $2 }
        /^Filename: / { if (pkg == want) { print $2 } }
    ' "$INDEX" | tail -1
}

missing=""
for pkg in $PACKAGES; do
    path=$(resolve_package "$pkg")
    if [ -z "$path" ]; then
        missing="$missing $pkg"
        continue
    fi

    deb="$CACHE_DIR/$(basename "$path")"
    if [ ! -s "$deb" ]; then
        log "downloading $pkg"
        curl -fSL --no-progress-meter -o "$deb.part" "$MIRROR/$path"
        mv "$deb.part" "$deb"
    fi

    log "extracting $pkg"
    dpkg-deb -x "$deb" "$TOOLS_DIR"
done

if [ -n "$missing" ]; then
    printf 'not found in %s main:%s\n' "$SUITE" "$missing" >&2
    exit 1
fi

# The stamp names the snapshot a tree was unpacked from, so a tree from another
# one is replaced rather than trusted.
if [ "$(cat "$WATCOM_DIR/.snapshot-sha256" 2>/dev/null)" != "$WATCOM_SHA256" ]; then
    archive="$CACHE_DIR/ow-snapshot-$WATCOM_SHA256.tar.xz"
    if [ ! -s "$archive" ]; then
        log "downloading Open Watcom"
        curl -fSL --no-progress-meter -o "$archive.part" "$WATCOM_URL"
        mv "$archive.part" "$archive"
    fi
    if [ "$(sha256sum "$archive" | cut -d' ' -f1)" != "$WATCOM_SHA256" ]; then
        printf 'Open Watcom snapshot does not match its pinned digest: %s\n' "$archive" >&2
        exit 1
    fi

    log "extracting Open Watcom"
    rm -rf "$WATCOM_DIR"
    mkdir -p "$WATCOM_DIR"
    # shellcheck disable=SC2086 # the parts are separate words on purpose
    xzcat "$archive" | tar -x -C "$WATCOM_DIR" $WATCOM_PARTS
    printf '%s\n' "$WATCOM_SHA256" > "$WATCOM_DIR/.snapshot-sha256"
fi

log "verifying"
PATH="$TOOLS_DIR/usr/bin:$TOOLS_DIR/usr/sbin:$PATH"
LD_LIBRARY_PATH="$TOOLS_DIR/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
export PATH LD_LIBRARY_PATH

failed=0
check_tool() {
    name="$1"
    shift
    if "$name" "$@" >/dev/null 2>&1; then
        printf '  %-20s ok\n' "$name"
    else
        printf '  %-20s FAILED\n' "$name"
        "$name" "$@" 2>&1 | head -3 | sed 's/^/      /'
        failed=1
    fi
}

check_tool qemu-system-i386 --version
check_tool xorriso --version
check_tool grub-mkrescue --version
check_tool grub-file --help
check_tool mformat --help
check_tool "$WATCOM_DIR/binl64/wlink" '-?'

[ "$failed" -eq 0 ] || exit 1
log "tools installed into $TOOLS_DIR"
