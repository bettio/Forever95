/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1MPLX in the tree (ADR-311): D1's probe of INT 2Fh and DOS's drive and
 * code page calls, as Windows 95's DOS box answered them, its lines without
 * the segments and offsets of the program's own data, which differ from one
 * build and machine to another, and 1687h's without its entry's address,
 * which is the host's own. Left out are 4310h, whose entry D3XMS calls, and
 * 59h, which in D1 described the kit's own write.
 */
#include "kit.h"

const char dos_name[] = "D1MPLX";

static char buffer[128];

static void plain(const char *tag, WORD ax, WORD bx, WORD dx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    regs.dx = dx;
    regs.es = 0;
    dos_int(0x2F, &regs);
    dos_show(tag, &regs);
}

/* The DPMI host's answer: SI is the memory it asks for at a switch. */
static void protected_mode(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x1687);
    dos_int(0x2F, &regs);
    dos_line("1687");
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_hex("si", regs.si, 4);
    dos_flush();
}

/* 168Eh's and 1613h's gets fill a buffer: the call, then the text. */
static void into_buffer(const char *tag, WORD ax, WORD dx)
{
    DosRegs regs;
    int i;

    for (i = 0; i < (int) sizeof(buffer); i++) {
        buffer[i] = 0;
    }
    dos_regs(&regs, ax);
    regs.dx = dx;
    regs.cx = sizeof(buffer) - 1;
    regs.di = (WORD) buffer;
    regs.es = dos_ds();
    dos_int(0x2F, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_text("text", buffer);
    dos_flush();
}

/* A call's answer without the segments, which are this program's own. */
static void answer(const char *tag, const DosRegs *regs)
{
    dos_line(tag);
    dos_hex("ax", regs->ax, 4);
    dos_hex("bx", regs->bx, 4);
    dos_hex("cx", regs->cx, 4);
    dos_hex("dx", regs->dx, 4);
    dos_dec("cf", (regs->flags & DOS_CARRY) != 0);
    dos_flush();
}

static void message_tables(void)
{
    WORD dl;

    for (dl = 0; dl <= 8; dl += 2) {
        DosRegs regs;

        dos_regs(&regs, 0x122E);
        regs.dx = dl;
        regs.es = 0;
        regs.di = 0;
        dos_int(0x2F, &regs);
        dos_line("122e");
        dos_hex("dl", dl, 2);
        dos_regs_fields(&regs);
        dos_flush();
        if (regs.es != 0) {
            dos_line("122e_at");
            dos_hex("dl", dl, 2);
            dos_bytes("b", regs.es, regs.di, 32);
            dos_flush();
        }
    }
}

static void error_strings(void)
{
    WORD code;

    for (code = 1; code <= 0x5A; code++) {
        DosRegs regs;

        dos_regs(&regs, 0x0502);
        regs.bx = code;
        regs.es = 0;
        regs.di = 0;
        dos_int(0x2F, &regs);
        dos_line("0502");
        dos_hex("bx", code, 2);
        dos_hex("ax", regs.ax, 4);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        if (regs.es != 0) {
            dos_ftext("text", regs.es, regs.di, 80);
        }
        dos_flush();
    }
}

static void drive(const char *tag, WORD ax, WORD bl)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bl;
    dos_int(0x21, &regs);
    answer(tag, &regs);
}

int dos_main(void)
{
    DosRegs regs;

    plain("1600", 0x1600, 0, 0);
    plain("160a", 0x160A, 0, 0);
    plain("1683", 0x1683, 0, 0);
    plain("1680", 0x1680, 0, 0);
    protected_mode();
    plain("4300", 0x4300, 0, 0);
    plain("4a33", 0x4A33, 0, 0);
    plain("1a00", 0x1A00, 0, 0);
    plain("4800", 0x4800, 0, 0);
    plain("0500", 0x0500, 0, 0);
    plain("168f_query", 0x168F, 0, 0x0100);
    into_buffer("168e_app", 0x168E, 2);
    into_buffer("168e_vm", 0x168E, 3);
    into_buffer("1613", 0x1613, 0);
    message_tables();
    error_strings();
    dos_regs(&regs, 0x6601);
    dos_int(0x21, &regs);
    answer("6601", &regs);
    drive("4408_c", 0x4408, 3);
    drive("4409_0", 0x4409, 0);
    drive("4409_c", 0x4409, 3);
    drive("4409_z", 0x4409, 26);
    dos_end(0);

    return 0;
}
