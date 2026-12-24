/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * How the programs that ask WINMM for many answers report them: each one that is
 * not as expected in a line of its own, and at the end how many were asked for.
 * Like app_support.h, everything here is static.
 */

#ifndef APP_ANSWERS_H
#define APP_ANSWERS_H

#include "app_support.h"

static unsigned long asked;
static unsigned long others;

static void say(const char *what)
{
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), what);
}

static void say_number(unsigned long number)
{
    char digits[11];

    app_dec(number, digits);
    say(digits);
}

static void expect(const char *what, unsigned long got, unsigned long wanted)
{
    asked++;
    if (got != wanted) {
        others++;
        say(what);
        say(": ");
        say_number(got);
        say(", not ");
        say_number(wanted);
        say("\r\n");
    }
}

/* Says how many answers there were, and ends the program: 0 when each was as expected. */
static void answers_end(void)
{
    say_number(asked);
    say(" answers, ");
    say_number(others);
    say(" others\r\n");
    ExitProcess(others != 0);
}

#endif /* APP_ANSWERS_H */
