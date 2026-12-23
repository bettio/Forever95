/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * QUIET: what a PC takes and does not answer. INT 28h, which a program calls
 * while it waits for a key, is an IRET in DOS, which gives AL 0 for a function
 * past its last one. A video BIOS without VESA's
 * calls, or a Hercules card's, leaves the registers a program asks with as
 * they came, which is how the program can tell; Windows 95's box answers
 * 4F00h, with modes ours does not have yet. The coprocessor's ports F0h and
 * F1h take what a program's start-up code writes there. TopView's calls
 * leave a program its screen where it is, an AT's BIOS says that it has no
 * hard disk to read by sectors, and 1200h's BL 34h says whether 01h scales a
 * cursor drawn for a CGA.
 */
#include "kit.h"

const char dos_name[] = "QUIET";

static BYTE buffer[512];

/* INT @p vector with AX @p ax and every other register marked: which came back changed. */
static void asked(const char *tag, BYTE vector, WORD ax)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = 0x0100;
    regs.cx = 0x3333;
    regs.dx = 0x4444;
    regs.di = (WORD) buffer;
    dos_int(vector, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_dec("untouched", buffer[0] == 0 && buffer[1] == 0);
    dos_flush();
}

/* The CRTC's cursor lines once 01h asks for 6 and 7, with 1200h's BL 34h called first. */
static void cursor(const char *tag, WORD ax)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = 0x0034;
    dos_int(0x10, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_regs(&regs, 0x0100);
    regs.cx = 0x0607;
    dos_int(0x10, &regs);
    dos_out(0x3D4, 0x0A);
    dos_hex("start", dos_in(0x3D5), 2);
    dos_out(0x3D4, 0x0B);
    dos_hex("end", dos_in(0x3D5), 2);
    dos_flush();
}

static void disk(const char *tag, WORD dx)
{
    DosRegs regs;

    dos_regs(&regs, 0x0801);
    regs.cx = 0x3333;
    regs.dx = dx;
    dos_int(0x13, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_dec("cf", regs.flags & DOS_CARRY);
    dos_flush();
}

int dos_main(void)
{
    asked("28", 0x28, 0x1111);
    asked("7455", 0x21, 0x7455);
    asked("ff88", 0x21, 0xFF88);
    asked("4f00", 0x10, 0x4F00);
    asked("ef00", 0x10, 0xEF00);
    asked("fe00", 0x10, 0xFE00);
    asked("ff00", 0x10, 0xFF00);
    cursor("1201_34", 0x1201);
    cursor("1200_34", 0x1200);
    disk("1308", 0x0080);
    dos_out(0xF0, 0);
    dos_out(0xF1, 0);
    dos_line("coprocessor");
    dos_hex("f0", dos_in(0xF0), 2);
    dos_flush();
    dos_end(0);

    return 0;
}
