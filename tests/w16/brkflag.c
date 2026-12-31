/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's function 33h as a Windows program asks it: whether every call looks
 * for Ctrl+C, read, set and changed; the drive the PC started from; the
 * version there truly is; and one past the last.
 */
#include "kit.h"

const char w16_name[] = "W16BRKFL";

static void dos_call(W16Regs *r, WORD ax, WORD dx)
{
    r->ax = ax;
    r->bx = 0;
    r->cx = 0;
    r->dx = dx;
    r->si = r->di = 0;
    r->ds = r->es = w16_ds();
    w16_dos(r, W16_INT21);
}

int w16_main(void)
{
    W16Regs r;

    dos_call(&r, 0x3300, 0x5555);
    w16_line("break");
    w16_hex("ax", r.ax, 4);
    w16_hex("dx", r.dx, 4);
    w16_dec("carry", r.flags & 1);
    w16_flush();
    dos_call(&r, 0x3301, 0x5501);
    w16_line("on");
    w16_hex("ax", r.ax, 4);
    w16_hex("dx", r.dx, 4);
    dos_call(&r, 0x3300, 0x5555);
    w16_hex("is", r.dx, 4);
    w16_flush();
    dos_call(&r, 0x3302, 0x5500);
    w16_line("change");
    w16_hex("ax", r.ax, 4);
    w16_hex("dx", r.dx, 4);
    dos_call(&r, 0x3300, 0x5555);
    w16_hex("is", r.dx, 4);
    w16_flush();
    dos_call(&r, 0x3305, 0x5555);
    w16_line("drive");
    w16_hex("ax", r.ax, 4);
    w16_hex("dx", r.dx, 4);
    w16_flush();
    dos_call(&r, 0x3306, 0x5555);
    w16_line("version");
    w16_hex("ax", r.ax, 4);
    w16_hex("bx", r.bx, 4);
    w16_hex("dx", r.dx, 4);
    w16_flush();
    dos_call(&r, 0x3307, 0x5555);
    w16_line("other");
    w16_hex("ax", r.ax, 4);
    w16_hex("dx", r.dx, 4);
    w16_dec("carry", r.flags & 1);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
