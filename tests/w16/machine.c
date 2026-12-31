/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What DOS says of a network: the PC's name, 15 characters with blanks behind
 * it, and that neither a printer nor a drive is a network's.
 */
#include "kit.h"

const char w16_name[] = "W16MACH";

static char room[20];

static void ask(const char *tag, WORD ax, WORD bx)
{
    W16Regs block;
    int i, length, named;

    for (i = 0; i < 20; i++) {
        room[i] = '#';
    }
    room[19] = '\0';
    block.ax = ax;
    block.bx = bx;
    block.cx = 0x1234;
    block.dx = (WORD) room;
    block.si = (WORD) room;
    block.di = (WORD) room;
    block.ds = block.es = w16_ds();
    w16_dos(&block, W16_INT21);
    for (length = 0; room[length] != '\0'; length++) {
    }
    for (named = 0; named < length && room[named] != ' '; named++) {
    }
    w16_line(tag);
    w16_hex("ax", block.ax, 4);
    w16_hex("cx", block.cx, 4);
    w16_dec("carry", block.flags & 1);
    w16_dec("length", length);
    w16_dec("named", named > 0 && room[0] != '#');
    w16_dec("blank", length > 0 && room[length - 1] == ' ');
    w16_flush();
}

int w16_main(void)
{
    ask("name", 0x5E00, 0);
    ask("printer", 0x5E02, 0);
    ask("mode", 0x5F00, 4);
    ask("list", 0x5F02, 0);
    ask("cancel", 0x5F04, 0);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
