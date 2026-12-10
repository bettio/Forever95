/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The global heap's calls (W1: Q101GMEM): for each kind and size of block,
 * the handle and selector GlobalAlloc and GlobalLock give, the size, flags
 * and limits, GlobalUnlock, a reallocation 4000 bytes larger, and GlobalFree;
 * then LockSegment of the program's own data, and the free space. Handles
 * and selectors are ours, so they are shown by what they equal; the calls
 * run in order, where W1's probe read GlobalFlags before GlobalUnlock.
 */
#include "kit.h"

const char w16_name[] = "W16GMEM";

WORD gmem_limit(WORD selector);

static void one(WORD flags, DWORD size)
{
    HGLOBAL h;
    HGLOBAL h2;
    void FAR *p;
    DWORD gh;
    WORD sel;
    BOOL locked;

    h = GlobalAlloc(flags, size);
    p = GlobalLock(h);
    sel = SELECTOROF(p);
    gh = GlobalHandle(sel);
    w16_line("alloc");
    w16_hex("flags", flags, 4);
    w16_hex("size", size, 8);
    w16_dec("h_is_sel_minus_1", sel == 0 || (WORD) h == sel - 1);
    w16_hex("offset", OFFSETOF(p), 4);
    w16_hex("gsize", GlobalSize(h), 8);
    w16_hex("gflags", GlobalFlags(h), 4);
    w16_dec("ghandle_is_h_sel", gh == MAKELONG((WORD) h, sel));
    w16_hex("limit", gmem_limit(sel), 4);
    w16_flush();
    if (size > 0x10000L && sel != 0) {
        w16_line("tile");
        w16_hex("next_limit", gmem_limit(sel + 8), 4);
        w16_flush();
    }
    locked = GlobalUnlock(h);
    w16_line("unlock");
    w16_dec("answer", locked);
    w16_hex("gflags", GlobalFlags(h), 4);
    w16_flush();
    h2 = GlobalReAlloc(h, size + 4000, GMEM_MOVEABLE);
    p = GlobalLock(h2);
    w16_line("realloc");
    w16_dec("same", h2 == h);
    w16_dec("h_is_sel_minus_1", (WORD) h2 == SELECTOROF(p) - 1);
    w16_hex("gsize", GlobalSize(h2), 8);
    w16_flush();
    GlobalUnlock(h2);
    w16_line("free");
    w16_hex("answer", (WORD) GlobalFree(h2), 4);
    w16_flush();
}

int w16_main(void)
{
    WORD ds = w16_ds();
    DWORD gh = GlobalHandle(ds);

    w16_line("ds");
    w16_dec("ghandle_is_ds", gh == MAKELONG(ds - 1, ds));
    w16_dec("gsize_is_limit_plus_1", GlobalSize((HGLOBAL) LOWORD(gh)) == (DWORD) gmem_limit(ds) + 1);
    w16_flush();
    one(GMEM_FIXED, 16);
    one(GMEM_MOVEABLE, 16);
    one(GMEM_MOVEABLE | GMEM_DISCARDABLE, 16);
    one(GMEM_FIXED | GMEM_ZEROINIT, 100);
    one(GMEM_MOVEABLE | GMEM_ZEROINIT, 1);
    one(GMEM_MOVEABLE, 0);
    one(GMEM_MOVEABLE | GMEM_DDESHARE, 64);
    one(GMEM_FIXED, 65536L);
    one(GMEM_MOVEABLE, 100000L);
    one(GMEM_FIXED, 0x30000L);
    w16_line("locksegment");
    w16_dec("answer_is_ds_handle", (WORD) LockSegment((UINT) -1) == ds - 1);
    w16_flush();
    UnlockSegment((UINT) -1);
    w16_line("getfreespace");
    w16_dec("at_least_700000", GetFreeSpace(0) >= 700000L);
    w16_dec("compact_at_least_700000", GlobalCompact(0) >= 700000L);
    w16_flush();
    return 21;
}
