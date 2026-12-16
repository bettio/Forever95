/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D2DRAW: what a DOS program leaves on its screen when it ends, for the rule
 * by which Windows 95 keeps a finished program's window. /M:x picks it:
 *   k  two lines through 09h, left there        v  the same through 0Eh
 *   m  the lines, then mode 3 set again          s  the lines, then 06h's scroll-clear
 *   b  the lines, then blanks poked, cursor at 24,0 (as EDIT leaves it)
 *   h  the same, cursor at 0,0                   a  blanks in attribute 1Fh
 *   z  NULs poked                                l  one character poked in the last cell
 *   x  nothing written, the cursor moved         e  a line to handle 2
 *   n  nothing at all
 *   g  blanks in attribute 0Fh    j  in attribute 00h    q  in attribute 70h
 * /X:n is its exit code. Without /O: the kit's own lines go where its
 * output does, as D2's T09 ran it into a file. D2's own, rebuilt for
 * COMMAND.COM's tests: its waits count the BIOS's ticks here.
 */
#include "kit.h"

const char dos_name[] = "D2DRAW";

/* @p ticks of the BIOS's count, the time slice given away between looks. */
static void wait_ticks(WORD ticks)
{
    WORD start = dos_peekw(0x40, 0x6C);
    DosRegs regs;

    while ((WORD) (dos_peekw(0x40, 0x6C) - start) < ticks) {
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
}

static void say(BYTE function, const char *text)
{
    DosRegs regs;

    if (function == 0x09) {
        dos_regs(&regs, 0x0900);
        regs.dx = (WORD) text;
        dos_int(0x21, &regs);
        return;
    }
    while (*text != '$') {
        dos_regs(&regs, (WORD) (0x0E00 | (BYTE) *text++));
        regs.bx = 0x0007;
        dos_int(0x10, &regs);
    }
}

static void blank(WORD cell)
{
    WORD i;

    for (i = 0; i < 2000; i++) {
        dos_pokew(0xB800, (WORD) (i * 2), cell);
    }
}

static void cursor(BYTE row, BYTE column)
{
    DosRegs regs;

    dos_regs(&regs, 0x0200);
    regs.dx = (WORD) ((row << 8) | column);
    dos_int(0x10, &regs);
}

static WORD number(const char *digits)
{
    WORD value = 0;

    while (*digits >= '0' && *digits <= '9') {
        value = (WORD) (value * 10 + (WORD) (*digits - '0'));
        digits++;
    }

    return value;
}

int dos_main(void)
{
    static const char lines[] = "D2DRAW line one\r\nD2DRAW line two\r\n$";
    static const char error[] = "D2DRAW to handle 2\r\n";
    const char *option = dos_option('M');
    char mode = option != 0 ? option[0] : 'k';
    DosRegs regs;
    int code = 0;

    option = dos_option('X');
    if (option != 0) {
        code = (int) number(option);
    }
    dos_line("mode");
    dos_hex("m", (BYTE) mode, 2);
    dos_dec("code", code);
    dos_flush();
    wait_ticks(27);
    switch (mode) {
    case 'n':
        break;
    case 'x':
        cursor(5, 5);
        break;
    case 'e':
        dos_regs(&regs, 0x4000);
        regs.bx = 2;
        regs.cx = sizeof(error) - 1;
        regs.dx = (WORD) error;
        dos_int(0x21, &regs);
        break;
    case 'v':
        say(0x0E, lines);
        break;
    case 'l':
        dos_pokew(0xB800, (24 * 80 + 79) * 2, 0x0741);
        break;
    default:
        say(0x09, lines);
        break;
    }
    wait_ticks(36);
    switch (mode) {
    case 'm':
        dos_regs(&regs, 0x0003);
        dos_int(0x10, &regs);
        break;
    case 's':
        dos_regs(&regs, 0x0600);
        regs.bx = 0x0700;
        regs.dx = 0x184F;
        dos_int(0x10, &regs);
        cursor(0, 0);
        break;
    case 'b':
        blank(0x0720);
        cursor(24, 0);
        break;
    case 'h':
        blank(0x0720);
        cursor(0, 0);
        break;
    case 'a':
        blank(0x1F20);
        cursor(0, 0);
        break;
    case 'z':
        blank(0x0700);
        cursor(0, 0);
        break;
    case 'g':
        blank(0x0F20);
        cursor(0, 0);
        break;
    case 'j':
        blank(0x0020);
        cursor(0, 0);
        break;
    case 'q':
        blank(0x7020);
        cursor(0, 0);
        break;
    default:
        break;
    }
    wait_ticks(18);
    dos_line("left");
    dos_hex("cursor", dos_peekw(0x40, 0x50), 4);
    dos_hex("first", dos_peekw(0xB800, 0), 4);
    dos_hex("last", dos_peekw(0xB800, (24 * 80 + 79) * 2), 4);
    dos_flush();
    dos_end(0);

    return code;
}
