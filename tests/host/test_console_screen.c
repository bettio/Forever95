/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * The screen buffer against Q57CON's trace, read at run time: its write,
 * fill, scroll and cells phases are replayed on a fresh 80x24 page, and
 * every `row`, `cursor`, `fill` and `cells` line those phases printed on
 * Windows 95 is rebuilt from the page and compared whole. Then the cases no
 * trace holds, which the module marks PROVISIONAL.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "console_screen.h"
#include "console_trace.h"

static ConsoleCell cells[CONSOLE_SCREEN_MAX_CELLS];
static ConsoleScreen screen;

static void expect_row(const char *tag, int32_t y, uint32_t width)
{
    console_trace_expect_row(&screen, tag, y, width);
}

static void expect_cursor(const char *tag)
{
    console_trace_expect_cursor(&screen, tag);
}

static void write_text(const char *text)
{
    console_screen_write(&screen, (const uint8_t *) text, (uint32_t) strlen(text));
}

static ConsoleRect rect(int16_t left, int16_t top, int16_t right, int16_t bottom)
{
    ConsoleRect made = {left, top, right, bottom};

    return made;
}

/* Q57CON.C's buffer, write and cells phases, in the probe's order. */
static void replay_q57con(void)
{
    char made[CONSOLE_TRACE_LINE];

    console_screen_init(&screen, cells, CONSOLE_SCREEN_DEFAULT_WIDTH,
                        CONSOLE_SCREEN_DEFAULT_HEIGHT);
    host_expect("setcur", console_screen_set_cursor(&screen, 10, 5));
    expect_cursor("setcur");
    host_expect("setcur off the page", !console_screen_set_cursor(&screen, 500, 500));
    console_screen_set_cursor(&screen, 0, 0);

    console_screen_set_cursor(&screen, 0, 0);
    write_text("Hello\r\nTab\there\a!\bX\r\n");
    expect_cursor("wcon");
    write_text("Written by WriteFile\nLF only\r\n");
    expect_cursor("wfile");
    for (int32_t y = 0; y < 5; y++) {
        expect_row("text", y, 24);
    }

    uint32_t chars = console_screen_fill_chars(&screen, '#', 30, 5, 8);
    uint32_t attrs = console_screen_fill_attrs(&screen, 0x1F, 30, 5, 8);
    uint32_t wrapped = console_screen_fill_chars(&screen, '=', 10, 75, 9);

    snprintf(made, sizeof(made), "Q57CON|fill|cr=1|cn=%u|ar=1|an=%u|wrap_n=1|wrap=%u",
             (unsigned) chars, (unsigned) attrs, (unsigned) wrapped);
    console_trace_expect("fill", "Q57CON|fill|", made);
    expect_row("fill", 8, 40);
    expect_row("wrap9", 9, 80);
    expect_row("wrap10", 10, 10);

    ConsoleCell fill = {'.', 0x07};
    ConsoleRect source = rect(0, 0, 19, 2);

    host_expect("scroll", console_screen_scroll(&screen, &source, NULL, 0, 12, fill));
    expect_row("scroll0", 0, 24);
    expect_row("scroll12", 12, 24);
    expect_row("scroll13", 13, 24);

    ConsoleRect clip = rect(0, 12, 9, 20);

    source = rect(0, 12, 19, 14);
    host_expect("scrollclip", console_screen_scroll(&screen, &source, &clip, 4, 13, fill));
    expect_row("clip12", 12, 24);
    expect_row("clip13", 13, 24);

    ConsoleCharInfo block[8];
    ConsoleRect region = rect(50, 1, 53, 2);

    for (uint16_t i = 0; i < 8; i++) {
        block[i].ch = (uint16_t) ('a' + i);
        block[i].attr = (uint16_t) (0x20 + i);
    }
    host_expect("cells", console_screen_write_rect(&screen, block, 4, 2, 0, 0, &region));
    snprintf(made, sizeof(made), "Q57CON|cells|r=1|err=kept|lt=%d,%d|rb=%d,%d", region.left,
             region.top, region.right, region.bottom);
    console_trace_expect("cells", "Q57CON|cells|", made);
    expect_row("cells1", 1, 56);
    expect_row("cells2", 2, 56);
}

static ConsoleCell cell(int32_t x, int32_t y)
{
    return cells[(uint32_t) y * screen.width + (uint32_t) x];
}

