/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CHARS.EXE: DOS's character input (ADR-310), D1CHR's calls in an order keys
 * typed ahead cannot change: 01h, 08h, 07h, 06h with DL=FFh, 0Bh with keys
 * left; 0Ah with BS, with Esc and past its length; 3Fh on CON with a line,
 * an extended key through 08h, 3Fh with ^Z and after it; 0Bh with none left;
 * 3300h and 3301h. Each line has the call's answer, the cursor, and the
 * text of its row and of the row above, as the echo left them.
 */
#include "kit.h"

const char dos_name[] = "CHARS";

static char line[64];

/* Row @p row's first 32 characters, the spaces at their end left off. */
static void row_text(const char *key, WORD row)
{
    char text[33];
    int i;
    int end = 0;

    for (i = 0; i < 32; i++) {
        text[i] = (char) dos_peek(0xB800, (WORD) ((row * 80U + (WORD) i) * 2U));
        if (text[i] != ' ') {
            end = i + 1;
        }
    }
    text[end] = '\0';
    dos_text(key, text);
}

/* The cursor, with its row's text, and the row above's when @p above. */
static void where(int above)
{
    DosRegs regs;

    dos_regs(&regs, 0x0300);
    dos_int(0x10, &regs);
    dos_hex("at", regs.dx, 4);
    row_text("row", (WORD) (regs.dx >> 8));
    if (above) {
        row_text("above", (WORD) ((regs.dx >> 8) - 1U));
    }
}

static WORD call(WORD ax, WORD dx, DosRegs *regs)
{
    dos_regs(regs, ax);
    regs->dx = dx;
    dos_int(0x21, regs);

    return regs->ax;
}

/* 0Ah into a buffer of @p size: what it got, and the line. */
static void buffered(const char *tag, BYTE size)
{
    DosRegs regs;
    BYTE got;
    BYTE i;
    char text[32];

    line[0] = (char) size;
    (void) call(0x0A00, (WORD) line, &regs);
    got = (BYTE) line[1];
    for (i = 0; i < got && i < sizeof(text) - 1U; i++) {
        text[i] = line[2 + i];
    }
    text[i] = '\0';
    dos_line(tag);
    dos_dec("got", got);
    dos_text("line", text);
    where(1);
    dos_flush();
}

/* 3Fh on handle 0, CON, for @p count bytes: the count, the bytes, the cursor. */
static void read_con(const char *tag, WORD count)
{
    DosRegs regs;

    dos_regs(&regs, 0x3F00);
    regs.bx = 0;
    regs.cx = count;
    regs.dx = (WORD) line;
    line[0] = 0;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", regs.flags & DOS_CARRY);
    dos_bytes("bytes", dos_ds(), (WORD) line, regs.ax != 0 ? regs.ax : 1U);
    where(1);
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;

    dos_line("01");
    dos_hex("ax", call(0x0100, 0, &regs), 4);
    where(1);
    dos_flush();
    dos_line("08");
    dos_hex("ax", call(0x0800, 0, &regs), 4);
    where(0);
    dos_flush();
    dos_line("07");
    dos_hex("ax", call(0x0700, 0, &regs), 4);
    where(0);
    dos_flush();
    dos_line("06");
    dos_hex("ax", call(0x0600, 0x00FF, &regs), 4);
    dos_dec("zf", (regs.flags & DOS_ZERO) != 0);
    dos_flush();
    dos_line("0b");
    dos_hex("ax", call(0x0B00, 0, &regs), 4);
    dos_flush();
    buffered("0a_edit", 20);
    buffered("0a_escape", 20);
    buffered("0a_long", 5);
    read_con("3f_line", 64);
    dos_line("08_f1");
    dos_hex("ax", call(0x0800, 0, &regs), 4);
    dos_hex("then", call(0x0800, 0, &regs), 4);
    dos_flush();
    read_con("3f_ctrlz", 64);
    read_con("3f_after", 64);
    dos_line("0b_none");
    dos_hex("ax", call(0x0B00, 0, &regs), 4);
    dos_flush();
    dos_line("3300");
    (void) call(0x3300, 0, &regs);
    dos_hex("dx", regs.dx, 4);
    (void) call(0x3301, 0x0001, &regs);
    (void) call(0x3300, 0, &regs);
    dos_hex("on", regs.dx, 4);
    dos_flush();
    dos_end(0);

    return 10;
}
