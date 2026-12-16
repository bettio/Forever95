/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KEYSIN: the keyboard functions with handle 0 a file, as COMMAND.COM makes
 * it for a command's < and | (D2's T11, "echo. | date"): 0Bh, 06h, 08h and
 * 01h take its bytes as they are, 0Ah its lines, with the editor's keys in
 * them working as typed and an LF after a line's CR passed over; past the
 * file's end, what each gives. Handle 1 is a file too, so what they echo is
 * read back.
 */
#include "kit.h"

const char dos_name[] = "KEYSIN";

#define LINES 3
#define LINE_SIZE 22

static const char in_path[] = "C:\\KEYSIN.TXT";
static const char out_path[] = "C:\\KEYSOUT.TXT";
static const char text[] = "q\r\nline one\r\nab\bc\r\nZ";
static BYTE lines[LINES][LINE_SIZE];
static BYTE echoed[64];

static WORD call(WORD ax, WORD bx, WORD cx, WORD dx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    regs.cx = cx;
    regs.dx = dx;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.ax;
}

/* AL after a call, and ZF as 100h. */
static WORD key_call(WORD ax, WORD dx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.dx = dx;
    dos_int(0x21, &regs);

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
    WORD saved_in;
    WORD saved_out;
    WORD in;
    WORD out;
    WORD count;
    int i;

    out = call(0x3C00, 0, 0, (WORD) in_path);
    (void) call(0x4000, out, sizeof(text) - 1, (WORD) text);
    (void) call(0x3E00, out, 0, 0);
    saved_in = call(0x4500, 0, 0, 0);
    saved_out = call(0x4500, 1, 0, 0);
    in = call(0x3D00, 0, 0, (WORD) in_path);
    out = call(0x3C00, 0, 0, (WORD) out_path);
    (void) call(0x4600, in, 0, 0);
    (void) call(0x4600, out, 1, 0);
    for (i = 0; i < LINES; i++) {
        lines[i][0] = LINE_SIZE - 2;
        lines[i][1] = 0xEE;
    }

    answers[0] = key_call(0x0B00, 0);
    answers[1] = key_call(0x0800, 0);
    answers[2] = key_call(0x0100, 0);
    (void) key_call(0x0A00, (WORD) lines[0]);
    (void) key_call(0x0A00, (WORD) lines[1]);
    answers[3] = key_call(0x06FF, 0xFF);
    answers[8] = key_call(0x06FF, 0xFF);
    answers[4] = key_call(0x06FF, 0xFF);
    answers[5] = key_call(0x0B00, 0);
    answers[6] = key_call(0x0800, 0);
    answers[7] = key_call(0x0700, 0);
    (void) key_call(0x0A00, (WORD) lines[2]);

    (void) call(0x4600, saved_in, 0, 0);
    (void) call(0x4600, saved_out, 1, 0);
    (void) call(0x3E00, in, 0, 0);
    (void) call(0x3E00, out, 0, 0);
    (void) call(0x3E00, saved_in, 0, 0);
    (void) call(0x3E00, saved_out, 0, 0);

    show_key("0B", answers[0]);
    show_key("08", answers[1]);
    show_key("01", answers[2]);
    show_line("0A", lines[0]);
    show_line("0A_edited", lines[1]);
    show_key("06_lf", answers[3]);
    show_key("06", answers[8]);
    show_key("06_end", answers[4]);
    show_key("0B_end", answers[5]);
    show_key("08_end", answers[6]);
    show_key("07_end", answers[7]);
    show_line("0A_end", lines[2]);
    out = call(0x3D00, 0, 0, (WORD) out_path);
    count = call(0x3F00, out, sizeof(echoed), (WORD) echoed);
    (void) call(0x3E00, out, 0, 0);
    dos_line("echoed");
    dos_dec("count", (long) count);
    dos_bytes("bytes", dos_ds(), (WORD) echoed, count);
    dos_flush();
    dos_end(0);

    return 0;
}
