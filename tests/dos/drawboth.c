/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DRAWBOTH.EXE: a picture of VESA's mode 101h drawn the two ways there are
 * (ADR-361). Its upper half goes through the window at A000h, which 4F05h
 * moves, from real mode; its lower half into the card's memory as one block,
 * which DPMI's 0800h gives a program in protected mode. Then each half is read
 * the other way, and the card's three pictures are shown in turn, one a
 * retrace, for a second.
 *
 * The upper half is the 256 colours, 16 a row, the lower one the same from the
 * last, and a frame goes round both; its top left corner is drawn last.
 *
 *   /B:nn   the client's width, 16 or 32 (pm.h)
 *   /H      the picture stays until a key; without it the program ends
 */
#include "kit.h"
#include "pm.h"

const char dos_name[] = "DRAWBOTH";

#define MODE 0x0101
#define PIXELS 0xA000
#define WIDTH 640
#define HEIGHT 480
#define HALF (HEIGHT / 2)
#define WHITE 15
#define SQUARE_WIDTH (WIDTH / 16)
#define SQUARE_HEIGHT (HALF / 16)
#define PICTURE ((DWORD) WIDTH * HEIGHT)
#define MEMORY 0x100000UL
/* 60 pictures a second, and the BIOS's ticks in one. */
#define SHOWN 60
#define TICKS 18

/* The compiler's own for 32 bits is in the library, which these programs have not. */
DWORD times(WORD a, WORD b);
#pragma aux times = "mul dx" parm[ax][dx] value[dx ax];

static BYTE info[256];
static WORD steps;
static WORD pixels;
static WORD block;

static WORD word_at(WORD offset)
{
    return (WORD) (info[offset] | ((WORD) info[offset + 1] << 8));
}

static BYTE colour_at(WORD x, WORD y)
{
    WORD row = y < HALF ? y : (WORD) (y - HALF);
    BYTE square = (BYTE) (row / SQUARE_HEIGHT * 16 + x / SQUARE_WIDTH);

    if (x == 0 || x == WIDTH - 1 || y == 0 || y == HEIGHT - 1) {
        return WHITE;
    }

    return y < HALF ? square : (BYTE) ~square;
}

/* INT 10h in the mode the program is in, by registers alone: AX as it comes back. */
static WORD video(WORD ax, WORD bx, WORD cx, WORD dx)
{
    PmRegs regs;

    pm_regs(&regs, ax);
    regs.ebx = bx;
    regs.ecx = cx;
    regs.edx = dx;
    pm_int(0x10, &regs);

    return (WORD) regs.eax;
}

/* The window where @p at is, which is then at the answer's place in it. */
static WORD window_to(DWORD at)
{
    static WORD shown = 0xFFFF;
    WORD wanted = (WORD) (at >> 16);

    if (wanted != shown) {
        (void) video(0x4F05, 0, 0, (WORD) (wanted * steps));
        shown = wanted;
    }

    return (WORD) at;
}

static void draw_by_window(void)
{
    WORD x;
    WORD y;

    for (y = 0; y < HALF; y++) {
        for (x = 0; x < WIDTH; x++) {
            WORD at = window_to(times(y, WIDTH) + x);

            /* Not white while the rest is still to come. */
            dos_poke(PIXELS, at, x == 0 && y == 0 ? 0 : colour_at(x, y));
        }
    }
}

static void draw_by_block(void)
{
    WORD x;
    WORD y;

    for (y = HALF; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            pm_poke(block, times(y, WIDTH) + x, colour_at(x, y));
        }
    }
}

/* How many of the pixels from @p from on, half a picture of them, are not as they were drawn. */
static void read_half(const char *drawn, WORD from, int by_block)
{
    long unlike = 0;
    WORD x;
    WORD y;

    for (y = from; y < from + HALF; y++) {
        for (x = 0; x < WIDTH; x++) {
            DWORD at = times(y, WIDTH) + x;
            BYTE there = by_block ? pm_peek(block, at) : pm_peek(pixels, window_to(at));

            if (there != (x == 0 && y == 0 ? 0 : colour_at(x, y))) {
                unlike++;
            }
        }
    }
    dos_line("read");
    dos_text("drawn_by", drawn);
    dos_text("read_by", by_block ? "block" : "window");
    dos_dec("unlike", unlike);
    dos_flush();
}

