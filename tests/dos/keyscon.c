/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KEYSCON: the keys a DOS program reads when its starter gave it a file as
 * its input (D2's S01 and T24), C:\D1\KEYS.IN's "ab", CR LF, "line two",
 * CR LF, "xyzw": 0Bh says a key is there, 08h and 01h take one, 0Ah a line
 * (its CR echoed, the LF after it no key), INT 16h 00h one with its scan
 * code, 06h one when there is one; 0Bh twice takes one key into the buffer,
 * not two, so 0Ch's flush before the last 08h loses none; at the file's end
 * there is none.
 */
#include "kit.h"

const char dos_name[] = "KEYSCON";

static BYTE lines[2][22];

/* AL after a call, and ZF as 100h. */
static WORD key_call(BYTE vector, WORD ax, WORD dx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.dx = dx;
    dos_int(vector, &regs);

    return (WORD) ((regs.ax & 0xFFU) | ((regs.flags & DOS_ZERO) != 0 ? 0x100U : 0));
}

static void show_key(const char *tag, WORD answer)
{
    dos_line(tag);
    dos_hex("al", answer & 0xFFU, 2);
    dos_dec("zf", (answer & 0x100U) != 0);
    dos_flush();
}

static void show_line(const char *tag, const BYTE *line)
{
    dos_line(tag);
    dos_dec("length", (long) line[1]);
    dos_bytes("bytes", dos_ds(), (WORD) (line + 2), (WORD) (line[1] + 1));
    dos_flush();
}

int dos_main(void)
{
    WORD answers[10];
    WORD scan;
    WORD last;
    DosRegs regs;

    lines[0][0] = 20;
    lines[1][0] = 20;
    answers[0] = key_call(0x21, 0x0B00, 0);
    answers[1] = key_call(0x21, 0x0800, 0);
    answers[2] = key_call(0x21, 0x0100, 0);
    (void) key_call(0x21, 0x0A00, (WORD) lines[0]);
    (void) key_call(0x21, 0x0A00, (WORD) lines[1]);
    dos_regs(&regs, 0x0000);
    dos_int(0x16, &regs);
    scan = regs.ax;
    answers[3] = key_call(0x21, 0x06FF, 0xFF);
    answers[4] = key_call(0x21, 0x0B00, 0);
    answers[9] = key_call(0x21, 0x0B00, 0);
    answers[5] = key_call(0x21, 0x0800, 0);
    last = key_call(0x21, 0x0C08, 0);
    answers[6] = key_call(0x21, 0x0B00, 0);
    answers[7] = key_call(0x21, 0x06FF, 0xFF);
    answers[8] = key_call(0x16, 0x0100, 0);

    show_key("0B", answers[0]);
    show_key("08", answers[1]);
    show_key("01", answers[2]);
    show_line("0A_empty", lines[0]);
    show_line("0A", lines[1]);
    dos_line("16_00");
    dos_hex("ax", scan, 4);
    dos_flush();
    show_key("06", answers[3]);
    show_key("0B_once", answers[4]);
    show_key("0B_twice", answers[9]);
    show_key("08_third", answers[5]);
    show_key("0C08_last", last);
    show_key("0B_end", answers[6]);
    show_key("06_end", answers[7]);
    show_key("16_01_end", answers[8]);
    dos_end(0);

    return 0;
}
