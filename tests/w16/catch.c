/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* Catch and Throw: Catch answers 0, then the value thrown five calls deeper. */
#include "kit.h"

const char w16_name[] = "W16CATCH";

static CATCHBUF where;

static int deep(int n)
{
    if (n == 0) {
        Throw(where, 7);
    }
    return deep(n - 1) + 1;
}

int w16_main(void)
{
    static int passes;
    int answer;

    passes++;
    answer = Catch(where);
    w16_line("catch");
    w16_dec("answer", answer);
    w16_dec("passes", passes);
    w16_flush();
    if (answer == 0) {
        deep(5);
        w16_line("not_reached");
        w16_flush();
    }
    return 28;
}
