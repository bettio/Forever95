/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CLOSING: a DOS program that takes the close command, for what its window
 * shows while a close waits (D2CLOSE on Windows 95; D2, W7). It writes a
 * line, enables the command (INT 2Fh 168Fh, DH=0, DL=1) and asks every two
 * ticks whether a close was chosen (DH=1). /D:n ticks after one was, /M:a
 * says it will end (DH=2) and ends with 42h, /M:c takes it back (DH=3) and
 * goes on, /M:n does neither. It ends by itself with 9, /L:n ticks after its
 * start. It is run with /O:, or the kit's own lines would be on the screen.
 */
#include "kit.h"

const char dos_name[] = "CLOSING";

static WORD number(const char *digits, WORD otherwise)
{
    WORD value = 0;

    if (digits == 0) {
        return otherwise;
    }
    while (*digits >= '0' && *digits <= '9') {
        value = (WORD) (value * 10 + (WORD) (*digits - '0'));
        digits++;
    }

    return value;
}

/* Two ticks given back to the system, as a program that waits well does. */
static void pause(void)
{
    DWORD from = dos_ticks();
    DosRegs regs;

    while (dos_ticks() - from < 2) {
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
}

int dos_main(void)
{
    static const char text[] = "CLOSING running\r\n$";
    const char *option = dos_option('M');
    char mode = option != 0 ? option[0] : 'a';
    WORD delay = number(dos_option('D'), 10);
    WORD life = number(dos_option('L'), 110);
    DWORD chosen_at = 0;
    int chosen = 0;
    DosRegs regs;
    DWORD start;

    dos_regs(&regs, 0x0900);
    regs.dx = (WORD) text;
    dos_int(0x21, &regs);
    dos_regs(&regs, 0x168F);
    regs.dx = 0x0001;
    dos_int(0x2F, &regs);
    dos_show("enable", &regs);
    start = dos_ticks();
    while (dos_ticks() - start < life) {
        dos_regs(&regs, 0x168F);
        regs.dx = 0x0100;
        dos_int(0x2F, &regs);
        if (regs.ax == 0 && !chosen) {
            chosen = 1;
            chosen_at = dos_ticks();
            dos_show("chosen", &regs);
        }
        if (chosen && mode != 'n' && dos_ticks() - chosen_at >= delay) {
            dos_regs(&regs, 0x168F);
            regs.dx = mode == 'c' ? 0x0300 : 0x0200;
            dos_int(0x2F, &regs);
            dos_show(mode == 'c' ? "cancel" : "ack", &regs);
            if (mode != 'c') {
                dos_end(0);
                return 0x42;
            }
            chosen = 0;
        }
        pause();
    }
    dos_show("last_query", &regs);
    dos_end(1);

    return 9;
}
