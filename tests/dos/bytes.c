/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * BYTES: what the runner of COMMAND.COM's tests must show of an output file:
 * the directory it was started in (47h), then a tab, an escape, a
 * backslash, a blank before a CR, a blank that ends the file, and a last
 * line with no LF. It writes them to handle 1 and ends with 4Ch alone, so
 * that no line of the kit's follows them.
 */
#include "kit.h"

const char dos_name[] = "BYTES";

static const char text[] = "a \tb\x1B" "c\\d \r\nlast ";
static char directory[68] = "dir=";

int dos_main(void)
{
    DosRegs regs;
    WORD length = 4;

    dos_regs(&regs, 0x4700);
    regs.si = (WORD) (directory + 4);
    dos_int(0x21, &regs);
    while (directory[length] != '\0') {
        length++;
    }
    directory[length++] = '\r';
    directory[length++] = '\n';
    dos_regs(&regs, 0x4000);
    regs.bx = 1;
    regs.cx = length;
    regs.dx = (WORD) directory;
    dos_int(0x21, &regs);
    dos_regs(&regs, 0x4000);
    regs.bx = 1;
    regs.cx = sizeof(text) - 1;
    regs.dx = (WORD) text;
    dos_int(0x21, &regs);
    dos_regs(&regs, 0x4C00);
    dos_int(0x21, &regs);

    return 0;
}
