#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Installs qemu-system-i386, grub-mkrescue, xorriso and mtools into
# $PROJECT_ROOT/opt/tools without root, by extracting distribution packages,
# Open Watcom 2.0 into $PROJECT_ROOT/opt/watcom, the DOS extender it comes
# with into $PROJECT_ROOT/opt/dos32a, and FreeDOS's kernel and command
# interpreter into $PROJECT_ROOT/opt/freedos.
#
# Package paths are resolved from the archive index at run time rather than
# hardcoded, so the script keeps working as the host distribution moves on.
# Open Watcom is the opposite: one snapshot, pinned by its digest, because the
# test programs it builds are held to their bytes.

set -eu

PROJECT_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TOOLS_DIR="${TOOLS_DIR:-$PROJECT_ROOT/opt/tools}"
CACHE_DIR="${CACHE_DIR:-$PROJECT_ROOT/opt/.cache-tools}"
MIRROR="${MIRROR:-http://archive.ubuntu.com/ubuntu}"

PACKAGES="${PACKAGES:-qemu-system-x86 grub-common grub2-common grub-pc-bin xorriso libisoburn1t64 libisofs6t64 libburn4t64 libefiboot1t64 libefivar1t64 mtools}"

# Open Watcom builds the test programs for DOS and 16-bit Windows and nothing
# else: the kernel, the VM hosts and the DLLs never need it. Only its Linux
# tools, its headers and its 16-bit libraries are unpacked.
WATCOM_DIR="${WATCOM_DIR:-$PROJECT_ROOT/opt/watcom}"
WATCOM_URL="https://github.com/open-watcom/open-watcom-v2/releases/download/2026-12-05-Build/ow-snapshot.tar.xz"
WATCOM_SHA256="04dad87fb4193e697cdfb6ad3a32c92c8ea58ae1e4aa2dddddfedd52b25753d5"
WATCOM_PARTS="./binl64 ./h ./lib286 ./license.txt ./readme.txt"

# DOS/32A, a free DOS extender, is what a 32-bit DOS test program is linked
# with, to run as programs of its kind do (ADR-346). Open Watcom carries it,
# so it comes from the same snapshot. It has a folder and a stamp of its own:
# a compiler that is in its place already is not unpacked again for it.
DOS32A_DIR="${DOS32A_DIR:-$PROJECT_ROOT/opt/dos32a}"
DOS32A_PARTS="./binw/dos32a.exe ./binw/license.d32"

# FreeDOS starts the disks on which the committed tests start Forever95 from
# DOS through F95 (ADR-450), and the machine Setup's committed test installs
# on from its CD (ADR-459). Six packages of FreeDOS 1.3, each pinned by its
# digest; from them only the kernel, the 386 one that reads FAT32, FreeCOM,
# and what reads a data CD: the CD driver UDVD2, which needs XMS memory and so
# HIMEMX, and the CD extender SHSUCDX; and JEMM386, a memory manager that runs
# DOS in virtual 8086 mode as EMM386 does, for the test that starts the kernel
# through its VCPI (ADR-464); beside the records that name where their sources
# are.
FREEDOS_DIR="${FREEDOS_DIR:-$PROJECT_ROOT/opt/freedos}"
FREEDOS_URL="https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3"
FREEDOS_KERNEL_SHA256="1efdba830a473891bf4c5c81e1858d86c247a0c2a03f00d69b5f40969c442905"
FREEDOS_FREECOM_SHA256="25fef0309e94e87b88b634452b780bd2821fb6d94b0d0e149ad97633ea7d6be7"
FREEDOS_UDVD2_SHA256="de1890f21bf6622eb566a0b70e9776e9771861e61e55bf959fd5b79dc0850555"
FREEDOS_SHSUCDX_SHA256="9e88aeafeb6ff008f3fb5f793c74197143ec0b1c48e772a631a744c51408b930"
FREEDOS_HIMEMX_SHA256="ace5462192e2ad47a52bb118a73fdef6914043aa3c9f6cb322334d96715d77a0"
FREEDOS_JEMM_SHA256="ee1993dbbc736041f802370e8a15220304f03b522765827d65e937e285e4e341"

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

