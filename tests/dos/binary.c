/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * BINARY: what 4401h changes of a character device (ADR-349). The state it
 * sets, as 4400h tells it, on CON, on a CON of the program's own, on a file
 * and with what DOS refuses; CON opened by 716Ch, as COMMAND.COM's COPY opens
 * what it copies; 40h to CON as text and in binary, with a TAB and with a
 * ^Z; NUL's end of input; and 3Fh on CON: at its end, in binary with Alt+X,
 * Ctrl+C and Enter typed, as text again, after a line of ^Z, which F6 types,
 * and in binary after a Ctrl+Break. Each line of a write or a read has the
 * cursor after it.
 */
#include "kit.h"

const char dos_name[] = "BINARY";

#define ROW 0x0A
#define CELLS 6

static char got[16];

static WORD word_of(WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x4400);
    regs.bx = handle;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.dx;
}

static void set_state(const char *tag, WORD handle, WORD word)
{
    DosRegs regs;

    dos_regs(&regs, 0x4401);
    regs.bx = handle;
    regs.dx = word;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", regs.flags & DOS_CARRY);
    dos_hex("word", word_of(handle), 4);
    dos_flush();
}

static WORD open(WORD ax, const char *path)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);

    return regs.ax;
}

static void close(WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x3E00);
    regs.bx = handle;
    dos_int(0x21, &regs);
}

static void put_cursor(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0200);
    regs.dx = (WORD) (ROW << 8);
    dos_int(0x10, &regs);
}

static void cursor(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0300);
    dos_int(0x10, &regs);
    dos_hex("at", regs.dx, 4);
}

static WORD put(WORD handle, const char *bytes, WORD count)
{
    DosRegs regs;

    dos_regs(&regs, 0x4000);
    regs.bx = handle;
    regs.cx = count;
    regs.dx = (WORD) bytes;
    dos_int(0x21, &regs);

    return regs.ax;
}

/* 40h to CON from the start of a row that was dots, and the row's first characters. */
static void shown(const char *tag, const char *bytes, WORD count)
{
    DosRegs regs;
    WORD ax;
    int i;

    put_cursor();
    dos_regs(&regs, 0x0A2E);
    regs.cx = 80;
    dos_int(0x10, &regs);
    ax = put(1, bytes, count);
    dos_line(tag);
    dos_hex("ax", ax, 4);
    cursor();
    for (i = 0; i < CELLS; i++) {
        got[i] = (char) dos_peek(0xB800, (WORD) ((ROW * 80 + i) * 2));
    }
    dos_bytes("cells", dos_ds(), (WORD) got, CELLS);
    dos_flush();
}

static void take(const char *tag, WORD handle, WORD count)
{
    DosRegs regs;

    dos_regs(&regs, 0x3F00);
    regs.bx = handle;
    regs.cx = count;
    regs.dx = (WORD) got;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", regs.flags & DOS_CARRY);
    dos_bytes("bytes", dos_ds(), (WORD) got, regs.ax);
    cursor();
    dos_hex("word", word_of(handle), 4);
    dos_flush();
}

static void states(void)
{
    DosRegs regs;
    WORD handle;

    dos_line("start");
    dos_hex("in", word_of(0), 4);
    dos_hex("out", word_of(1), 4);
    dos_flush();
    set_state("binary", 1, 0x00F3);
    dos_line("shared");
    dos_hex("in", word_of(0), 4);
    dos_hex("error", word_of(2), 4);
    dos_flush();
    set_state("without_80h", 1, 0x0053);
    set_state("dh_1", 1, 0x01D3);
    set_state("dh_2", 1, 0x02F3);
    set_state("no_handle", 99, 0x00F3);

    handle = open(0x3D02, "CON");
    set_state("own_con", handle, 0x00F3);
    dos_line("not_shared");
    dos_hex("out", word_of(1), 4);
    dos_flush();
    close(handle);

    dos_regs(&regs, 0x716C);
    regs.bx = 0x0002;
    regs.cx = 0;
    regs.dx = 0x0001;
    regs.si = (WORD) "CON";
    regs.di = 0;
    dos_int(0x21, &regs);
    dos_line("long_con");
    dos_dec("cf", regs.flags & DOS_CARRY);
    dos_hex("word", word_of(regs.ax), 4);
    dos_flush();
    close(regs.ax);

    handle = open(0x3C00, "BINARY.TMP");
    set_state("file", handle, 0x00E0);
    close(handle);
}

static void writes(void)
{
    WORD handle;

    shown("text_tab", "a\tb", 3);
    shown("text_end", "ab\x1A" "cd", 5);
    shown("text_only_end", "\x1A" "ab", 3);
    set_state("binary_again", 1, 0x00F3);
    shown("binary_tab", "a\tb", 3);
    shown("binary_end", "ab\x1A" "cd", 5);
    set_state("text_again", 1, 0x00D3);

    handle = open(0x3D02, "NUL");
    dos_line("nul");
    dos_hex("opened", word_of(handle), 4);
    dos_hex("wrote", put(handle, "ab\x1A" "cd", 5), 4);
    dos_flush();
    take("nul_read", handle, 4);
    dos_line("nul_written");
    dos_hex("wrote", put(handle, "a", 1), 4);
    dos_hex("word", word_of(handle), 4);
    dos_flush();
    close(handle);
}

static void reads(void)
{
    DosRegs regs;

    set_state("ended", 0, 0x0093);
    take("read_ended", 0, 4);
    shown("written", "a", 1);
    dos_line("starts_again");
    dos_hex("word", word_of(0), 4);
    dos_flush();
    set_state("binary_in", 0, 0x00F3);
    take("read_binary", 0, 3);
    take("read_on", 0, 2);
    take("read_none", 0, 0);
    set_state("text_in", 0, 0x00D3);
    take("read_text", 0, 8);
    take("read_ctrl_z", 0, 8);
    take("read_after", 0, 8);
    shown("written_after", "a", 1);
    take("read_more", 0, 8);
    set_state("binary_last", 0, 0x00F3);
    dos_regs(&regs, 0);
    dos_int(0x1B, &regs);
    take("read_break", 0, 1);
}

int dos_main(void)
{
    states();
    writes();
    reads();
    dos_end(0);

    return 0;
}
