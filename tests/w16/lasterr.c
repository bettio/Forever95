/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What went wrong last, asked of DOS by function 59h: the error and its
 * class, and which registers come back as they were, for a program may keep
 * a name's address in one.
 */
#include "kit.h"

const char w16_name[] = "W16LERR";

static void ask(const char *tag, int how)
{
    W16Regs block;

    block.ax = 0x5900;
    block.bx = 0;
    block.cx = 0x1234;
    block.dx = 0x2345;
    block.si = 0x3456;
    block.di = 0x4567;
    block.ds = block.es = w16_ds();
    w16_dos(&block, how);
    w16_line(tag);
    w16_hex("ax", block.ax, 4);
    w16_hex("bx", block.bx, 4);
    w16_hex("ch", block.cx >> 8, 2);
    w16_dec("cl", (block.cx & 0xFF) == 0x34);
    w16_dec("dx", block.dx == 0x2345);
    w16_dec("si", block.si == 0x3456);
    w16_dec("di", block.di == 0x4567);
    w16_dec("ds", block.ds == w16_ds());
    w16_dec("es", block.es == w16_ds());
    w16_dec("carry", block.flags & 1);
    w16_flush();
}

int w16_main(void)
{
    W16Regs block;

    ask("nothing", W16_INT21);
    block.ax = 0x3D00;
    block.bx = block.cx = block.si = block.di = 0;
    block.dx = (WORD) "C:\\NOBODY.TXT";
    block.ds = block.es = w16_ds();
    w16_dos(&block, W16_INT21);
    ask("nofile", W16_INT21);
    ask("again", W16_DOS3CALL);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