for tool in curl dpkg-deb xzcat tar sha256sum python3; do
    command -v "$tool" >/dev/null 2>&1 || {
        printf 'missing prerequisite: %s\n' "$tool" >&2
        exit 1
    }
done

mkdir -p "$TOOLS_DIR/.packages" "$CACHE_DIR"

digest_of() {
    sha256sum "$1" 2>/dev/null | cut -d' ' -f1
}

# A file into the cache, unless it is there: what it is called here, where it
# comes from, its SHA-256 and its place. It takes that place only once its
# bytes are the right ones: the error page a server sends for a file, or a
# network's sign-in page, would stay there and fail every later run. One that
# is wrong there already is fetched again. The log goes to the error stream,
# as a caller's output may be a file's name.
fetch() {
    if [ "$(digest_of "$4")" = "$3" ]; then
        return 0
    fi
    log "downloading $1" >&2
    curl -fSL --no-progress-meter -o "$4.part" "$2"
    if [ "$(digest_of "$4.part")" != "$3" ]; then
        rm -f "$4.part"
        printf '%s: what came from %s is not the file: its SHA-256 differs\n' "$1" "$2" >&2
        exit 1
    fi
    mv "$4.part" "$4"
}

INDEX="$CACHE_DIR/Packages-$SUITE"
if [ ! -s "$INDEX" ]; then
    log "fetching package index for $SUITE"
    curl -fSL --no-progress-meter "$MIRROR/dists/$SUITE/main/binary-amd64/Packages.xz" \
        | xzcat > "$INDEX.part"
    mv "$INDEX.part" "$INDEX"
fi

# Emit the pool path of the newest stanza for the named binary package, and the
# SHA-256 the index has for it.
resolve_package() {
    awk -v want="$1" '
        /^Package: /  { pkg = $2 }
        /^Filename: / { file = $2 }
        /^SHA256: /   { if (pkg == want) { print file, $2 } }
    ' "$INDEX" | tail -1
}

missing=""
for pkg in $PACKAGES; do
    found=$(resolve_package "$pkg")
    path=${found% *}
    if [ -z "$path" ]; then
        missing="$missing $pkg"
        continue
    fi

    # A package is extracted once from each .deb, whose file name carries its
    # version: a run with nothing new writes nothing into the tree, which every
    # build and test reads while it runs.
    stamp="$TOOLS_DIR/.packages/$pkg"
    if [ "$(cat "$stamp" 2>/dev/null)" = "$(basename "$path")" ]; then
        continue
    fi

    deb="$CACHE_DIR/$(basename "$path")"
    fetch "$pkg" "$MIRROR/$path" "${found#* }" "$deb"

    log "extracting $pkg"
    dpkg-deb -x "$deb" "$TOOLS_DIR"
    basename "$path" > "$stamp"
done

if [ -n "$missing" ]; then
    printf 'not found in %s main:%s\n' "$SUITE" "$missing" >&2
    exit 1
fi

# The stamp names the snapshot a tree was unpacked from, so a tree from another
# one is replaced rather than trusted.
if [ "$(cat "$WATCOM_DIR/.snapshot-sha256" 2>/dev/null)" != "$WATCOM_SHA256" ]; then
    archive="$CACHE_DIR/ow-snapshot-$WATCOM_SHA256.tar.xz"
    fetch "Open Watcom" "$WATCOM_URL" "$WATCOM_SHA256" "$archive"

    log "extracting Open Watcom"
    rm -rf "$WATCOM_DIR"
    mkdir -p "$WATCOM_DIR"
    # shellcheck disable=SC2086 # the parts are separate words on purpose
    xzcat "$archive" | tar -x -C "$WATCOM_DIR" $WATCOM_PARTS
    printf '%s\n' "$WATCOM_SHA256" > "$WATCOM_DIR/.snapshot-sha256"
fi
if [ "$(cat "$DOS32A_DIR/.snapshot-sha256" 2>/dev/null)" != "$WATCOM_SHA256" ]; then
    archive="$CACHE_DIR/ow-snapshot-$WATCOM_SHA256.tar.xz"
    fetch "Open Watcom" "$WATCOM_URL" "$WATCOM_SHA256" "$archive"

    log "extracting DOS/32A"
    rm -rf "$DOS32A_DIR"
    mkdir -p "$DOS32A_DIR"
    # shellcheck disable=SC2086 # the parts are separate words on purpose
    xzcat "$archive" | tar -x -C "$DOS32A_DIR" --strip-components=2 $DOS32A_PARTS
    printf '%s\n' "$WATCOM_SHA256" > "$DOS32A_DIR/.snapshot-sha256"
