/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D2MODE: the text modes a DOS program can ask for: 80 by 25, 40 by 25, 50
 * lines, 28 lines, 43 lines, and 80 by 25 again. Each step's line gives the
 * BIOS data area's mode, columns, rows and character height after it.
 *
 * Given a word, HOLD, each step stays two seconds, with every row's number at
 * its end, so that the console and the window it is shown in can be read; on
 * Windows 95 each stayed four.
 */
#include "kit.h"

const char dos_name[] = "D2MODE";

#define HOLD_TICKS 36
#define VIDEO 0xB800
#define DATA 0x0040

static int held;

static void video(WORD ax, WORD bx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    dos_int(0x10, &regs);
}

static void number_rows(void)
{
    WORD columns = dos_peekw(DATA, 0x4A);
    WORD rows = (WORD) (dos_peek(DATA, 0x84) + 1);
    WORD row;

    for (row = 1; row <= rows; row++) {
        WORD end = (WORD) (row * columns * 2);

        dos_pokew(VIDEO, (WORD) (end - 4), (WORD) (0x0730 + row / 10));
        dos_pokew(VIDEO, (WORD) (end - 2), (WORD) (0x0730 + row % 10));
    }
}

static void step(const char *tag)
{
    DosRegs regs;
    const char *text;

    for (text = tag; *text != '\0'; text++) {
        dos_regs(&regs, (WORD) (0x0E00 | (BYTE) *text));
        regs.bx = 0x0007;
        dos_int(0x10, &regs);
    }
    dos_line(tag);
    dos_regs(&regs, 0x0F00);
    dos_int(0x10, &regs);
    dos_hex("mode", regs.ax & 0xFF, 2);
    dos_dec("cols", dos_peekw(DATA, 0x4A));
    dos_dec("rows", dos_peek(DATA, 0x84) + 1);
    dos_dec("char_height", dos_peekw(DATA, 0x85));
    dos_dec("page_bytes", dos_peekw(DATA, 0x4C));
    dos_hex("cursor", dos_peekw(DATA, 0x50), 4);
    dos_flush();
    if (held) {
        number_rows();
        (void) dos_key(HOLD_TICKS);
    }
}

int dos_main(void)
{
    held = dos_argument()[0] != '\0';
    video(0x0003, 0);
    step("m3");
    video(0x0001, 0);
    step("m1");
    video(0x0003, 0);
    video(0x1112, 0);
    step("l50");
    video(0x0003, 0);
    video(0x1111, 0);
    step("l28");
    video(0x1201, 0x0030);
    video(0x0003, 0);
    video(0x1112, 0);
    step("l43");
    video(0x1202, 0x0030);
    video(0x0003, 0);
    step("back");
    dos_end(0);

    return 0;
}
