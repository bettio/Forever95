/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ENDINGS: what a DOS program leaves on its screen when it ends, by which
 * Windows 95 keeps a finished program's window or closes it. It does what
 * D2DRAW did on Windows 95, step for step (D2, W4), and the last cell's twin,
 * which D2DRAW did not draw. /M:x picks the ending:
 *   k  two lines through 09h, left there        v  the same through 0Eh
 *   e  a line to handle 2                       l  one character in the last cell
 *   x  nothing written, the cursor moved        n  nothing at all
 *   f  one character in the first cell
 * and, each after the two lines through 09h:
 *   m  mode 3 set again                         s  06h's clear
 *   b  blanks in attribute 07h poked, the cursor at 24,0
 *   h  the same, the cursor at 0,0              z  NULs in attribute 07h
 *   a  blanks in attribute 1Fh                  g  in attribute 0Fh
 *   j  in attribute 00h                         q  in attribute 70h
 * Between the two steps it waits a few ticks, so that the first has been on
 * the screen. /X:n is its exit code. Where its window counts it is run with
 * /O:, or the kit's own lines would be on the screen.
 */
#include "kit.h"

const char dos_name[] = "ENDINGS";

#define CELLS 2000U
#define LAST_CELL ((24U * 80U + 79U) * 2U)
#define SEEN_TICKS 4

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

static void fill(WORD cell)
{
    WORD i;

    for (i = 0; i < CELLS; i++) {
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

int dos_main(void)
{
    static const char lines[] = "ENDINGS line one\r\nENDINGS line two\r\n$";
    static const char error[] = "ENDINGS to handle 2\r\n";
    const char *option = dos_option('M');
    char mode = option != 0 ? option[0] : 'k';
    DosRegs regs;
    int code = 0;
    int i;

    option = dos_option('X');
    for (i = 0; option != 0 && option[i] >= '0' && option[i] <= '9'; i++) {
        code = code * 10 + (option[i] - '0');
    }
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
        dos_pokew(0xB800, LAST_CELL, 0x0741);
        break;
    case 'f':
        dos_pokew(0xB800, 0, 0x0741);
        break;
    default:
        say(0x09, lines);
        break;
    }
    (void) dos_key(SEEN_TICKS);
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
        fill(0x0720);
        cursor(24, 0);
        break;
    case 'h':
        fill(0x0720);
        cursor(0, 0);
        break;
    case 'a':
        fill(0x1F20);
        cursor(0, 0);
        break;
    case 'g':
        fill(0x0F20);
        cursor(0, 0);
        break;
    case 'j':
        fill(0x0020);
        cursor(0, 0);
        break;
    case 'q':
        fill(0x7020);
        cursor(0, 0);
        break;
    case 'z':
        fill(0x0700);
        cursor(0, 0);
        break;
    default:
        break;
    }
    dos_line("left");
    dos_hex("mode", (BYTE) mode, 2);
    dos_hex("cursor", dos_peekw(0x40, 0x50), 4);
    dos_hex("first", dos_peekw(0xB800, 0), 4);
    dos_hex("last", dos_peekw(0xB800, LAST_CELL), 4);
    dos_flush();
    dos_end(0);

    return code;
}
