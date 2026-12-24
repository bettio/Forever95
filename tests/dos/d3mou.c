/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3MOU: the mouse driver in one graphics mode: where a reset puts the pointer
 * and how far it goes, in the driver's coordinates; then the pointer itself,
 * read back from the screen a pixel at a time over two background colours,
 * the driver's own arrow and a shape of ours with the four pairs of mask bits.
 *
 *   /M:hhh   the mode in hexadecimal: below 100 by INT 10h 00h, from 100 by 4F02h
 */
#include "kit.h"

const char dos_name[] = "D3MOU";

#define SIDE 20

static BYTE info[256];
static WORD shape[32];
static WORD mode;
static WORD line_bytes;
static BYTE before[SIDE][SIDE];

static WORD hexadecimal(char letter, WORD otherwise)
{
    const char *at = dos_option(letter);
    WORD value = 0;

    if (at == 0) {
        return otherwise;
    }
    for (;; at++) {
        char c = *at;

        if (c >= '0' && c <= '9') {
            value = (WORD) (value * 16 + (c - '0'));
        } else if ((c & 0x5F) >= 'A' && (c & 0x5F) <= 'F') {
            value = (WORD) (value * 16 + ((c & 0x5F) - 'A' + 10));
        } else {
            return value;
        }
    }
}

static void put(WORD x, WORD y, BYTE colour)
{
    if (mode >= 0x100 || mode == 0x13) {
        dos_poke(0xA000, (WORD) (y * line_bytes + x), colour);
    } else {
        DosRegs regs;

        dos_regs(&regs, (WORD) (0x0C00 | colour));
        regs.cx = x;
        regs.dx = y;
        dos_int(0x10, &regs);
    }
}

static BYTE get(WORD x, WORD y)
{
    DosRegs regs;

    if (mode >= 0x100 || mode == 0x13) {
        return dos_peek(0xA000, (WORD) (y * line_bytes + x));
    }
    dos_regs(&regs, 0x0D00);
    regs.cx = x;
    regs.dx = y;
    dos_int(0x10, &regs);

    return (BYTE) regs.ax;
}

static void mouse(WORD ax, WORD bx, WORD cx, WORD dx, DosRegs *regs)
{
    dos_regs(regs, ax);
    regs->bx = bx;
    regs->cx = cx;
    regs->dx = dx;
    dos_int(0x33, regs);
}

static void called(const char *what, WORD ax, WORD bx, WORD cx, WORD dx)
{
    DosRegs regs;

    mouse(ax, bx, cx, dx, &regs);
    dos_line("int33");
    dos_text("of", what);
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_flush();
}

/* 0004h with a place, then where 0003h says the pointer is. */
static void placed(const char *what, WORD x, WORD y)
{
    DosRegs regs;

    mouse(0x0004, 0, x, y, &regs);
    mouse(0x0003, 0, 0, 0, &regs);
    dos_line("placed");
    dos_text("at", what);
    dos_dec("x", regs.cx);
    dos_dec("y", regs.dx);
    dos_flush();
}

/* The square round the pointer, before it and with it: a line for each row it changed. */
static void show(const char *what, WORD left, WORD top)
{
    WORD x;
    WORD y;
    int changed = 0;

    for (y = 0; y < SIDE; y++) {
        BYTE row[SIDE];
        int differs = 0;

        for (x = 0; x < SIDE; x++) {
            row[x] = get((WORD) (left + x), (WORD) (top + y));
            differs |= row[x] != before[y][x];
        }
        if (differs) {
            dos_line("row");
            dos_text("of", what);
            dos_dec("y", (long) y - 2);
            dos_bytes("pixels", dos_ds(), (WORD) row, SIDE);
            dos_flush();
            changed++;
        }
    }
    dos_line("rows");
    dos_text("of", what);
    dos_dec("changed", changed);
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;
    WORD width = 640;
    WORD left;
    WORD x;
    WORD y;
    int i;

    mode = hexadecimal('M', 0x13);
    dos_line("asked");
    dos_hex("mode", mode, 3);
    dos_flush();
    if (mode < 0x100) {
        dos_regs(&regs, mode);
        dos_int(0x10, &regs);
        line_bytes = 320;
        width = mode == 0x04 || mode == 0x0D || mode == 0x13 ? 320 : 640;
    } else {
        dos_regs(&regs, 0x4F01);
        regs.cx = mode;
        regs.di = (WORD) info;
        dos_int(0x10, &regs);
        line_bytes = (WORD) (info[16] | ((WORD) info[17] << 8));
        width = (WORD) (info[18] | ((WORD) info[19] << 8));
        dos_regs(&regs, 0x4F02);
        regs.bx = mode;
        dos_int(0x10, &regs);
        dos_line("vesa");
        dos_hex("ax", regs.ax, 4);
        dos_flush();
    }
    called("reset", 0x0000, 0, 0, 0);
    called("position", 0x0003, 0, 0, 0);
    called("version", 0x0024, 0, 0, 0);
    called("most_26", 0x0026, 0, 0, 0);
    called("range_31", 0x0031, 0, 0, 0);
    called("hot_spot_2a", 0x002A, 0, 0, 0);
    called("sensitivity_1b", 0x001B, 0, 0, 0);
    placed("0_0", 0, 0);
    placed("10000_10000", 10000, 10000);
    placed("101_53", 101, 53);
    placed("negative", 0xFFF0, 0xFFF0);
    called("range_x", 0x0007, 0, 48, 5000);
    called("range_y", 0x0008, 0, 24, 5000);
    placed("0_0_in_range", 0, 0);
    placed("10000_10000_in_range", 10000, 10000);
    called("reset_21", 0x0021, 0, 0, 0);
    placed("10000_10000_after_21", 10000, 10000);
    called("reset_again", 0x0000, 0, 0, 0);
    dos_commit();

    /* The pointer at 200, 40 in the driver's coordinates, 640 wide in the modes of 320. */
    left = (WORD) (width == 320 ? 98 : 198);
    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            put((WORD) (left + x), (WORD) (38 + y), (BYTE) (x < 6 ? 1 : 15));
        }
    }
    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            before[y][x] = get((WORD) (left + x), (WORD) (38 + y));
        }
    }
    dos_line("background");
    dos_bytes("row", dos_ds(), (WORD) before[0], SIDE);
    dos_flush();
    placed("200_40", 200, 40);
    called("show", 0x0001, 0, 0, 0);
    dos_wait(4);
    show("arrow", left, 38);
    dos_wait(14);
    called("hide", 0x0002, 0, 0, 0);
    dos_wait(4);
    show("hidden", left, 38);

    /* Four columns of four: kept, turned, black, white, in the masks' own words. */
    for (i = 0; i < 16; i++) {
        shape[i] = 0xFF00;
        shape[16 + i] = 0x0FF0;
    }
    dos_regs(&regs, 0x0009);
    regs.dx = (WORD) shape;
    dos_int(0x33, &regs);
    called("show_ours", 0x0001, 0, 0, 0);
    dos_wait(4);
    show("ours", left, 38);
    called("hide", 0x0002, 0, 0, 0);
    dos_regs(&regs, 0x0003);
    dos_int(0x10, &regs);
    dos_end(0);

    return 0;
}
