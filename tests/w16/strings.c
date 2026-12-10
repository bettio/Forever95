/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's strings and copies: lstrcpy, lstrcat and lstrcpyn and what they
 * answer, hmemcpy across a block's tiles, IsDBCSLeadByte, SetErrorMode's
 * previous mode, OutputDebugString and Yield.
 */
#include "kit.h"

const char w16_name[] = "W16STR";

static BYTE FAR *at(WORD selector, WORD offset)
{
    return (BYTE FAR *) MAKELP(selector, offset);
}

int w16_main(void)
{
    static char a[32];
    static char b[32];
    LPSTR r;
    HGLOBAL g;
    WORD sel;
    WORD i;
    int same = 1;

    r = lstrcpy(a, "abc");
    w16_line("lstrcpy");
    w16_text("text", a);
    w16_dec("ret_is_dest", r == (LPSTR) a);
    w16_flush();
    r = lstrcat(a, "def");
    w16_line("lstrcat");
    w16_text("text", a);
    w16_dec("ret_is_dest", r == (LPSTR) a);
    w16_flush();
    r = lstrcpyn(b, "123456", 4);
    w16_line("lstrcpyn");
    w16_text("text", b);
    w16_dec("ret_is_dest", r == (LPSTR) b);
    w16_flush();
    lstrcpyn(b, "xy", 0);
    w16_line("lstrcpyn_0");
    w16_text("text", b);
    w16_flush();

    /*
     * Four tiles: 200h bytes from the first's last 100h into the second, copied
     * across the third's end into the fourth.
     */
    g = GlobalAlloc(GMEM_MOVEABLE, 0x40000L);
    sel = SELECTOROF(GlobalLock(g));
    for (i = 0; i < 0x100; i++) {
        *at(sel, 0xFF00 + i) = (BYTE) i;
        *at(sel + 8, i) = (BYTE) (0xFF - i);
    }
    hmemcpy(MAKELP(sel + 16, 0xFFF0), MAKELP(sel, 0xFF00), 0x200L);
    for (i = 0; i < 0x10; i++) {
        same = same && *at(sel + 16, 0xFFF0 + i) == (BYTE) i;
    }
    for (i = 0x10; i < 0x100; i++) {
        same = same && *at(sel + 24, i - 0x10) == (BYTE) i;
    }
    for (i = 0; i < 0x100; i++) {
        same = same && *at(sel + 24, 0xF0 + i) == (BYTE) (0xFF - i);
    }
    GlobalUnlock(g);
    GlobalFree(g);
    w16_line("hmemcpy");
    w16_dec("across_tiles", same);
    w16_flush();

    w16_line("isdbcsleadbyte");
    w16_dec("x81", IsDBCSLeadByte(0x81));
    w16_dec("x41", IsDBCSLeadByte(0x41));
    w16_flush();
    w16_line("seterrormode");
    w16_hex("first", SetErrorMode(1), 4);
    w16_hex("then", SetErrorMode(0), 4);
    w16_flush();
    OutputDebugString("W16STR: a debug string\r\n");
    Yield();
    w16_line("done");
    w16_dec("debug_and_yield", 1);
    w16_flush();
    return 25;
}