fi

# A package's file, taken out under the name the disks give it.
freedos_take() {
    archive="$1"
    member="$2"
    name="$3"
    python3 -I -c 'import sys, zipfile; open(sys.argv[3], "wb").write(zipfile.ZipFile(sys.argv[1]).read(sys.argv[2]))' \
        "$archive" "$member" "$FREEDOS_DIR/$name"
}

# A package from one of the repository's groups (base, drivers, ...): what it
# prints is its place in the cache.
freedos_package() {
    archive="$CACHE_DIR/freedos-$2-$3.zip"
    fetch "FreeDOS's $2" "$FREEDOS_URL/$1/$2.zip" "$3" "$archive"
    printf '%s\n' "$archive"
}

# As for Open Watcom, the stamp names the packages a tree came from.
FREEDOS_STAMP="$FREEDOS_KERNEL_SHA256 $FREEDOS_FREECOM_SHA256 $FREEDOS_UDVD2_SHA256 $FREEDOS_SHSUCDX_SHA256 $FREEDOS_HIMEMX_SHA256 $FREEDOS_JEMM_SHA256"
if [ "$(cat "$FREEDOS_DIR/.packages-sha256" 2>/dev/null)" != "$FREEDOS_STAMP" ]; then
    mkdir -p "$CACHE_DIR"
    kernel=$(freedos_package base kernel "$FREEDOS_KERNEL_SHA256")
    freecom=$(freedos_package base freecom "$FREEDOS_FREECOM_SHA256")
    udvd2=$(freedos_package drivers udvd2 "$FREEDOS_UDVD2_SHA256")
    shsucdx=$(freedos_package base shsucdx "$FREEDOS_SHSUCDX_SHA256")
    himemx=$(freedos_package base himemx "$FREEDOS_HIMEMX_SHA256")
    jemm=$(freedos_package base jemm "$FREEDOS_JEMM_SHA256")
    log "extracting FreeDOS"
    rm -rf "$FREEDOS_DIR"
    mkdir -p "$FREEDOS_DIR"
    freedos_take "$kernel" BIN/KERNL386.SYS KERNEL.SYS
    freedos_take "$kernel" APPINFO/KERNEL.LSM KERNEL.LSM
    freedos_take "$freecom" BIN/COMMAND.COM COMMAND.COM
    freedos_take "$freecom" APPINFO/FREECOM.LSM FREECOM.LSM
    freedos_take "$udvd2" BIN/UDVD2.SYS UDVD2.SYS
    freedos_take "$udvd2" APPINFO/UDVD2.LSM UDVD2.LSM
    freedos_take "$shsucdx" BIN/SHSUCDX.COM SHSUCDX.COM
    freedos_take "$shsucdx" APPINFO/SHSUCDX.LSM SHSUCDX.LSM
    freedos_take "$himemx" BIN/HIMEMX.EXE HIMEMX.EXE
    freedos_take "$himemx" APPINFO/HIMEMX.LSM HIMEMX.LSM
    freedos_take "$jemm" BIN/JEMM386.EXE JEMM386.EXE
    freedos_take "$jemm" APPINFO/JEMM.LSM JEMM.LSM
    printf '%s\n' "$FREEDOS_STAMP" > "$FREEDOS_DIR/.packages-sha256"
fi

# Setup's CD carries packages of FreeDOS 1.4 (ADR-603), each one's zip as
# FreeDOS's repository serves it, its sources inside: fetched into the cache
# only, each checked against tools/freedos-set.txt's SHA-256, never unpacked
# here and never committed.
FREEDOS14_URL="https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.4"
mkdir -p "$CACHE_DIR"
while read -r package digest size folder _group; do
    case "$package" in
    '' | '#'*) continue ;;
    esac
    fetch "FreeDOS 1.4's $package" "$FREEDOS14_URL/$folder/$package.zip" "$digest" \
        "$CACHE_DIR/freedos-$package-$digest.zip"
done < "$PROJECT_ROOT/tools/freedos-set.txt"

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
