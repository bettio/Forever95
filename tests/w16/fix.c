/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GlobalFix and GlobalUnfix: a block that stays where it is in memory, and
 * what the lock count says of it.
 */
#include "kit.h"

const char w16_name[] = "W16FIX";

static void count(const char *tag, HGLOBAL block)
{
    w16_line(tag);
    w16_hex("flags", GlobalFlags(block), 4);
    w16_flush();
}

int w16_main(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 100);
    BYTE FAR *bytes;

    count("made", block);
    GlobalFix(block);
    count("fixed", block);
    GlobalFix(block);
    count("twice", block);
    bytes = (BYTE FAR *) GlobalLock(block);
    bytes[5] = 7;
    count("locked", block);
    GlobalUnlock(block);
    GlobalUnfix(block);
    count("once", block);
    GlobalUnfix(block);
    count("free", block);
    GlobalUnfix(block);
    count("too_often", block);
    bytes = (BYTE FAR *) GlobalLock(block);
    w16_line("kept");
    w16_dec("byte", bytes[5]);
    w16_dec("size", (int) GlobalSize(block));
    w16_flush();
    GlobalUnlock(block);
    w16_line("end");
    w16_dec("freed", GlobalFree(block) == NULL);
    w16_flush();

    return 0;
}
