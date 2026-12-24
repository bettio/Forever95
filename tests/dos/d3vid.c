/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3VID: one video mode set, described, drawn in and left on the screen for a
 * picture to be taken. Colour bars in the planar and CGA modes, a pattern of
 * X xor Y in the 256-colour ones, through VESA's window where a mode has one.
 *
 *   /M:hhh   the mode in hexadecimal: below 100 by INT 10h 00h, from 100 by 4F02h
 *   /W:nn    seconds the picture stays, 10 when it is not there
 *   /T       without the lines that are one machine's own: how long the
 *            drawing took, the retraces, what the VESA BIOS is
 */
#include "kit.h"

const char dos_name[] = "D3VID";

static BYTE info[512];
static int theirs;

static WORD number(char letter, WORD base, WORD otherwise)
{
    const char *at = dos_option(letter);
    WORD value = 0;

    if (at == 0) {
        return otherwise;
    }
    for (;; at++) {
        char c = *at;

        if (c >= '0' && c <= '9') {
            value = (WORD) (value * base + (c - '0'));
        } else if (base == 16 && (c & 0x5F) >= 'A' && (c & 0x5F) <= 'F') {
            value = (WORD) (value * base + ((c & 0x5F) - 'A' + 10));
        } else {
            return value;
        }
    }
}

static WORD word_at(WORD offset)
{
    return (WORD) (info[offset] | ((WORD) info[offset + 1] << 8));
}

static void call(const char *what, WORD ax, WORD bx, WORD cx, WORD dx, DosRegs *regs)
{
    dos_regs(regs, ax);
    regs->bx = bx;
    regs->cx = cx;
    regs->dx = dx;
    regs->di = (WORD) info;
    dos_int(0x10, regs);
    dos_line("int10");
    dos_text("of", what);
    dos_hex("ax", regs->ax, 4);
    dos_hex("bx", regs->bx, 4);
    dos_hex("cx", regs->cx, 4);
    dos_hex("dx", regs->dx, 4);
    dos_flush();
}

/* What VESA says of the BIOS and of the mode. */
static void describe(WORD mode)
{
    DosRegs regs;

    info[0] = 'V';
    info[1] = 'B';
    info[2] = 'E';
    info[3] = '2';
    call("4f00", 0x4F00, 0, 0, 0, &regs);
    if (regs.ax == 0x004F && !theirs) {
        dos_line("raw_vesa");
        dos_hex("version", word_at(4), 4);
        dos_hex("capabilities", word_at(10), 4);
        dos_hex("memory_64k", word_at(18), 4);
        dos_flush();
    }
    if (mode < 0x100) {
        return;
    }
    call("4f01", 0x4F01, 0, mode, 0, &regs);
    if (regs.ax == 0x004F) {
        dos_line("raw_mode");
        dos_hex("attributes", word_at(0), 4);
        dos_bytes("windows", dos_ds(), (WORD) (info + 2), 14);
        dos_dec("line", word_at(16));
        dos_dec("x", word_at(18));
        dos_dec("y", word_at(20));
        dos_dec("planes", info[24]);
        dos_dec("bits", info[25]);
        dos_dec("model", info[27]);
        dos_flush();
        if (theirs) {
            return;
        }
        dos_line("raw_mode_linear");
        dos_bytes("address", dos_ds(), (WORD) (info + 40), 4);
        dos_flush();
    }
}

static void cga(WORD lines_byte)
{
    WORD y;
    WORD x;

    for (y = 0; y < 200; y++) {
        for (x = 0; x < 80; x++) {
            BYTE colour = (BYTE) (x / 20);
            BYTE value = lines_byte == 4 ? (BYTE) (colour * 0x55) : (BYTE) ((colour & 1) ? 0xFF : 0);

            dos_poke(0xB800, (WORD) ((y & 1) * 0x2000 + (y >> 1) * 80 + x), value);
        }
    }
}

/* Sixteen bars, a plane at a time through the sequencer's map mask. */
static void planar(WORD bytes, WORD lines, int planes)
{
    int plane;
    WORD y;
    WORD x;

    for (plane = 0; plane < planes; plane++) {
        dos_out(0x3C4, 2);
        dos_out(0x3C5, (BYTE) (1 << plane));
        for (y = 0; y < lines; y++) {
            for (x = 0; x < bytes; x++) {
                WORD bar = (WORD) (x * 16 / bytes);

                dos_poke(0xA000, (WORD) (y * bytes + x), (bar >> plane) & 1 ? 0xFF : 0);
            }
        }
    }
    dos_out(0x3C4, 2);
    dos_out(0x3C5, 0x0F);
}

static void linear_13(void)
{
    WORD y;
    WORD x;

    for (y = 0; y < 200; y++) {
        for (x = 0; x < 320; x++) {
            dos_poke(0xA000, (WORD) (y * 320 + x), (BYTE) (x ^ y));
        }
    }
}

