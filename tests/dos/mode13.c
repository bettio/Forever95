/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MODE13.EXE: the VGA a DOS program finds in 320x200 with 256 colours
 * (ADR-359): what 00h leaves in the data area, the registers and video
 * memory, the colours by the DAC's ports and by INT 10h, a palette written
 * with one REP OUTSB, and the retrace counted against the BIOS's clock.
 */
#include "kit.h"

const char dos_name[] = "MODE13";

#define PIXELS 0xA000
#define BDA 0x0040
/* Four of the clock's ticks are 0.22 s: 15.4 retraces. */
#define TICKS 4
#define FEWEST 14
#define MOST 17

static BYTE table[768];

/* CX bytes at DS:SI to port DX, and as many from it to ES:DI. */
void out_string(const BYTE *from, WORD port, WORD count);
#pragma aux out_string = ".286" "cld" "rep outsb" parm[si][dx][cx] modify[si cx];
void in_string(BYTE *to, WORD port, WORD count);
#pragma aux in_string = ".286" "push es" "push ds" "pop es" "cld" "rep insb" "pop es" \
    parm[di][dx][cx] modify[di cx];

static void set_mode(const char *what, WORD ax)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    dos_int(0x10, &regs);
    dos_line(what);
    dos_hex("ax", regs.ax, 4);
    dos_regs(&regs, 0x0F00);
    dos_int(0x10, &regs);
    dos_hex("0f", regs.ax, 4);
    dos_bytes("49", BDA, 0x49, 7);
    dos_bytes("60", BDA, 0x60, 3);
    dos_bytes("84", BDA, 0x84, 4);
    dos_flush();
}

/* Every register of an index and a data port's, one after another. */
static void registers(const char *what, WORD port, BYTE count)
{
    BYTE index;

    for (index = 0; index < count; index++) {
        dos_out(port, index);
        table[index] = dos_in((WORD) (port + 1));
    }
    dos_line(what);
    dos_bytes("r", dos_ds(), (WORD) table, count);
    dos_flush();
}

static void attributes(void)
{
    BYTE index;

    for (index = 0; index < 0x15; index++) {
        (void) dos_in(0x3DA);
        dos_out(0x3C0, index);
        table[index] = dos_in(0x3C1);
    }
    (void) dos_in(0x3DA);
    dos_out(0x3C0, 0x20);
    dos_line("attributes");
    dos_bytes("r", dos_ds(), (WORD) table, 0x15);
    dos_flush();
}

/* The DAC's 768 bytes read in one string, some of them and all of them added up. */
static void colours(const char *what)
{
    WORD sum = 0;
    WORD i;

    dos_out(0x3C7, 0);
    in_string(table, 0x3C9, sizeof(table));
    for (i = 0; i < sizeof(table); i++) {
        sum = (WORD) (sum * 31 + table[i]);
    }
    dos_line(what);
    dos_bytes("first", dos_ds(), (WORD) table, 24);
    dos_bytes("at20", dos_ds(), (WORD) (table + 0x20 * 3), 9);
    dos_hex("sum", sum, 4);
    dos_flush();
}

/* A palette of ours, written in one string, read back by INT 10h, faded by half and read by both. */
static void palette(void)
{
    static BYTE read[768];
    DosRegs regs;
    WORD wrong = 0;
    WORD i;

    for (i = 0; i < sizeof(table); i++) {
        table[i] = (BYTE) ((i * 7 + (i >> 5)) & 0x3F);
    }
    dos_out(0x3C8, 0);
    out_string(table, 0x3C9, sizeof(table));
    dos_regs(&regs, 0x1017);
    regs.bx = 0;
    regs.cx = 256;
    regs.dx = (WORD) read;
    regs.es = dos_ds();
    dos_int(0x10, &regs);
    for (i = 0; i < sizeof(table); i++) {
        wrong += read[i] != table[i];
        table[i] >>= 1;
    }
    dos_line("palette");
    dos_dec("written_wrong", wrong);
    dos_regs(&regs, 0x1012);
    regs.bx = 0;
    regs.cx = 256;
    regs.dx = (WORD) table;
    regs.es = dos_ds();
    dos_int(0x10, &regs);
    dos_out(0x3C7, 0);
    in_string(read, 0x3C9, sizeof(read));
    for (wrong = 0, i = 0; i < sizeof(table); i++) {
        wrong += read[i] != table[i];
    }
    dos_dec("faded_wrong", wrong);
    dos_flush();
}

static void pixels(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0C5A);
    regs.cx = 319;
    regs.dx = 199;
    dos_int(0x10, &regs);
    dos_poke(PIXELS, 320 * 7 + 3, 0xC4);
    dos_line("pixels");
    dos_hex("last", dos_peek(PIXELS, (WORD) (320UL * 200UL - 1)), 2);
    dos_regs(&regs, 0x0D00);
    regs.cx = 3;
    regs.dx = 7;
    dos_int(0x10, &regs);
    dos_hex("0d", regs.ax, 4);
    dos_flush();
}

/* Bytes of video memory that are not 0. */
static void left(const char *what)
{
    WORD at = 0;
    WORD found = 0;

    do {
        found += dos_peek(PIXELS, at) != 0;
    } while (++at != 0);
    dos_line(what);
    dos_dec("bytes", found);
    dos_flush();
}

/* From a tick's start on, so that no part of one is counted. While one lasts nothing is shown. */
static void retraces(void)
{
    DWORD from;
    WORD count = 0;
    WORD alone = 0;
    BYTE last = 8;

    dos_wait(0);
    from = dos_ticks();
    while (dos_ticks() - from < TICKS) {
        BYTE status = dos_in(0x3DA);

        count += (status & 8) != 0 && (last & 8) == 0;
        alone += (status & 9) == 8;
        last = status;
    }
    dos_line("retraces");
    dos_dec("ticks", TICKS);
    dos_dec("seventy", count >= FEWEST && count <= MOST);
    dos_dec("in_the_picture", alone);
    dos_flush();
}

int dos_main(void)
{
    dos_poke(PIXELS, 0, 0x11);
    set_mode("13", 0x0013);
    left("cleared");
    dos_line("misc");
    dos_hex("r", dos_in(0x3CC), 2);
    dos_flush();
    registers("sequencer", 0x3C4, 5);
    registers("crtc", 0x3D4, 0x19);
    registers("graphics", 0x3CE, 9);
    attributes();
    colours("colours");
    palette();
    pixels();
    retraces();
    left("drawn");
    set_mode("93", 0x0093);
    left("kept");
    colours("again");
    set_mode("03", 0x0003);
    colours("text");
    dos_end(0);

    return 0;
}
