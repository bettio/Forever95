/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1SCR.EXE: the DOS child of D1CON. It marks rows 0, 23 and 24 straight in
 * video memory, sets a block cursor with INT 10h 01h, puts the cursor at row
 * 10, column 5 with 02h, prints a line through DOS, and ends with 6: the
 * parent then reads its console back.
 */
#include "kit.h"

const char dos_name[] = "D1SCR";

static void mark(WORD row, const char *text, BYTE attribute)
{
    WORD i;

    for (i = 0; text[i] != '\0'; i++) {
        dos_pokew(0xB800, (WORD) ((row * 80 + 2 + i) * 2), (WORD) ((attribute << 8) | (BYTE) text[i]));
    }
}

int dos_main(void)
{
    static const char line[] = "D1SCR DOS LINE\r\n";
    DosRegs regs;

    mark(0, "ROW00 B800", 0x1F);
    mark(23, "ROW23 B800", 0x2E);
    mark(24, "ROW24 B800", 0x4F);
    dos_regs(&regs, 0x0100);
    regs.cx = 0x000F;
    dos_int(0x10, &regs);
    dos_regs(&regs, 0x0200);
    regs.bx = 0;
    regs.dx = 0x0A05;
    dos_int(0x10, &regs);
    dos_regs(&regs, 0x4000);
    regs.bx = 1;
    regs.cx = sizeof(line) - 1;
    regs.dx = (WORD) line;
    dos_int(0x21, &regs);
    dos_end(0);

    return 6;
}
