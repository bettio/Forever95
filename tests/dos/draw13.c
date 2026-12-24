/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DRAW13.EXE: a picture in 320x200 with 256 colours, and what its keys make
 * of it (ADR-360): P another colour for the same bytes, S the picture ten
 * rows further in its memory and back, M a mark where the mouse's driver has
 * the pointer, and what its handler has heard of the buttons, T text until
 * another key, ESC the end, the picture still there.
 *
 * Whoever looks at the picture while it is drawn reads it from its top left
 * corner on, so what is drawn ends there: the corner seen, all the rest is.
 */
#include "kit.h"

const char dos_name[] = "DRAW13";

#define PIXELS 0xA000
#define WIDTH 320
#define HEIGHT 200
#define WHITE 15
#define ESCAPE 0x1B

/* The 256 colours, 16 a row, each a square; beside them lines a pixel wide, and a slope. */
#define SQUARES_LEFT 32
#define SQUARES_TOP 36
#define SQUARE 8
#define LINES_LEFT 180
#define LINES 40
#define SLOPE_LEFT 110

/* The colour P changes. */
#define CHANGED 0x20
/* What S moves the picture by, in the CRTC's units of four pixels. */
#define MOVED (10 * (WIDTH / 4))
#define MARK 4
/* 000Ch's events of the buttons, pressed and released. */
#define BUTTON_EVENTS 0x001E
#define EXIT_CODE 7

static void dot(WORD x, WORD y, BYTE colour)
{
    dos_poke(PIXELS, (WORD) (y * WIDTH + x), colour);
}

static void set_mode(WORD mode)
{
    DosRegs regs;

    dos_regs(&regs, mode);
    dos_int(0x10, &regs);
}

static char key(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0000);
    dos_int(0x16, &regs);

    return (char) regs.ax;
}

static void draw(void)
{
    WORD x;
    WORD y;

    for (y = 1; y < HEIGHT; y++) {
        dot(0, y, WHITE);
        dot(WIDTH - 1, y, WHITE);
        dot((WORD) (SLOPE_LEFT + y), y, 4);
    }
    for (x = 0; x < WIDTH; x++) {
        dot(x, HEIGHT - 1, WHITE);
    }
    for (y = 0; y < 16 * SQUARE; y++) {
        for (x = 0; x < 16 * SQUARE; x++) {
            dot((WORD) (SQUARES_LEFT + x), (WORD) (SQUARES_TOP + y),
                (BYTE) (y / SQUARE * 16 + x / SQUARE));
        }
        for (x = 0; x < LINES; x++) {
            dot((WORD) (LINES_LEFT + x), (WORD) (SQUARES_TOP + y), (BYTE) ((x & 1) * WHITE));
        }
    }
    for (x = WIDTH; x > 0; x--) {
        dot((WORD) (x - 1), 0, WHITE);
    }
}

static void start_at(WORD address)
{
    dos_out(0x3D4, 0x0C);
    dos_out(0x3D5, (BYTE) (address >> 8));
    dos_out(0x3D4, 0x0D);
    dos_out(0x3D5, (BYTE) address);
}

static void hear_buttons(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x000C);
    regs.cx = BUTTON_EVENTS;
    regs.es = dos_cs();
    regs.dx = DOS_HANDLER(dos_hmouse);
    dos_int(0x33, &regs);
}

static void show_heard(void)
{
    static WORD shown;

    for (; shown != dos_ring_next; shown++) {
        volatile WORD *event = &dos_ring[(shown & (DOS_RING - 1)) * 8];

        dos_line("heard");
        dos_hex("events", event[1], 4);
        dos_dec("buttons", event[2]);
        dos_flush();
    }
}

static void mark_pointer(char typed)
{
    DosRegs regs;
    WORD x;
    WORD y;

    dos_regs(&regs, 0x0003);
    dos_int(0x33, &regs);
    dos_line("pointer");
    dos_dec("x", regs.cx);
    dos_dec("y", regs.dx);
    dos_dec("buttons", regs.bx);
    dos_hex("typed", typed, 2);
    dos_flush();
    show_heard();
    for (y = MARK; y > 0; y--) {
        for (x = MARK; x > 0; x--) {
            dot((WORD) (regs.cx / 2 + x - 1), (WORD) (regs.dx + y - 1), (BYTE) (2 + regs.bx));
        }
    }
}

int dos_main(void)
{
    DosRegs regs;
    WORD start = 0;
    char typed;

    /* The driver asked for in text alone: the picture's mode has its own plane all the same. */
    dos_regs(&regs, 0x0000);
    dos_int(0x33, &regs);
    dos_line("mouse");
    dos_hex("ax", regs.ax, 4);
    dos_flush();
    hear_buttons();
    set_mode(0x0013);
    draw();
    while ((typed = key()) != ESCAPE) {
        switch (typed | 0x20) {
        case 'p':
            dos_out(0x3C8, CHANGED);
            dos_out(0x3C9, 63);
            dos_out(0x3C9, 32);
            dos_out(0x3C9, 1);
            break;
        case 's':
            start ^= MOVED;
            start_at(start);
            break;
        case 'm':
            mark_pointer(typed);
            break;
        case 't':
            set_mode(0x0003);
            dos_line("text");
            dos_flush();
            (void) key();
            set_mode(0x0013);
            draw();
            break;
        default:
            break;
        }
    }
    dos_end(0);

    return EXIT_CODE;
}