static void fresh(void)
{
    console_screen_init(&screen, cells, CONSOLE_SCREEN_DEFAULT_WIDTH,
                        CONSOLE_SCREEN_DEFAULT_HEIGHT);
}

/* What no trace decides: the module's PROVISIONAL rules, held as written. */
static void test_unmeasured(void)
{
    char eighty[81];

    fresh();
    host_expect_u32("defaults: width", screen.width, 80);
    host_expect_u32("defaults: height", screen.height, 24);
    host_expect_u32("defaults: attribute", screen.attr, 7);
    host_expect_u32("defaults: cursor size", screen.cursor_size, 12);
    host_expect("defaults: cursor shown", screen.cursor_visible);
    host_expect_u32("defaults: mode", screen.mode, 3);
    host_expect_u32("defaults: window right", (uint32_t) screen.window.right, 79);
    host_expect_u32("defaults: window bottom", (uint32_t) screen.window.bottom, 23);
    host_expect("defaults: blank", cell(79, 23).ch == ' ' && cell(79, 23).attr == 7);

    memset(eighty, 'x', 80);
    eighty[80] = '\0';
    write_text(eighty);
    host_expect("wrap: next row at once",
                screen.cursor_x == 0 && screen.cursor_y == 1 && cell(79, 0).ch == 'x');

    fresh();
    screen.mode = CONSOLE_SCREEN_PROCESSED;
    write_text(eighty);
    write_text("yz");
    host_expect("no wrap: the last column is overwritten",
                screen.cursor_x == 79 && screen.cursor_y == 0 && cell(79, 0).ch == 'z' &&
                    cell(0, 1).ch == ' ');

    fresh();
    write_text("top");
    console_screen_set_cursor(&screen, 0, 23);
    screen.attr = 0x1E;
    write_text("last\n");
    host_expect("bottom: the page moves up a row", cell(0, 22).ch == 'l' && cell(0, 0).ch == ' ' &&
                                                       screen.cursor_y == 23 &&
                                                       screen.cursor_x == 0);
    host_expect("bottom: the new row in the current attribute",
                cell(5, 23).ch == ' ' && cell(5, 23).attr == 0x1E);

    fresh();
    console_screen_set_cursor(&screen, 3, 0);
    screen.attr = 0x4F;
    write_text("\t");
    host_expect("tab: spaces to the stop", screen.cursor_x == 8 && cell(3, 0).attr == 0x4F &&
                                               cell(7, 0).attr == 0x4F && cell(8, 0).attr == 0x07);
    console_screen_set_cursor(&screen, 75, 0);
    write_text("\t");
    host_expect("tab: the last stop wraps", screen.cursor_x == 0 && screen.cursor_y == 1);
    write_text("\b");
    host_expect("backspace at column 0 stays", screen.cursor_x == 0 && screen.cursor_y == 1);

    fresh();
    screen.mode = 0;
    write_text("\r\n\t\b\a");
    host_expect("unprocessed: control bytes are drawn",
                cell(0, 0).ch == '\r' && cell(1, 0).ch == '\n' && cell(4, 0).ch == '\a' &&
                    screen.cursor_x == 5);

    fresh();
    host_expect_u32("fill: stops at the page's end",
                    console_screen_fill_chars(&screen, '#', 10, 75, 23), 5);
    host_expect_u32("fill: off the page", console_screen_fill_chars(&screen, '#', 10, 80, 0), 0);
    host_expect_u32("fill: attribute's low byte",
                    console_screen_fill_attrs(&screen, 0x1234, 1, 0, 0), 1);
    host_expect_u32("fill: attribute kept", cell(0, 0).attr, 0x34);

    uint8_t text[4] = {'w', 'x', 'y', 'z'};
    uint16_t attrs[4] = {0x11, 0x22, 0x33, 0x44};

    host_expect_u32("write chars: wraps rows", console_screen_write_chars(&screen, text, 4, 78, 3),
                    4);
    host_expect("write chars: keeps attributes",
                cell(0, 4).ch == 'y' && cell(1, 4).ch == 'z' && cell(1, 4).attr == 7);
    host_expect_u32("write attrs", console_screen_write_attrs(&screen, attrs, 4, 78, 3), 4);
    host_expect("write attrs: keeps characters", cell(1, 4).ch == 'z' && cell(1, 4).attr == 0x44);

    ConsoleCharInfo block[8];
    ConsoleCharInfo back[8];

    for (uint16_t i = 0; i < 8; i++) {
        block[i].ch = (uint16_t) ('A' + i);
        block[i].attr = (uint16_t) (0x10 + i);
    }

    ConsoleRect region = rect(78, 0, 81, 1);

    host_expect("rect: cut at the right edge",
                console_screen_write_rect(&screen, block, 4, 2, 0, 0, &region));
    host_expect("rect: region handed back",
                region.left == 78 && region.top == 0 && region.right == 79 && region.bottom == 1);
    host_expect("rect: first columns written", cell(78, 0).ch == 'A' && cell(79, 1).ch == 'F');
    region = rect(-1, 5, 1, 5);
    host_expect("rect: cut at the left edge",
                console_screen_write_rect(&screen, block, 4, 2, 0, 0, &region));
    host_expect("rect: block start moved", region.left == 0 && cell(0, 5).ch == 'B' &&
                                               cell(1, 5).ch == 'C' && region.right == 1);
    region = rect(0, 0, 1, 0);
    host_expect("rect: block start outside the block",
                !console_screen_write_rect(&screen, block, 4, 2, 4, 0, &region));
    region = rect(78, 0, 81, 1);
    memset(back, 0, sizeof(back));
    host_expect("rect: read back", console_screen_read_rect(&screen, back, 4, 2, 0, 0, &region));
    host_expect("rect: read cells", back[0].ch == 'A' && back[1].attr == 0x11 &&
                                        back[4].ch == 'E' && back[5].ch == 'F');

    fresh();
    for (uint32_t y = 0; y < 24; y++) {
        console_screen_fill_chars(&screen, (uint8_t) ('a' + y), 80, 0, (int32_t) y);
    }

    ConsoleRect page = rect(0, 0, 79, 23);
    ConsoleCell blank = {' ', 0x07};

    host_expect("scroll: up a row", console_screen_scroll(&screen, &page, NULL, 0, -1, blank));
    host_expect("scroll: rows moved up", cell(0, 0).ch == 'b' && cell(79, 22).ch == 'x');
    host_expect("scroll: the bottom row filled", cell(0, 23).ch == ' ');

    fresh();
    for (uint32_t y = 0; y < 24; y++) {
        console_screen_fill_chars(&screen, (uint8_t) ('a' + y), 80, 0, (int32_t) y);
    }
    host_expect("resize: taller", console_screen_resize(&screen, 80, 50));
    host_expect("resize: rows kept", cell(79, 23).ch == 'x' && cell(0, 0).ch == 'a');
    host_expect("resize: new rows blank", cell(0, 24).ch == ' ' && cell(79, 49).ch == ' ');
    host_expect("resize: past the storage", !console_screen_resize(&screen, 81, 50));
    host_expect("resize: narrower than the window", !console_screen_resize(&screen, 40, 10));

    ConsoleRect window = rect(0, 10, 79, 33);

    host_expect("window: on the page", console_screen_set_window(&screen, &window));
    host_expect("resize: the window must stay on it", !console_screen_resize(&screen, 80, 24));
    window = rect(0, 40, 79, 63);
    host_expect("window: off the page", !console_screen_set_window(&screen, &window));
    window = rect(0, 0, 39, 9);
    console_screen_set_window(&screen, &window);
    console_screen_set_cursor(&screen, 70, 30);
    host_expect("resize: narrower", console_screen_resize(&screen, 40, 10));
    host_expect("resize: columns kept",
                cell(39, 0).ch == 'a' && cell(0, 9).ch == 'j' && cell(39, 9).ch == 'j');
    host_expect("resize: the cursor moves in", screen.cursor_x == 39 && screen.cursor_y == 9);
    host_expect("resize: wider again", console_screen_resize(&screen, 80, 24));
    host_expect("resize: columns gained blank",
                cell(39, 0).ch == 'a' && cell(40, 0).ch == ' ' && cell(0, 10).ch == ' ');

    ConsoleRect off = rect(80, 0, 90, 3);

    host_expect("scroll: a source off the page",
                !console_screen_scroll(&screen, &off, NULL, 0, 0, blank));
}

void test_console_screen(void)
{
    host_expect("Q57CON's trace", console_trace_load());
    replay_q57con();
    test_unmeasured();
}
