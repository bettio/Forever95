/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "screen.h"

#include <stdbool.h>
#include <stdint.h>

#include "dos16.h"

#define TEXT_MEMORY 0xB8000U
#define BLUE 0x1FU
#define TITLE 0x1FU
#define BAR 0x70U
#define PLAIN 0x07U
#define TITLE_TEXT "Forever95 Setup"
/* CP437's double line, under the title. */
#define DOUBLE_LINE '\xCD'

static void put_row(uint32_t row, uint32_t column, const char *text, uint32_t length,
                    uint8_t attribute, bool fill)
{
    static uint8_t cells[SCREEN_COLUMNS * 2];
    uint32_t count = 0;

    for (uint32_t i = column; i < SCREEN_COLUMNS && (count < length || fill); i++) {
        cells[count * 2] = count < length ? (uint8_t) text[count] : ' ';
        cells[count * 2 + 1] = attribute;
        count++;
    }
    dos16_far_write(TEXT_MEMORY + (row * SCREEN_COLUMNS + column) * 2, cells, count * 2);
}

void screen_start(const char *keys)
{
    static char underline[sizeof(TITLE_TEXT)];

    dos16_video_text_mode();
    dos16_cursor_shown(false);
    for (uint32_t row = 0; row < SCREEN_ROWS; row++) {
        put_row(row, 0, "", 0, BLUE, true);
    }
    for (uint32_t i = 0; i + 1 < sizeof(TITLE_TEXT); i++) {
        underline[i] = DOUBLE_LINE;
    }
    put_row(1, 1, TITLE_TEXT, sizeof(TITLE_TEXT) - 1, TITLE, false);
    put_row(2, 1, underline, sizeof(TITLE_TEXT) - 1, TITLE, false);
    put_row(SCREEN_ROWS - 1, 0, "", 0, BAR, true);
    put_row(SCREEN_ROWS - 1, 2, keys, dos16_length(keys), BAR, false);
}

uint32_t screen_text(uint32_t row, const char *text)
{
    uint32_t at = 0;
    uint32_t length = dos16_length(text);

    while (at < length && row < SCREEN_ROWS - 1) {
        uint32_t take = length - at;
        uint32_t newline = 0;

        while (newline < take && text[at + newline] != '\n') {
            newline++;
        }
        take = newline;
        if (take > SCREEN_WIDTH) {
            take = SCREEN_WIDTH;
            while (take > 0 && text[at + take] != ' ') {
                take--;
            }
            if (take == 0) {
                take = SCREEN_WIDTH;
            }
        }
        put_row(row++, SCREEN_LEFT, text + at, take, BLUE, false);
        at += take;
        while (at < length && (text[at] == ' ' || text[at] == '\n')) {
            if (text[at++] == '\n' && at < length && text[at] == '\n') {
                row++;
                at++;
            }
        }
    }

    return row;
}

void screen_line(uint32_t row, const char *text)
{
    uint32_t length = dos16_length(text);

    put_row(row, SCREEN_LEFT, text, length < SCREEN_WIDTH ? length : SCREEN_WIDTH, BLUE, true);
}

void screen_end(void)
{
    dos16_video_text_mode();
    for (uint32_t row = 0; row < SCREEN_ROWS; row++) {
        put_row(row, 0, "", 0, PLAIN, true);
    }
    dos16_cursor_at(0, 0);
    dos16_cursor_shown(true);
}