/* A selector over @p size bytes from linear @p base on. */
static WORD selector_over(DWORD base, DWORD size)
{
    PmRegs regs;
    WORD selector;

    pm_regs(&regs, 0);
    regs.ecx = 1;
    pm_dpmi(0x0000, &regs);
    selector = (WORD) regs.eax;
    pm_regs(&regs, 0);
    regs.ebx = selector;
    regs.ecx = base >> 16;
    regs.edx = base & 0xFFFFUL;
    pm_dpmi(0x0007, &regs);
    pm_regs(&regs, 0);
    regs.ebx = selector;
    regs.ecx = (size - 1) >> 16;
    regs.edx = (size - 1) & 0xFFFFUL;
    pm_dpmi(0x0008, &regs);

    return selector;
}

/* The card's memory as one block, where the mode's description says that it is. */
static int map_block(DWORD address)
{
    PmRegs regs;
    int failed;

    pm_regs(&regs, 0);
    regs.ebx = address >> 16;
    regs.ecx = address & 0xFFFFUL;
    regs.esi = MEMORY >> 16;
    regs.edi = MEMORY & 0xFFFFUL;
    failed = pm_dpmi(0x0800, &regs);
    dos_line("mapped");
    dos_dec("cf", failed);
    dos_flush();
    if (failed) {
        return 0;
    }
    block = selector_over(((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx, MEMORY);

    return 1;
}

/* The three pictures there is memory for, the next one at each retrace; the first at the end. */
static void show_in_turn(void)
{
    DWORD at;
    DWORD began;
    DWORD took;
    WORD shown;
    WORD failures = 0;

    for (at = PICTURE; at < 3 * PICTURE; at += 4) {
        pm_poked(block, at, at < 2 * PICTURE ? 0x01010101UL : 0x02020202UL);
    }
    began = pm_peekd(pm_bios_data, 0x6C);
    for (shown = 1; shown <= SHOWN; shown++) {
        if (video(0x4F07, 0x0080, 0, (WORD) (shown % 3 * HEIGHT)) != 0x004F) {
            failures++;
        }
    }
    took = pm_peekd(pm_bios_data, 0x6C) - began;
    dos_line("in_turn");
    dos_dec("shown", SHOWN);
    dos_dec("failures", failures);
    dos_dec("a_second", took >= TICKS - 1 && took <= TICKS + 1);
    dos_flush();
}

int dos_main(void)
{
    int holds = dos_flag('H');
    DosRegs regs;
    PmRegs key;
    DWORD address;

    dos_regs(&regs, 0x4F01);
    regs.cx = MODE;
    regs.di = (WORD) info;
    dos_int(0x10, &regs);
    steps = word_at(4) != 0 ? (WORD) (64 / word_at(4)) : 1;
    address = ((DWORD) word_at(42) << 16) | word_at(40);
    dos_regs(&regs, 0x4F02);
    regs.bx = MODE;
    dos_int(0x10, &regs);
    dos_line("set");
    dos_hex("ax", regs.ax, 4);
    dos_flush();
    if (regs.ax != 0x004F) {
        dos_end(1);
        return 1;
    }
    draw_by_window();
    if (!pm_enter()) {
        dos_end(1);
        return 1;
    }
    if (!map_block(address)) {
        dos_end(1);
        pm_exit(1);
    }
    pixels = selector_over((DWORD) PIXELS << 4, 0x10000UL);
    draw_by_block();
    read_half("window", 0, 1);
    read_half("block", HALF, 0);
    show_in_turn();
    pm_poke(block, 0, WHITE);
    if (holds) {
        pm_regs(&key, 0x0000);
        pm_int(0x16, &key);
        dos_line("key");
        dos_hex("ax", (WORD) key.eax, 4);
        dos_flush();
    }
    (void) video(0x0003, 0, 0, 0);
    dos_end(0);
    pm_exit(0);

    return 0;
}
