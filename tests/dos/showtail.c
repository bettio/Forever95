/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHOWTAIL: stands for COMMAND.COM on a test disk where Windows starts
 * batch files through COMSPEC's interpreter (ADR-328): it writes the tail it
 * was given, and its environment's COMSPEC and CMDLINE, and ends.
 */
#include "kit.h"

const char dos_name[] = "SHOWTAIL";

/* The value of @p name= in the environment at @p env, as a field; "-" for none. */
static void variable(WORD env, const char *name)
{
    WORD at = 0;

    while (dos_peek(env, at) != 0) {
        WORD start = at;
        int i = 0;

        while (name[i] != '\0' && dos_peek(env, (WORD) (at + i)) == (BYTE) name[i]) {
            i++;
        }
        if (name[i] == '\0' && dos_peek(env, (WORD) (at + i)) == '=') {
            dos_ftext(name, env, (WORD) (at + i + 1), 100);
            return;
        }
        at = start;
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    dos_text(name, "-");
}

int dos_main(void)
{
    DosRegs regs;
    WORD psp;
    WORD count;

    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    psp = regs.bx;
    count = dos_peek(psp, 0x80);
    dos_line("tail");
    dos_dec("len", count);
    dos_ftext("t", psp, 0x81, count);
    dos_flush();
    dos_line("env");
    variable(dos_peekw(psp, 0x2C), "COMSPEC");
    variable(dos_peekw(psp, 0x2C), "CMDLINE");
    dos_flush();
    dos_end(0);

    return 0;
}