/* 256 colours through the 64 KB window at A0000h, moved by 4F05h as the drawing crosses it. */
static int banked(WORD width, WORD height, WORD line, WORD granularity_kb)
{
    WORD step = granularity_kb != 0 ? (WORD) (64 / granularity_kb) : 1;
    WORD bank = 0;
    WORD offset = 0;
    WORD failures = 0;
    WORD y;
    WORD x;

    for (y = 0; y < height; y++) {
        for (x = 0; x < line; x++) {
            if (offset == 0) {
                DosRegs regs;

                dos_regs(&regs, 0x4F05);
                regs.dx = (WORD) (bank * step);
                dos_int(0x10, &regs);
                if (regs.ax != 0x004F) {
                    failures++;
                }
                bank++;
            }
            if (x < width) {
                dos_poke(0xA000, offset, (BYTE) (x ^ y));
            }
            offset++;
        }
    }

    return failures;
}

/* Two colours set, one through the BIOS and one by the DAC's ports, and both read by the ports. */
static void colours(void)
{
    DosRegs regs;
    BYTE read[6];
    int i;

    dos_regs(&regs, 0x1010);
    regs.bx = 0x0031;
    regs.dx = 0x2A00;
    regs.cx = 0x1505;
    dos_int(0x10, &regs);
    dos_out(0x3C8, 0x32);
    dos_out(0x3C9, 0x05);
    dos_out(0x3C9, 0x15);
    dos_out(0x3C9, 0x2A);
    dos_out(0x3C7, 0x31);
    for (i = 0; i < 6; i++) {
        read[i] = dos_in(0x3C9);
    }
    dos_line("colours");
    dos_bytes("read", dos_ds(), (WORD) read, 6);
    dos_flush();
}

/* The vertical retrace as 3DAh shows it, counted over about a second of the BIOS's clock. */
static void retraces(void)
{
    DWORD from = dos_ticks();
    DWORD bound = 3000000UL;
    WORD count = 0;
    BYTE last = 0;

    while (dos_ticks() - from < 18 && --bound != 0) {
        BYTE now = (BYTE) (dos_in(0x3DA) & 8);

        if (now != 0 && last == 0) {
            count++;
        }
        last = now;
    }
    dos_line("raw_retraces");
    dos_dec("in_18_ticks", count);
    dos_dec("clock", bound != 0);
    dos_flush();
}

int dos_main(void)
{
    WORD mode = number('M', 16, 0x13);
    WORD stays = number('W', 10, 10);
    DWORD from;
    DosRegs regs;
    int failures = 0;

    theirs = dos_flag('T');
    dos_line("asked");
    dos_hex("mode", mode, 3);
    dos_flush();
    describe(mode);
    dos_commit();
    if (mode < 0x100) {
        call("00", mode, 0, 0, 0, &regs);
    } else {
        call("4f02", 0x4F02, mode, 0, 0, &regs);
        call("4f03", 0x4F03, 0, 0, 0, &regs);
    }
    call("0f", 0x0F00, 0, 0, 0, &regs);
    from = dos_ticks();
    if (mode == 0x04 || mode == 0x05) {
        cga(4);
    } else if (mode == 0x06) {
        cga(2);
    } else if (mode == 0x0D) {
        planar(40, 200, 4);
    } else if (mode == 0x0E) {
        planar(80, 200, 4);
    } else if (mode == 0x10) {
        planar(80, 350, 4);
    } else if (mode == 0x11) {
        planar(80, 480, 1);
    } else if (mode == 0x12) {
        planar(80, 480, 4);
    } else if (mode == 0x13) {
        linear_13();
    } else if (mode >= 0x100 && info[25] == 8) {
        failures = banked(word_at(18), word_at(20), word_at(16), word_at(4));
    }
    dos_line("drawn");
    dos_hex("mode", mode, 3);
    dos_dec("bank_failures", failures);
    dos_flush();
    if (!theirs) {
        dos_line("raw_drawn");
        dos_dec("ticks", (long) (dos_ticks() - from));
        dos_flush();
    }
    if (mode >= 0x0D) {
        colours();
    }
    if (!theirs) {
        retraces();
    }
    if (mode >= 0x100) {
        call("4f07", 0x4F07, 0, 0, 16, &regs);
        call("4f07_get", 0x4F07, 1, 0, 0, &regs);
        call("4f07", 0x4F07, 0, 0, 0, &regs);
    }
    dos_line("stays");
    dos_dec("seconds", stays);
    dos_flush();
    dos_commit();
    dos_wait((WORD) (stays * 18));
    call("0f_later", 0x0F00, 0, 0, 0, &regs);
    dos_regs(&regs, 0x0003);
    dos_int(0x10, &regs);
    dos_end(0);

    return 0;
}
