/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WINEXEC: a Windows program started with EXEC (ADR-324), WINCHILD, with
 * handle 1 a file: what it wrote there, what EXEC left in AX, and what 4Dh
 * says of its end. Its command line is its path and the tail, or the
 * environment's CMDLINE= when the block gives one, as COMMAND.COM's does.
 * A Windows program loaded without running (4B01h) is refused.
 */
#include "kit.h"

const char dos_name[] = "WINEXEC";

static const char child[] = "C:\\DOS\\WINCHILD.EXE";
static const char out_path[] = "C:\\WINOUT.TXT";
static char tail[16];
static BYTE fcb[16] = {0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
static WORD block[11];
static BYTE got[96];
static const char environment[] = "PATH=C:\\DOS\0CMDLINE=WINCHILD 3 as typed\0";

static WORD call(WORD ax, WORD bx, WORD cx, const char *dx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    regs.cx = cx;
    regs.dx = (WORD) dx;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.ax;
}

/* WINCHILD with handle 1 a new file: its file's lines, EXEC's AX and 4Dh's word. */
static void run(const char *tag, WORD how, const char *words, WORD environment_segment)
{
    DosRegs regs;
    WORD saved = call(0x4500, 1, 0, 0);
    WORD file = call(0x3C00, 0, 0, out_path);
    WORD length = 0;
    WORD count;
    WORD ended;

    while (words[length] != '\0') {
        tail[1 + length] = words[length];
        length++;
    }
    tail[0] = (char) length;
    tail[1 + length] = '\r';
    block[0] = environment_segment;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = (WORD) fcb;
    block[4] = dos_ds();
    block[5] = (WORD) fcb;
    block[6] = dos_ds();
    (void) call(0x4600, file, 1, 0);
    dos_regs(&regs, how);
    regs.dx = (WORD) child;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    (void) call(0x4600, saved, 1, 0);
    (void) call(0x3E00, file, 0, 0);
    (void) call(0x3E00, saved, 0, 0);
    ended = call(0x4D00, 0, 0, 0);
    file = call(0x3D00, 0, 0, out_path);
    count = call(0x3F00, file, sizeof(got), (const char *) got);
    (void) call(0x3E00, file, 0, 0);
    dos_line(tag);
    dos_hex("exec_ax", regs.ax, 4);
    dos_dec("exec_cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("returned", ended, 4);
    dos_ftext("wrote", dos_ds(), (WORD) got, count);
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;
    WORD paragraphs = (WORD) ((sizeof(environment) + 15) / 16);
    WORD segment;
    WORD at;

    run("tail", 0x4B00, " 7 tail words", 0);
    dos_regs(&regs, 0x4800);
    regs.bx = paragraphs;
    dos_int(0x21, &regs);
    segment = regs.ax;
    for (at = 0; at < sizeof(environment); at++) {
        dos_poke(segment, at, (BYTE) environment[at]);
    }
    run("cmdline", 0x4B00, " 9 tail not used", segment);
    run("load_only", 0x4B01, " 5", 0);
    dos_end(0);

    return 0;
}
