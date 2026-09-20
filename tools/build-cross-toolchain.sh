#!/bin/sh
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Builds the i386-elf cross toolchain into $PROJECT_ROOT/opt/cross.
#
# The target triple is i386-elf rather than i686-elf on purpose: Forever95 targets
# actual 80386 compatibility, and an i686 libgcc may assume a newer baseline.

set -eu

PROJECT_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
PREFIX="${PREFIX:-$PROJECT_ROOT/opt/cross}"
BUILD_DIR="${BUILD_DIR:-$PROJECT_ROOT/opt/.build-cross}"
TARGET="${TARGET:-i386-elf}"
BINUTILS_VERSION="${BINUTILS_VERSION:-2.45}"
GCC_VERSION="${GCC_VERSION:-15.2.0}"
GNU_MIRROR="${GNU_MIRROR:-https://ftp.gnu.org/gnu}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

# texinfo is not installed here and only builds documentation we never read.
MAKEINFO_OVERRIDE="MAKEINFO=true"

log() {
    printf '=== %s\n' "$*"
}

if [ -x "$PREFIX/bin/$TARGET-gcc" ] && [ "${FORCE:-0}" != "1" ]; then
    log "$TARGET-gcc already present in $PREFIX, nothing to do (FORCE=1 to rebuild)"
    "$PREFIX/bin/$TARGET-gcc" --version | head -1
    exit 0
fi

for tool in curl tar make gcc g++ flex bison m4 patch; do
    command -v "$tool" >/dev/null 2>&1 || {
        printf 'missing build prerequisite: %s\n' "$tool" >&2
        exit 1
    }
done

mkdir -p "$PREFIX" "$BUILD_DIR"
cd "$BUILD_DIR"

fetch() {
    archive="$2"
    [ -f "$archive" ] && return 0
    log "downloading $archive"
    curl -fSL --retry 3 -o "$archive.part" "$1/$archive"
    mv "$archive.part" "$archive"
}

fetch "$GNU_MIRROR/binutils" "binutils-$BINUTILS_VERSION.tar.xz"
fetch "$GNU_MIRROR/gcc/gcc-$GCC_VERSION" "gcc-$GCC_VERSION.tar.xz"

[ -d "binutils-$BINUTILS_VERSION" ] || {
    log "extracting binutils"
    tar xf "binutils-$BINUTILS_VERSION.tar.xz"
}
[ -d "gcc-$GCC_VERSION" ] || {
    log "extracting gcc"
    tar xf "gcc-$GCC_VERSION.tar.xz"
}

# GMP, MPFR and MPC headers are not installed system-wide; GCC ships a script
# that fetches them and builds them in-tree, which needs no root.
if [ ! -d "gcc-$GCC_VERSION/gmp" ]; then
    log "downloading GCC prerequisites (gmp, mpfr, mpc)"
    (cd "gcc-$GCC_VERSION" && ./contrib/download_prerequisites)
fi

if [ ! -x "$PREFIX/bin/$TARGET-ld" ]; then
    log "building binutils $BINUTILS_VERSION for $TARGET"
    rm -rf build-binutils
    mkdir build-binutils
    (
        cd build-binutils
        ../"binutils-$BINUTILS_VERSION"/configure \
            --target="$TARGET" \
            --prefix="$PREFIX" \
            --with-sysroot \
            --disable-nls \
            --disable-werror
        make "-j$JOBS" $MAKEINFO_OVERRIDE
        make install $MAKEINFO_OVERRIDE
    )
fi

log "building gcc $GCC_VERSION for $TARGET"
PATH="$PREFIX/bin:$PATH"
export PATH
rm -rf build-gcc
mkdir build-gcc
(
    cd build-gcc
    ../"gcc-$GCC_VERSION"/configure \
        --target="$TARGET" \
        --prefix="$PREFIX" \
        --disable-nls \
        --enable-languages=c \
        --without-headers \
        --disable-shared \
        --disable-threads \
        --disable-libssp \
        --disable-libgomp \
        --disable-libquadmath \
        --disable-libatomic \
        --disable-libvtv
    make "-j$JOBS" all-gcc $MAKEINFO_OVERRIDE
    make "-j$JOBS" all-target-libgcc $MAKEINFO_OVERRIDE
    make install-gcc $MAKEINFO_OVERRIDE
    make install-target-libgcc $MAKEINFO_OVERRIDE
)

if [ "${KEEP_BUILD:-0}" != "1" ]; then
    log "removing build tree (KEEP_BUILD=1 to retain it)"
    rm -rf "$BUILD_DIR"
fi

log "done"
"$PREFIX/bin/$TARGET-gcc" --version | head -1
"$PREFIX/bin/$TARGET-ld" --version | head -1
