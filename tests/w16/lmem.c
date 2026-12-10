/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The local heap's calls (W1: Q101LMEM): fixed and moveable blocks in the
 * program's own heap, their addresses shown from the heap's start, which
 * depends on the program's size; then a heap made in a block of its own,
 * its bytes as LocalInit and two allocations leave them. The calls run in
 * order, where W1's probe read LocalFlags before LocalUnlock.
 */
#include "kit.h"

const char w16_name[] = "W16LMEM";

WORD lmem_local_in(WORD segment, WORD flags, WORD size);

static WORD word_at(WORD selector, WORD offset)
{
    return *(WORD FAR *) MAKELP(selector, offset);
}

/* @p count bytes from @p selector :0, 32 a line, as W1's probe dumped them. */
static void dump(WORD selector, int count)
{
    char text[65];
    int line;
    int at;

    for (line = 0; line < count; line += 32) {
        for (at = 0; at < 32; at++) {
            BYTE value = *(BYTE FAR *) MAKELP(selector, line + at);

            text[2 * at] = "0123456789ABCDEF"[value >> 4];
            text[2 * at + 1] = "0123456789ABCDEF"[value & 15];
        }
        text[64] = '\0';
        w16_line("seg");
        w16_hex("at", line, 4);
        w16_text("bytes", text);
        w16_flush();
    }
}

int w16_main(void)
{
    WORD heap = word_at(w16_ds(), 6);
    HLOCAL f1, f2, m1, m2, z1, e1;
    void NEAR *p;
    HGLOBAL g;
    WORD sel;
    WORD a1, a2;
    BOOL locked;
    BOOL ok;

    f1 = LocalAlloc(LMEM_FIXED, 10);
    f2 = LocalAlloc(LMEM_FIXED, 10);
    w16_line("fixed");
    w16_hex("f1_from_heap", (WORD) f1 - heap, 4);
    w16_hex("f2_from_heap", (WORD) f2 - heap, 4);
    w16_dec("size1", LocalSize(f1));
    w16_hex("flags1", LocalFlags(f1), 4);
    w16_flush();
    m1 = LocalAlloc(LMEM_MOVEABLE, 10);
    p = LocalLock(m1);
    w16_line("moveable");
    w16_hex("h_from_heap", (WORD) m1 - heap, 4);
    w16_hex("lock_from_heap", (WORD) p - heap, 4);
    w16_dec("size", LocalSize(m1));
    w16_hex("flags", LocalFlags(m1), 4);
    w16_dec("handle_of_ptr_is_h", LocalHandle((WORD) p) == m1);
    w16_flush();
    locked = LocalUnlock(m1);
    w16_line("unlock");
    w16_dec("answer", locked);
    w16_hex("flags", LocalFlags(m1), 4);
    w16_flush();
    m2 = LocalReAlloc(m1, 300, LMEM_MOVEABLE);
    p = LocalLock(m2);
    w16_line("realloc");
    w16_dec("same", m2 == m1);
    w16_hex("lock_from_heap", (WORD) p - heap, 4);
    w16_dec("size", LocalSize(m2));
    w16_flush();
    LocalUnlock(m2);
    z1 = LocalAlloc(LMEM_FIXED | LMEM_ZEROINIT, 0);
    e1 = LocalAlloc(LMEM_MOVEABLE, 0);
    w16_line("zero");
    w16_hex("fixed0", (WORD) z1, 4);
    w16_dec("size", LocalSize(z1));
    w16_hex("moveable0_from_heap", (WORD) e1 - heap, 4);
    w16_hex("flags", LocalFlags(e1), 4);
    w16_flush();
    w16_line("free");
    w16_hex("f1", (WORD) LocalFree(f1), 4);
    w16_hex("m2", (WORD) LocalFree(m2), 4);
    w16_hex("z1", (WORD) LocalFree(z1), 4);
    w16_hex("e1", (WORD) LocalFree(e1), 4);
    w16_flush();

    g = GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, 4096);
    sel = SELECTOROF(GlobalLock(g));
    ok = LocalInit(sel, 16, 4095);
    w16_line("localinit");
    w16_dec("answer", ok);
    w16_flush();
    dump(sel, 64);
    a1 = lmem_local_in(sel, LMEM_FIXED, 32);
    a2 = lmem_local_in(sel, LMEM_MOVEABLE, 32);
    w16_line("localalloc_in");
    w16_hex("fixed", a1, 4);
    w16_hex("moveable", a2, 4);
    w16_flush();
    dump(sel, 128);
    w16_line("globalfree");
    w16_hex("answer", (WORD) GlobalFree(g), 4);
    w16_flush();
    return 22;
}
