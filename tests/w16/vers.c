/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Versions and flags as a 16-bit program sees them (W1: Q101VERS):
 * GetVersion, GetWinFlags, KERNEL's constants, and DOS's two version calls
 * through DOS3Call and a raw INT 21h, which answer alike.
 */
#include "kit.h"

const char w16_name[] = "W16VERS";

WORD vers_winflags(void);
WORD vers_ahincr(void);
WORD vers_ahshift(void);

static void call(const char *tag, WORD ax, int how)
{
    W16Regs r;
    unsigned at;

    for (at = 0; at < sizeof(r) / sizeof(WORD); at++) {
        ((WORD *) &r)[at] = 0;
    }
    r.ax = ax;
    r.ds = w16_ds();
    r.es = w16_ds();
    w16_dos(&r, how);
    w16_line(tag);
    w16_dec("how", how);
    w16_hex("ax", r.ax, 4);
    w16_hex("bx", r.bx, 4);
    w16_hex("cx", r.cx, 4);
    w16_hex("dx", r.dx, 4);
    w16_hex("si", r.si, 4);
    w16_hex("di", r.di, 4);
    w16_dec("es_is_ds", r.es == w16_ds());
    w16_dec("cf", r.flags & 1);
    w16_flush();
}

int w16_main(void)
{
    w16_line("getversion");
    w16_hex("dx:ax", GetVersion(), 8);
    w16_flush();
    w16_line("getwinflags");
    w16_hex("dx:ax", GetWinFlags(), 8);
    w16_flush();
    w16_line("constants");
    w16_hex("winflags", vers_winflags(), 4);
    w16_hex("ahincr", vers_ahincr(), 4);
    w16_hex("ahshift", vers_ahshift(), 4);
    w16_flush();
    call("int21_30", 0x3000, W16_DOS3CALL);
    call("int21_30", 0x3000, W16_INT21);
    call("int21_3306", 0x3306, W16_DOS3CALL);
    call("int21_3306", 0x3306, W16_INT21);
    return 20;
}
