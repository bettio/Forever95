/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KNOWN: what a DOS program finds of the settings Windows 95 keeps for a
 * program it knows by name. Copies of it carry such names, as D2APP's did on
 * Windows 95 (D2, W6): its tail, the directory it runs in, and the two
 * titles INT 2Fh 168Eh gives back, the application's and the virtual
 * machine's. /T:text sets the application's title first, as D1TITLE did;
 * /W:n waits n BIOS ticks before the end, so that its window can be read
 * while it runs.
 */
#include "kit.h"

const char dos_name[] = "KNOWN";

static char text[80];
static char given[80];

static void show_title(const char *tag, WORD which)
{
    DosRegs regs;

    text[0] = '\0';
    dos_regs(&regs, 0x168E);
    regs.dx = which;
    regs.cx = sizeof(text) - 1;
    regs.di = (WORD) text;
    dos_int(0x2F, &regs);
    text[sizeof(text) - 1] = '\0';
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_text("text", text);
    dos_flush();
}

int dos_main(void)
{
    const char *option;
    DosRegs regs;
    WORD wait = 0;
    WORD count;
    WORD psp;
    int i;

    option = dos_option('W');
    for (i = 0; option != 0 && option[i] >= '0' && option[i] <= '9'; i++) {
        wait = (WORD) (wait * 10 + (WORD) (option[i] - '0'));
    }
    option = dos_option('T');
    if (option != 0) {
        for (i = 0; option[i] != '\0' && i < (int) sizeof(given) - 1; i++) {
            given[i] = option[i];
        }
        given[i] = '\0';
        dos_regs(&regs, 0x168E);
        regs.dx = 0x0000;
        regs.di = (WORD) given;
        dos_int(0x2F, &regs);
    }

    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    psp = regs.bx;

    count = dos_peek(psp, 0x80);
    dos_line("tail");
    dos_dec("len", count);
    dos_ftext("a", psp, 0x81, (WORD) (count > 60 ? 60 : count));
    dos_flush();

    dos_regs(&regs, 0x1900);
    dos_int(0x21, &regs);
    dos_line("cwd");
    dos_dec("drive", regs.ax & 0xFF);
    text[0] = '\0';
    dos_regs(&regs, 0x4700);
    regs.si = (WORD) text;
    dos_int(0x21, &regs);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_text("dir", text);
    dos_flush();

    show_title("title_app", 0x0002);
    show_title("title_vm", 0x0003);
    if (wait != 0) {
        (void) dos_key(wait);
    }
    dos_end(0);

    return 0;
}
