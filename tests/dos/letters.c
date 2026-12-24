/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LETTERS.EXE: text in the graphics modes, by the BIOS and by DOS (ADR-366).
 *
 * In each mode a letter by INT 10h 09h, one by DOS and one by 0Eh, each held
 * dot by dot to the table that 1130h tells of; what 08h reads back; and the
 * row they are in moved up by a line feed on the last one. Then a sheet in
 * 640x480: the ROM's three tables whole, fifteen colours, a line of DOS's and
 * one of letters turned, in a frame.
 *
 *   /H      the sheet stays until a key
 */
#include "kit.h"

const char dos_name[] = "LETTERS";

#define WHITE 15
/* DOS writes with this. */
#define GREY 7

static WORD table_segment;
static WORD table_offset;
static WORD height;
static WORD last_row;

static WORD video(WORD ax, WORD bx, WORD cx, WORD dx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    regs.cx = cx;
    regs.dx = dx;
    dos_int(0x10, &regs);

    return regs.ax;
}

/* 1130h's answers for BH = @p which. */
static void ask_table(WORD which)
{
    DosRegs regs;

    dos_regs(&regs, 0x1130);
    regs.bx = which << 8;
    dos_int(0x10, &regs);
    table_segment = regs.es;
    table_offset = regs.bp;
    height = regs.cx;
    last_row = regs.dx & 0xFF;
}

/* DOS's own output of a character. */
static void dos_out_char(char c)
{
    DosRegs regs;

    dos_regs(&regs, 0x0200);
    regs.dx = (WORD) (BYTE) c;
    dos_int(0x21, &regs);
}

/* How many dots of the cell are not as the table has @p c, in @p colour on 0. */
static WORD unlike(WORD row, WORD column, BYTE c, BYTE colour)
{
    WORD line;
    WORD dot;
    WORD count = 0;

    for (line = 0; line < height; line++) {
        BYTE dots = dos_peek(table_segment, table_offset + c * height + line);

        for (dot = 0; dot < 8; dot++) {
            BYTE shown = (BYTE) video(0x0D00, 0, column * 8 + dot, row * height + line);

            if (shown != ((dots & (0x80 >> dot)) != 0 ? colour : 0)) {
                count++;
            }
        }
    }

    return count;
}

/* @p most: the bits a colour has in the mode. */
static void in_mode(WORD mode, BYTE most)
{
    if (mode >= 0x100) {
        (void) video(0x4F02, mode, 0, 0);
    } else {
        (void) video(mode, 0, 0, 0);
    }
    ask_table(1);
    (void) video(0x0200, 0, 0, 0x0103);
    (void) video(0x0900 | 'R', 0x0C & most ? 0x0C & most : 1, 1, 0);
    (void) video(0x0200, 0, 0, 0x0104);
    dos_out_char('d');
    (void) video(0x0E00 | 'T', 5 & most, 0, 0);
    dos_line("mode");
    dos_hex("m", mode, 3);
    dos_dec("height", height);
    dos_dec("last_row", last_row);
    dos_dec("bios", unlike(1, 3, 'R', 0x0C & most ? 0x0C & most : 1));
    dos_dec("dos", unlike(1, 4, 'd', GREY & most));
    dos_dec("teletype", unlike(1, 5, 'T', 5 & most));
    (void) video(0x0200, 0, 0, 0x0104);
    dos_hex("read", video(0x0800, 0, 0, 0) & 0xFF, 2);
    (void) video(0x0200, 0, 0, last_row << 8);
    (void) video(0x0E0A, 0, 0, 0);
    dos_dec("moved_up", unlike(0, 5, 'T', 5 & most));
    dos_flush();
}

/* @p which of the ROM's tables, 64 letters a row from row @p row on, in @p colour. */
static void show_table(WORD function, WORD row, BYTE colour)
{
    WORD c;

    (void) video(function, 2, 0, 0);
    for (c = 0; c < 256; c++) {
        (void) video(0x0200, 0, 0, ((row + (c >> 6)) << 8) | (8 + (c & 63)));
        (void) video(0x0900 | c, colour, 1, 0);
    }
}

static void say(WORD row, WORD column, const char *text, BYTE colour)
{
    for (; *text != '\0'; text++, column++) {
        (void) video(0x0200, 0, 0, (row << 8) | column);
        (void) video(0x0900 | (BYTE) *text, colour, 1, 0);
    }
}

static void sheet(void)
{
    static const char line[] = "A line of DOS's own, and a tab:\tthere";
    WORD at;

    (void) video(0x0012, 0, 0, 0);
    show_table(0x1124, 1, WHITE);
    show_table(0x1122, 7, 11);
    show_table(0x1123, 21, 14);
    (void) video(0x1124, 2, 0, 0);
    for (at = 1; at < 16; at++) {
        say(13 + (at - 1) % 8, at < 9 ? 8 : 40, "The quick brown fox 0123", (BYTE) at);
    }
    (void) video(0x0200, 0, 0, 0x1608);
    for (at = 0; line[at] != '\0'; at++) {
        dos_out_char(line[at]);
    }
    /* A bar of blue, and letters turned over it by yellow, which makes them white. */
    (void) video(0x0600, 0x0100, 0x1808, 0x1827);
    say(24, 9, "Turned by 0Ah's bit 7", 0x80 | 14);
    for (at = 0; at < 640; at++) {
        (void) video(0x0C00 | WHITE, 0, at, 0);
        (void) video(0x0C00 | WHITE, 0, at, 479);
    }
    for (at = 0; at < 479; at++) {
        (void) video(0x0C00 | WHITE, 0, 0, at);
        (void) video(0x0C00 | WHITE, 0, 639, at);
    }
}

int dos_main(void)
{
    DosRegs regs;

    in_mode(0x04, 3);
    in_mode(0x06, 1);
    in_mode(0x0D, 15);
    in_mode(0x0E, 15);
    in_mode(0x10, 15);
    in_mode(0x11, 15);
    in_mode(0x12, 15);
    in_mode(0x13, 255);
    in_mode(0x101, 255);
    sheet();
    if (dos_flag('H')) {
        dos_regs(&regs, 0);
        dos_int(0x16, &regs);
    }
    (void) video(0x0003, 0, 0, 0);
    dos_out_char('\r');
    dos_out_char('\n');
    dos_end(0);

    return 0;
}
