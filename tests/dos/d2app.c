/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D2APP: the part of D2's D2APP that COMMAND.COM's tests see. It writes
 * "D2APP NAME running" with 09h, NAME the first eight characters of the
 * base name its environment gives it, as Windows 95 showed D2's copies of it
 * under other names ("D2APP LONGPR~1 running", D2's T15); waits four
 * seconds, or the seconds /W:n gives, whatever is typed; and ends with the
 * code /X:n gives, 0 without it. D2's own also wrote what it found to a file
 * of its own, which no test here reads.
 */
#include "kit.h"

const char dos_name[] = "D2APP";

#define TICKS_A_SECOND 18U

static char base[9];
static char text[32];

/* The base name of the path after the environment's strings, eight characters at most. */
static void base_name(WORD psp)
{
    WORD env = dos_peekw(psp, 0x2C);
    WORD at = 0;
    WORD from;
    int n = 0;

    while (dos_peek(env, at) != 0) {
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    /* An empty environment is two NULs; then the count word, then the path. */
    at = (WORD) (at == 0 ? 4 : at + 3);
    from = at;
    while (dos_peek(env, at) != 0) {
        BYTE c = dos_peek(env, at);

        if (c == '\\' || c == ':') {
            from = (WORD) (at + 1);
        }
        at++;
    }
    while (n < 8) {
        BYTE c = dos_peek(env, (WORD) (from + n));

        if (c == 0 || c == '.') {
            break;
        }
        base[n++] = (char) c;
    }
    base[n] = '\0';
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

static void banner(void)
{
    static const char first[] = "D2APP ";
    static const char second[] = " running\r\n$";
    DosRegs regs;
    int n = 0;
    int i;

    for (i = 0; first[i] != '\0'; i++) {
        text[n++] = first[i];
    }
    for (i = 0; base[i] != '\0'; i++) {
        text[n++] = base[i];
    }
    for (i = 0; second[i] != '\0'; i++) {
        text[n++] = second[i];
    }
    dos_regs(&regs, 0x0900);
    regs.dx = (WORD) text;
    dos_int(0x21, &regs);
}

/* @p seconds by the BIOS's tick count, the time slice given away between looks. */
static void wait_seconds(WORD seconds)
{
    WORD start = dos_peekw(0x40, 0x6C);
    WORD ticks = (WORD) (seconds * TICKS_A_SECOND);
    DosRegs regs;

    while ((WORD) (dos_peekw(0x40, 0x6C) - start) < ticks) {
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
}

int dos_main(void)
{
    DosRegs regs;
    const char *option;
    WORD seconds = 4;
    WORD code = 0;

    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    base_name(regs.bx);
    banner();
    option = dos_option('W');
    if (option != 0) {
        seconds = number(option);
    }
    wait_seconds(seconds);
    option = dos_option('X');
    if (option != 0) {
        code = number(option);
    }
    dos_regs(&regs, (WORD) (0x4C00 | (code & 0xFF)));
    dos_int(0x21, &regs);

    return 0;
}
