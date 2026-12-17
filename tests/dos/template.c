/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TEMPLATE: 0Ah's editing keys over the line before (ADR-332). Lines are
 * read into one buffer, which keeps each as the next one's template, as
 * COMMAND.COM's does; each line's length and text are written. Windows 95's
 * COMMAND.COM showed F1, F3 and Esc (D2's CT); the other keys are as DOS
 * documents them.
 */
#include "kit.h"

const char dos_name[] = "TEMPLATE";

/* The lines the runner types. */
#define LINES 11
/* What a line may hold, its CR after it. */
#define LINE_ROOM 20

static char buffer[LINE_ROOM + 3];

int dos_main(void)
{
    DosRegs regs;
    int i;

    buffer[0] = LINE_ROOM;
    buffer[1] = 0;
    for (i = 0; i < LINES; i++) {
        dos_regs(&regs, 0x0A00);
        regs.dx = (WORD) buffer;
        dos_int(0x21, &regs);
        dos_line("line");
        dos_dec("n", i);
        dos_dec("len", (BYTE) buffer[1]);
        dos_ftext("text", dos_ds(), (WORD) (buffer + 2), (BYTE) buffer[1]);
        dos_flush();
    }
    dos_end(0);

    return 10;
}
