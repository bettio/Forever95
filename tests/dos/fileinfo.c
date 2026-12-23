/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FILEINFO.EXE: what D1LFN measured of 5Ah's names and of 4400h on a file
 * (ADR-313). Each 5Ah name is held as a relation to 2Ch's time read before
 * it, which it spells a hex digit a letter, and with the folder it lies in,
 * which gets a backslash where it came without one (D2's SP2); 4400h is held
 * as Windows 95 answered it, AX kept and bit 6 of DX set until a write
 * reaches the file. 68h puts what was written on the disk, where a search
 * finds the file's size. 6Ch opens, makes and empties a file as its actions
 * say, and CX tells which it did.
 */
#include "kit.h"

const char dos_name[] = "FILEINFO";

static char first[32] = "C:\\";
static char second[32] = "C:\\";
/* As COMMAND.COM gives %TEMP% for its pipes' files, no backslash after it. */
static char third[32] = "C:\\DOS";
static const char digits[] = "0123456789";
static const char extended[] = "C:\\DOS\\EXTENDED.OPN";

/* 2Ch's time as one number, CX then DX, as 5Ah's names spell it. */
static DWORD clock_now(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x2C00);
    dos_int(0x21, &regs);

    return ((DWORD) regs.cx << 16) | regs.dx;
}

/* What a name's eight letters spell, a hex digit each from 'A'; FFFFFFFF for another letter. */
static DWORD spelled(const char *name)
{
    DWORD value = 0;
    int i;

    for (i = 0; i < 8; i++) {
        if (name[i] < 'A' || name[i] > 'P') {
            return 0xFFFFFFFFUL;
        }
        value = (value << 4) | (DWORD) (name[i] - 'A');
    }

    return name[8] == '\0' ? value : 0xFFFFFFFFUL;
}

/* @p a times @p b in 32 bits, by shifts and adds: the kit links no runtime helper. */
static DWORD product(DWORD a, WORD b)
{
    DWORD sum = 0;

    while (b != 0) {
        if ((b & 1) != 0) {
            sum += a;
        }
        a <<= 1;
        b >>= 1;
    }

    return sum;
}

/* A time's hundredths since midnight; FFFFFFFF when its fields are not a time's. */
static DWORD hundredths(DWORD time)
{
    DWORD hour = time >> 24;
    DWORD minute = (time >> 16) & 0xFF;
    DWORD second = (time >> 8) & 0xFF;
    DWORD part = time & 0xFF;

    if (hour > 23 || minute > 59 || second > 59 || part > 99) {
        return 0xFFFFFFFFUL;
    }

    return product(product(product(hour, 60) + minute, 60) + second, 100) + part;
}

/*
 * 5Ah in the folder @p path names, whose name then starts at @p name: its
 * handle, the folder as the path then has it, and whether the name spells a
 * time within 2 s after @p before.
 */
static WORD temporary(const char *tag, char *path, WORD name, DWORD before, DWORD *spelled_out)
{
    DosRegs regs;
    DWORD at;
    DWORD then = hundredths(before);

    dos_regs(&regs, 0x5A00);
    regs.cx = 0;
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);
    *spelled_out = spelled(path + name);
    at = hundredths(*spelled_out);
    dos_line(tag);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_ftext("folder", dos_ds(), (WORD) path, name);
    dos_dec("clock", at != 0xFFFFFFFFUL && then != 0xFFFFFFFFUL && at >= then && at - then <= 200);
    dos_flush();

    return (regs.flags & DOS_CARRY) != 0 ? 0 : regs.ax;
}

static void information(const char *tag, WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x4400);
    regs.bx = handle;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("dx", regs.dx, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
}

/* 68h for @p handle, and the size a search then finds for the file at @p path. */
static void commit(const char *tag, WORD handle, const char *path)
{
    static BYTE found[43];
    DosRegs regs;

    dos_regs(&regs, 0x6800);
    regs.bx = handle;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    if ((regs.flags & DOS_CARRY) != 0) {
        dos_hex("ax", regs.ax, 4);
    }
    if (path != 0) {
        dos_regs(&regs, 0x1A00);
        regs.dx = (WORD) found;
        dos_int(0x21, &regs);
        dos_regs(&regs, 0x4E00);
        regs.dx = (WORD) path;
        dos_int(0x21, &regs);
        dos_dec("found", (regs.flags & DOS_CARRY) == 0);
        dos_dec("size", found[0x1A]);
    }
    dos_flush();
}

/* 6Ch on @p path with @p action in DX: its handle, 0 when it failed. */
static WORD open_extended(const char *tag, const char *path, WORD action)
{
    DosRegs regs;
    int failed;

    dos_regs(&regs, 0x6C00);
    regs.bx = 0x0002;
    regs.cx = 0;
    regs.dx = action;
    regs.si = (WORD) path;
    dos_int(0x21, &regs);
    failed = (regs.flags & DOS_CARRY) != 0;
    dos_line(tag);
    dos_dec("cf", failed);
    if (failed) {
        dos_hex("ax", regs.ax, 4);
    } else {
        dos_dec("did", regs.cx);
    }
    dos_flush();

    return failed ? 0 : regs.ax;
}

static WORD size_of(WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x4202);
    regs.bx = handle;
    regs.cx = 0;
    regs.dx = 0;
    dos_int(0x21, &regs);

    return regs.ax;
}

static void close_handle(WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x3E00);
    regs.bx = handle;
    dos_int(0x21, &regs);
}

int dos_main(void)
{
    DosRegs regs;
    DWORD one;
    DWORD two;
    WORD handle;
    WORD other;

    handle = temporary("5a", first, 3, clock_now(), &one);
    information("4400_new", handle);
    dos_regs(&regs, 0x4000);
    regs.bx = handle;
    regs.cx = 10;
    regs.dx = (WORD) digits;
    dos_int(0x21, &regs);
    information("4400_written", handle);
    commit("68", handle, first);
    commit("68_device", 1, 0);
    other = temporary("5a_again", second, 3, clock_now(), &two);
    dos_line("5a_again");
    dos_dec("later", two > one);
    dos_flush();
    information("4400_other", other);
    close_handle(handle);
    commit("68_closed", handle, 0);
    close_handle(other);
    close_handle(temporary("5a_no_backslash", third, 7, clock_now(), &one));

    (void) open_extended("6c_missing", extended, 0x0001);
    handle = open_extended("6c_made", extended, 0x0011);
    dos_regs(&regs, 0x4000);
    regs.bx = handle;
    regs.cx = 10;
    regs.dx = (WORD) digits;
    dos_int(0x21, &regs);
    close_handle(handle);
    (void) open_extended("6c_there", extended, 0x0010);
    handle = open_extended("6c_opened", extended, 0x0011);
    dos_line("6c_opened");
    dos_dec("size", size_of(handle));
    dos_flush();
    close_handle(handle);
    handle = open_extended("6c_emptied", extended, 0x0012);
    dos_line("6c_emptied");
    dos_dec("size", size_of(handle));
    dos_flush();
    close_handle(handle);
    close_handle(open_extended("6c_device", "NUL", 0x0001));
    dos_end(0);

    return 0;
}
