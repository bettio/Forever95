/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * AnsiPrev and AnsiNext at the edges: a start that lies behind the position
 * or in another segment, the first byte of a segment, text's end, and
 * pointers that name nothing.
 */
#include "kit.h"

const char w16_name[] = "W16STEP";

static char text[24] = "0123456789abcdefghij";

/* The answer's offset from the position asked about, and whose segment it is in: 1 the position's, 2 none. */
static void prev(const char *tag, LPCSTR start, LPCSTR now)
{
    LPSTR answer = AnsiPrev(start, now);

    w16_line(tag);
    w16_dec("off", answer != NULL ? (int) (OFFSETOF(answer) - OFFSETOF(now)) : 0);
    w16_dec("seg", answer == NULL ? 2 : SELECTOROF(answer) == SELECTOROF(now));
    w16_flush();
}

static void next(const char *tag, LPCSTR now)
{
    LPSTR answer = AnsiNext(now);

    w16_line(tag);
    w16_dec("off", answer != NULL ? (int) (OFFSETOF(answer) - OFFSETOF(now)) : 0);
    w16_dec("seg", answer == NULL ? 2 : SELECTOROF(answer) == SELECTOROF(now));
    w16_flush();
}

int w16_main(void)
{
    LPSTR block = GlobalLock(GlobalAlloc(GMEM_MOVEABLE, 64));
    LPSTR beyond = (LPSTR) MAKELP(SELECTOROF(block), 0x4000);

    lstrcpy(block, "abc");
    prev("inside", text, text + 5);
    prev("at", text + 5, text + 5);
    prev("behind1", text + 6, text + 5);
    prev("behind", text + 15, text + 5);
    prev("other", block, text + 5);
    prev("first", text, block);
    prev("firstat", block, block);
    prev("nostart", NULL, text + 5);
    prev("badstart", beyond, text + 5);
    prev("nowhere", text, NULL);
    prev("badnow", text, beyond);
    prev("bothbad", beyond, beyond);
    next("char", text);
    next("end", text + 20);
    next("null", NULL);
    next("bad", beyond);
    next("nosel", (LPCSTR) MAKELP(0x0FFF, 0));
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
