/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * REDIR: DOS's character output where handle 1 goes, as COMMAND.COM sends a
 * command's into a file (D2's C1.9): 02h, 06h, 09h and 40h with handle 1 a
 * file, in this program and in a child that inherits it, 46h putting the
 * file there and taking it back. The child is this program again, its tail
 * C; it ends with 4Ch alone, so that no line of the kit's goes into the file.
 */
#include "kit.h"

const char dos_name[] = "REDIR";

static const char here_path[] = "C:\\REDIR1.TXT";
static const char child_path[] = "C:\\REDIR2.TXT";
static char own[80];
static char tail[8];
static BYTE fcb[16] = {0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
static WORD block[7];
static BYTE got[40];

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

/* The four ways a program writes a character or a text to handle 1. */
static void write_all(char a, char b, const char *dollar, const char *last)
{
    WORD length = 0;

    while (last[length] != '\0') {
        length++;
    }
    (void) call(0x0200, 0, 0, (WORD) (BYTE) a);
    (void) call(0x0600, 0, 0, (WORD) (BYTE) b);
    (void) call(0x0900, 0, 0, (WORD) dollar);
    (void) call(0x4000, 1, length, (WORD) last);
}

/* Its own path, from its environment's end. */
static void own_path(WORD psp)
{
    WORD env = dos_peekw(psp, 0x2C);
    WORD at = 0;
    WORD n = 0;

    while (dos_peek(env, at) != 0) {
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    at = (WORD) (at == 0 ? 4 : at + 3);
    while (n < sizeof(own) - 1) {
        BYTE c = dos_peek(env, (WORD) (at + n));

        if (c == 0) {
            break;
        }
        own[n++] = (char) c;
    }
    own[n] = '\0';
}

/* This program again, its tail C: what 4Dh says of its end. */
static WORD run_child(void)
{
    DosRegs regs;

    tail[0] = 2;
    tail[1] = ' ';
    tail[2] = 'C';
    tail[3] = '\r';
    block[0] = 0;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = (WORD) fcb;
    block[4] = dos_ds();
    block[5] = (WORD) fcb;
    block[6] = dos_ds();
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) own;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return 0xFFFFU;
    }

    return call(0x4D00, 0, 0, 0);
}

/* What a file holds, as bytes. */
static void show_file(const char *tag, const char *path)
{
    WORD handle = call(0x3D00, 0, 0, (WORD) path);
    WORD count = call(0x3F00, handle, sizeof(got), (WORD) got);

    (void) call(0x3E00, handle, 0, 0);
    dos_line(tag);
    dos_dec("count", (long) count);
    dos_bytes("bytes", dos_ds(), (WORD) got, count);
    dos_flush();
}

int dos_main(void)
{
    WORD psp = 0;
    WORD saved;
    WORD file;
    WORD code;

    if (dos_argument()[0] == 'C') {
        write_all('G', 'H', "IJ$", "K");
        (void) call(0x4C00, 0, 0, 0);
        return 0;
    }
    {
        DosRegs regs;

        dos_regs(&regs, 0x6200);
        dos_int(0x21, &regs);
        psp = regs.bx;
    }
    own_path(psp);

    saved = call(0x4500, 1, 0, 0);
    file = call(0x3C00, 0, 0, (WORD) here_path);
    (void) call(0x4600, file, 1, 0);
    write_all('A', 'B', "CD$", "EF");
    (void) call(0x4600, saved, 1, 0);
    (void) call(0x3E00, file, 0, 0);

    file = call(0x3C00, 0, 0, (WORD) child_path);
    (void) call(0x4600, file, 1, 0);
    code = run_child();
    (void) call(0x4600, saved, 1, 0);
    (void) call(0x3E00, file, 0, 0);
    (void) call(0x3E00, saved, 0, 0);

    show_file("here", here_path);
    show_file("child", child_path);
    dos_line("child_end");
    dos_hex("code", code, 4);
    dos_flush();
    write_all('L', 'M', "NO$", "P\r\n");
    dos_end(0);

    return 0;
}
