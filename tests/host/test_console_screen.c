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

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q57CON.TXT"

#define LINE_SIZE 256
/* PROBE.C's q57_chars: at most 22 characters of a row. */
#define ROW_CHARS 22U

static ConsoleCell cells[CONSOLE_SCREEN_MAX_CELLS];
static ConsoleScreen screen;
static char trace[16384];

/* CRC-32 as PROBEPX's probe_crc32 and zlib compute it. */
static uint32_t console_crc32(uint32_t crc, const uint8_t *bytes, uint32_t count)
{
    crc = ~crc;
    for (uint32_t i = 0; i < count; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }

    return ~crc;
}

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t length = fread(trace, 1, sizeof(trace) - 1, file);

    fclose(file);
    trace[length] = '\0';

    return length != 0;
}

/* The trace's line that starts with @p prefix, without its line end. */
static const char *trace_line(const char *prefix, char *out)
{
    size_t prefix_length = strlen(prefix);

    for (const char *line = trace; *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t length = end != NULL ? (size_t) (end - line) : strlen(line);

        if (length >= prefix_length && memcmp(line, prefix, prefix_length) == 0) {
            while (length > 0 && line[length - 1] == '\r') {
                length--;
            }
            if (length >= LINE_SIZE) {
                return NULL;
            }
            memcpy(out, line, length);
            out[length] = '\0';

            return out;
        }
        if (end == NULL) {
            break;
        }
        line = end + 1;
    }

    return NULL;
}

static void expect_line(const char *what, const char *prefix, const char *made)
{
    char line[LINE_SIZE];
    const char *found = trace_line(prefix, line);

    host_expect(what, found != NULL);
    if (found != NULL) {
        host_expect_string(what, made, found);
    }
}

/* Q57CON's q57_row: characters and an attribute checksum of row @p y. */
static void expect_row(const char *tag, int32_t y, uint32_t width)
{
    uint8_t text[128];
    uint16_t attrs[80];
    uint8_t attr_bytes[160];
    char shown[ROW_CHARS + 1];
    char prefix[64];
    char made[LINE_SIZE];

    memset(text, 0, sizeof(text));
    memset(attrs, 0, sizeof(attrs));

    uint32_t count = console_screen_read_chars(&screen, text, width, 0, y);
    uint32_t attr_count = console_screen_read_attrs(&screen, attrs, width, 0, y);
    uint32_t i;

    for (i = 0; i < count && i < ROW_CHARS; i++) {
        shown[i] = (char) (text[i] < 32 ? '~' : text[i]);
    }
    shown[i] = '\0';
    for (uint32_t a = 0; a < attr_count; a++) {
        attr_bytes[2 * a] = (uint8_t) attrs[a];
        attr_bytes[2 * a + 1] = (uint8_t) (attrs[a] >> 8);
    }
    snprintf(prefix, sizeof(prefix), "Q57CON|row|t=%s|y=%d|", tag, (int) y);
    snprintf(made, sizeof(made), "Q57CON|row|t=%s|y=%d|n=%u|c=%s|a0=0x%08X|acrc=0x%08X|err=kept",
             tag, (int) y, (unsigned) count, i != 0 ? shown : "-", (unsigned) attrs[0],
             (unsigned) console_crc32(0, attr_bytes, attr_count * 2U));
    expect_line(tag, prefix, made);
}

static void expect_cursor(const char *tag)
{
    char prefix[64];
    char made[LINE_SIZE];

    snprintf(prefix, sizeof(prefix), "Q57CON|cursor|after=%s|", tag);
    snprintf(made, sizeof(made), "Q57CON|cursor|after=%s|at=%u,%u", tag, (unsigned) screen.cursor_x,
             (unsigned) screen.cursor_y);
    expect_line(tag, prefix, made);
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
    char made[LINE_SIZE];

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
    expect_line("fill", "Q57CON|fill|", made);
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
    expect_line("cells", "Q57CON|cells|", made);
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

    ConsoleRect off = rect(80, 0, 90, 3);

    host_expect("scroll: a source off the page",
                !console_screen_scroll(&screen, &off, NULL, 0, 0, blank));
}

void test_console_screen(void)
{
    host_expect("Q57CON's trace", load_trace());
    replay_q57con();
    test_unmeasured();
}
