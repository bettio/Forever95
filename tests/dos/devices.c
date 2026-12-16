/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DEVICES: the character devices DOS finds by their names, in any directory
 * that is there (D2's T04: IF EXIST DIR\NUL; T09: > NUL), opened, made and
 * found: what 4400h says of each, what NUL takes and gives, where CON's
 * writes go; a device's name in a directory that is not there, not found;
 * and 4400h on the handles a program starts with.
 */
#include "kit.h"

const char dos_name[] = "DEVICES";

static BYTE dta[64];
static BYTE find[320];
static char got[8];

static WORD call(WORD ax, WORD bx, WORD cx, const char *dx, WORD *carry)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    regs.cx = cx;
    regs.dx = (WORD) dx;
    dos_int(0x21, &regs);
    *carry = (regs.flags & DOS_CARRY) != 0;

    return regs.ax;
}

static WORD word_of(WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x4400);
    regs.bx = handle;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.dx;
}

/* Opened with 3Dh, or made with 3Ch: 4400h's word, then closed. */
static void opened(const char *tag, WORD ax, const char *path)
{
    WORD carry;
    WORD handle = call(ax, 0, 0, path, &carry);

    dos_line(tag);
    if (carry) {
        dos_hex("error", handle, 4);
    } else {
        dos_hex("word", word_of(handle), 4);
        (void) call(0x3E00, handle, 0, 0, &carry);
    }
    dos_flush();
}

static void found(const char *tag, const char *path)
{
    WORD carry;
    WORD ax;

    (void) call(0x1A00, 0, 0, (const char *) dta, &carry);
    ax = call(0x4E00, 0, 0x0016, path, &carry);
    dos_line(tag);
    if (carry) {
        dos_hex("error", ax, 4);
    } else {
        dos_hex("attributes", dta[0x15], 2);
        dos_ftext("name", dos_ds(), (WORD) (dta + 0x1E), 13);
        ax = call(0x4F00, 0, 0, 0, &carry);
        dos_hex("next", ax, 4);
    }
    dos_flush();
}

static void found_long(const char *tag, const char *path)
{
    DosRegs regs;
    WORD handle;

    dos_regs(&regs, 0x714E);
    regs.cx = 0x0006;
    regs.si = 1;
    regs.dx = (WORD) path;
    regs.di = (WORD) find;
    dos_int(0x21, &regs);
    dos_line(tag);
    if ((regs.flags & DOS_CARRY) != 0) {
        dos_hex("error", regs.ax, 4);
        dos_flush();
        return;
    }
    handle = regs.ax;
    dos_hex("attributes", find[0], 2);
    dos_ftext("name", dos_ds(), (WORD) (find + 0x2C), 13);
    dos_regs(&regs, 0x714F);
    regs.bx = handle;
    regs.si = 1;
    regs.di = (WORD) find;
    dos_int(0x21, &regs);
    dos_hex("next", regs.ax, 4);
    dos_regs(&regs, 0x71A1);
    regs.bx = handle;
    dos_int(0x21, &regs);
    dos_dec("closed", (regs.flags & DOS_CARRY) == 0);
    dos_flush();
}

int dos_main(void)
{
    WORD carry;
    WORD handle;
    WORD count;
    int i;

    dos_line("start");
    for (i = 0; i < 5; i++) {
        static const char *names[5] = {"h0", "h1", "h2", "h3", "h4"};

        dos_hex(names[i], word_of((WORD) i), 4);
    }
    dos_flush();

    opened("nul", 0x3D02, "NUL");
    opened("nul_lower_ext", 0x3D02, "nul.txt");
    opened("nul_in_dir", 0x3D02, "C:\\D1\\NUL");
    opened("nul_no_dir", 0x3D02, "C:\\NODIR\\NUL");
    opened("nul_made", 0x3C00, "C:\\D1\\NUL");
    opened("con", 0x3D02, "CON");
    opened("con_colon", 0x3D02, "CON:");
    opened("aux", 0x3D02, "AUX");
    opened("com1", 0x3D02, "COM1");
    opened("prn", 0x3D02, "PRN");
    opened("lpt1", 0x3D02, "LPT1");
    opened("clock", 0x3D02, "CLOCK$");
    opened("not_a_device", 0x3D00, "NULL");

    handle = call(0x3D02, 0, 0, "NUL", &carry);
    count = call(0x4000, handle, 5, "12345", &carry);
    dos_line("nul_io");
    dos_hex("written", count, 4);
    got[0] = 'x';
    count = call(0x3F00, handle, sizeof(got), got, &carry);
    dos_hex("read", count, 4);
    dos_hex("seek", call(0x4202, handle, 0, 0, &carry), 4);
    dos_dec("seek_cf", carry);
    (void) call(0x3E00, handle, 0, 0, &carry);
    dos_flush();

    handle = call(0x3D02, 0, 0, "CON", &carry);
    (void) call(0x4000, handle, 9, "via CON\r\n", &carry);
    (void) call(0x3E00, handle, 0, 0, &carry);

    found("find_nul_in_dir", "C:\\D1\\NUL");
    found("find_nul_no_dir", "C:\\NODIR\\NUL");
    found_long("long_nul_in_dir", "C:\\D1\\NUL");
    found_long("long_nul_no_dir", "C:\\NODIR\\NUL");
    found_long("long_nul_extension", "C:\\D1\\nul.txt");
    found_long("long_clock", "C:\\D1\\CLOCK$");
    dos_end(0);

    return 0;
}
