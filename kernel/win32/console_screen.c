/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "console_screen.h"

#include <stddef.h>

#include "libk.h"

#define BLANK ' '
#define TAB_STOP 8U

static ConsoleCell *cell_at(const ConsoleScreen *screen, int32_t x, int32_t y)
{
    return &screen->cells[(uint32_t) y * screen->width + (uint32_t) x];
}

static uint32_t cell_count(const ConsoleScreen *screen)
{
    return (uint32_t) screen->width * screen->height;
}

/* How many cells a run of @p count from (x, y) covers before the page ends. */
static uint32_t run_length(const ConsoleScreen *screen, uint32_t count, int32_t x, int32_t y)
{
    if (!console_screen_contains(screen, x, y)) {
        return 0;
    }

    uint32_t left = cell_count(screen) - ((uint32_t) y * screen->width + (uint32_t) x);

    return count < left ? count : left;
}

void console_screen_init(ConsoleScreen *screen, ConsoleCell *cells, uint16_t width, uint16_t height)
{
    screen->cells = cells;
    screen->width = width;
    screen->height = height;
    screen->cursor_x = 0;
    screen->cursor_y = 0;
    screen->cursor_size = CONSOLE_SCREEN_DEFAULT_CURSOR_SIZE;
    screen->cursor_visible = true;
    screen->attr = CONSOLE_SCREEN_DEFAULT_ATTR;
    screen->mode = CONSOLE_SCREEN_MODES;
    screen->window.left = 0;
    screen->window.top = 0;
    screen->window.right = (int16_t) (width - 1U);
    screen->window.bottom = (int16_t) (height - 1U);

    for (uint32_t i = 0; i < (uint32_t) width * height; i++) {
        cells[i].ch = BLANK;
        cells[i].attr = CONSOLE_SCREEN_DEFAULT_ATTR;
    }
}

bool console_screen_contains(const ConsoleScreen *screen, int32_t x, int32_t y)
{
    return x >= 0 && y >= 0 && x < (int32_t) screen->width && y < (int32_t) screen->height;
}

static void blank_cells(ConsoleCell *cells, uint32_t count, uint8_t attr)
{
    for (uint32_t i = 0; i < count; i++) {
        cells[i].ch = BLANK;
        cells[i].attr = attr;
    }
}

/*
 * Rows move to their new stride in the order that never overwrites a row
 * still to be moved: from the bottom when rows widen, from the top when
 * they narrow.
 */
bool console_screen_resize(ConsoleScreen *screen, uint16_t width, uint16_t height)
{
    uint32_t old_width = screen->width;
    uint32_t old_height = screen->height;
    uint32_t kept_rows = height < old_height ? height : old_height;
    uint32_t kept_columns = width < old_width ? width : old_width;

    if (width == 0 || height == 0 || (uint32_t) width * height > CONSOLE_SCREEN_MAX_CELLS ||
        screen->window.right >= (int32_t) width || screen->window.bottom >= (int32_t) height) {
        return false;
    }
    if (width > old_width) {
        for (uint32_t y = kept_rows; y-- > 0;) {
            memmove(&screen->cells[y * width], &screen->cells[y * old_width],
                    kept_columns * sizeof(ConsoleCell));
            blank_cells(&screen->cells[y * width + kept_columns], width - kept_columns,
                        screen->attr);
        }
    } else {
        for (uint32_t y = 0; y < kept_rows; y++) {
            memmove(&screen->cells[y * width], &screen->cells[y * old_width],
                    kept_columns * sizeof(ConsoleCell));
        }
    }
    if (height > kept_rows) {
        blank_cells(&screen->cells[kept_rows * width], (height - kept_rows) * width, screen->attr);
    }
    screen->width = width;
    screen->height = height;
    if (screen->cursor_x >= width) {
        screen->cursor_x = (uint16_t) (width - 1U);
    }
    if (screen->cursor_y >= height) {
        screen->cursor_y = (uint16_t) (height - 1U);
    }

    return true;
}

bool console_screen_set_window(ConsoleScreen *screen, const ConsoleRect *window)
{
    if (window->left < 0 || window->top < 0 || window->left > window->right ||
        window->top > window->bottom || window->right >= (int32_t) screen->width ||
        window->bottom >= (int32_t) screen->height) {
        return false;
    }
    screen->window = *window;

    return true;
}

/* The text moves up a row and the bottom row comes in blank, in the
 * attribute new text takes (PROVISIONAL: Q57CON never wrote past its last
 * row). */
static void scroll_up(ConsoleScreen *screen)
{
    uint32_t row = screen->width;
    uint32_t kept = (uint32_t) (screen->height - 1U) * row;

    memmove(screen->cells, screen->cells + row, kept * sizeof(ConsoleCell));
    blank_cells(screen->cells + kept, row, screen->attr);
}

static void new_line(ConsoleScreen *screen)
{
    screen->cursor_x = 0;
    if ((uint32_t) screen->cursor_y + 1U < screen->height) {
        screen->cursor_y++;
        return;
    }
    scroll_up(screen);
}

/* The cursor goes to the next row as soon as the last column is written
 * (PROVISIONAL: the rule of a text page, unmeasured on Windows 95); without
 * wrapping it stays on the last column. */
static void put(ConsoleScreen *screen, uint8_t ch)
{
    ConsoleCell *cell = cell_at(screen, screen->cursor_x, screen->cursor_y);

    cell->ch = ch;
    cell->attr = screen->attr;
    if ((uint32_t) screen->cursor_x + 1U < screen->width) {
        screen->cursor_x++;
        return;
    }
    if ((screen->mode & CONSOLE_SCREEN_WRAP) != 0) {
        new_line(screen);
    }
}

/* A tab writes spaces up to the next stop (PROVISIONAL: Q57CON's tab
 * crossed cells that were blank already, so moving would look the same). */
static void tab(ConsoleScreen *screen)
{
    uint32_t spaces = TAB_STOP - (screen->cursor_x % TAB_STOP);
    uint32_t room = (uint32_t) screen->width - screen->cursor_x;

    if (spaces > room) {
        spaces = room;
    }
    for (uint32_t i = 0; i < spaces; i++) {
        put(screen, BLANK);
    }
}

static void write_processed(ConsoleScreen *screen, uint8_t byte)
{
    switch (byte) {
    case '\r':
        screen->cursor_x = 0;
        break;
    case '\n':
        new_line(screen);
        break;
    case '\t':
        tab(screen);
        break;
    case '\b':
        /* At column 0 it stays put (PROVISIONAL). */
        if (screen->cursor_x > 0) {
            screen->cursor_x--;
        }
        break;
    case '\a':
        break;
    default:
        put(screen, byte);
        break;
    }
}

void console_screen_write(ConsoleScreen *screen, const uint8_t *bytes, uint32_t count)
{
    bool processed = (screen->mode & CONSOLE_SCREEN_PROCESSED) != 0;

    for (uint32_t i = 0; i < count; i++) {
        if (processed) {
            write_processed(screen, bytes[i]);
        } else {
            put(screen, bytes[i]);
        }
    }
}

bool console_screen_set_cursor(ConsoleScreen *screen, int32_t x, int32_t y)
{
    if (!console_screen_contains(screen, x, y)) {
        return false;
    }
    screen->cursor_x = (uint16_t) x;
    screen->cursor_y = (uint16_t) y;

    return true;
}

uint32_t console_screen_fill_chars(ConsoleScreen *screen, uint8_t ch, uint32_t count, int32_t x,
                                   int32_t y)
{
    uint32_t length = run_length(screen, count, x, y);
    ConsoleCell *first = length != 0 ? cell_at(screen, x, y) : NULL;

    for (uint32_t i = 0; i < length; i++) {
        first[i].ch = ch;
    }

    return length;
}

uint32_t console_screen_fill_attrs(ConsoleScreen *screen, uint16_t attr, uint32_t count, int32_t x,
                                   int32_t y)
{
    uint32_t length = run_length(screen, count, x, y);
    ConsoleCell *first = length != 0 ? cell_at(screen, x, y) : NULL;

    for (uint32_t i = 0; i < length; i++) {
        first[i].attr = (uint8_t) attr;
    }

    return length;
}

uint32_t console_screen_read_chars(const ConsoleScreen *screen, uint8_t *out, uint32_t count,
                                   int32_t x, int32_t y)
{
    uint32_t length = run_length(screen, count, x, y);
    const ConsoleCell *first = length != 0 ? cell_at(screen, x, y) : NULL;

    for (uint32_t i = 0; i < length; i++) {
        out[i] = first[i].ch;
    }

    return length;
}

uint32_t console_screen_read_attrs(const ConsoleScreen *screen, uint16_t *out, uint32_t count,
                                   int32_t x, int32_t y)
{
    uint32_t length = run_length(screen, count, x, y);
    const ConsoleCell *first = length != 0 ? cell_at(screen, x, y) : NULL;

    for (uint32_t i = 0; i < length; i++) {
        out[i] = first[i].attr;
    }

    return length;
}

uint32_t console_screen_write_chars(ConsoleScreen *screen, const uint8_t *chars, uint32_t count,
                                    int32_t x, int32_t y)
{
    uint32_t length = run_length(screen, count, x, y);
    ConsoleCell *first = length != 0 ? cell_at(screen, x, y) : NULL;

    for (uint32_t i = 0; i < length; i++) {
        first[i].ch = chars[i];
    }

    return length;
}

uint32_t console_screen_write_attrs(ConsoleScreen *screen, const uint16_t *attrs, uint32_t count,
                                    int32_t x, int32_t y)
{
    uint32_t length = run_length(screen, count, x, y);
    ConsoleCell *first = length != 0 ? cell_at(screen, x, y) : NULL;

    for (uint32_t i = 0; i < length; i++) {
        first[i].attr = (uint8_t) attrs[i];
    }

    return length;
}

typedef struct
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} Span;

static Span span_of(const ConsoleRect *rect)
{
    Span span = {rect->left, rect->top, rect->right, rect->bottom};

    return span;
}

static Span page_of(const ConsoleScreen *screen)
{
    Span page = {0, 0, (int32_t) screen->width - 1, (int32_t) screen->height - 1};

    return page;
}

static bool span_empty(const Span *span)
{
    return span->left > span->right || span->top > span->bottom;
}

static Span span_cut(const Span *a, const Span *b)
{
    Span cut = {a->left > b->left ? a->left : b->left, a->top > b->top ? a->top : b->top,
                a->right < b->right ? a->right : b->right,
                a->bottom < b->bottom ? a->bottom : b->bottom};

    return cut;
}

static bool span_has(const Span *span, int32_t x, int32_t y)
{
    return x >= span->left && x <= span->right && y >= span->top && y <= span->bottom;
}

static void rect_from(ConsoleRect *rect, const Span *span)
{
    rect->left = (int16_t) span->left;
    rect->top = (int16_t) span->top;
    rect->right = (int16_t) span->right;
    rect->bottom = (int16_t) span->bottom;
}

/*
 * Where a block and a region of the page meet: the region cut to what the
 * block holds from (at_x, at_y), then to the page, with the block's start
 * moved past whatever was cut off the region's left and top.
 */
static bool block_meet(const ConsoleScreen *screen, uint16_t block_width, uint16_t block_height,
                       int32_t *at_x, int32_t *at_y, Span *region)
{
    if (*at_x < 0 || *at_y < 0 || *at_x >= (int32_t) block_width ||
        *at_y >= (int32_t) block_height) {
        return false;
    }
    if (region->right - region->left > (int32_t) block_width - 1 - *at_x) {
        region->right = region->left + (int32_t) block_width - 1 - *at_x;
    }
    if (region->bottom - region->top > (int32_t) block_height - 1 - *at_y) {
        region->bottom = region->top + (int32_t) block_height - 1 - *at_y;
    }
    if (region->left < 0) {
        *at_x -= region->left;
        region->left = 0;
    }
    if (region->top < 0) {
        *at_y -= region->top;
        region->top = 0;
    }

    Span page = page_of(screen);

    *region = span_cut(region, &page);

    return !span_empty(region);
}

bool console_screen_block_meet(const ConsoleScreen *screen, uint16_t block_width,
                               uint16_t block_height, int32_t *at_x, int32_t *at_y,
                               ConsoleRect *region)
{
    Span span = span_of(region);
    bool met = block_meet(screen, block_width, block_height, at_x, at_y, &span);

    if (met) {
        rect_from(region, &span);
    }

    return met;
}

bool console_screen_write_rect(ConsoleScreen *screen, const ConsoleCharInfo *block,
                               uint16_t block_width, uint16_t block_height, int32_t from_x,
                               int32_t from_y, ConsoleRect *region)
{
    Span span = span_of(region);
    bool met = block_meet(screen, block_width, block_height, &from_x, &from_y, &span);

    if (!met) {
        return false;
    }
    for (int32_t y = span.top; y <= span.bottom; y++) {
        for (int32_t x = span.left; x <= span.right; x++) {
            const ConsoleCharInfo *from = &block[(uint32_t) (from_y + y - span.top) * block_width +
                                                 (uint32_t) (from_x + x - span.left)];
            ConsoleCell *cell = cell_at(screen, x, y);

            cell->ch = (uint8_t) from->ch;
            cell->attr = (uint8_t) from->attr;
        }
    }
    rect_from(region, &span);

    return true;
}

bool console_screen_read_rect(const ConsoleScreen *screen, ConsoleCharInfo *block,
                              uint16_t block_width, uint16_t block_height, int32_t to_x,
                              int32_t to_y, ConsoleRect *region)
{
    Span span = span_of(region);
    bool met = block_meet(screen, block_width, block_height, &to_x, &to_y, &span);

    if (!met) {
        return false;
    }
    for (int32_t y = span.top; y <= span.bottom; y++) {
        for (int32_t x = span.left; x <= span.right; x++) {
            ConsoleCharInfo *to = &block[(uint32_t) (to_y + y - span.top) * block_width +
                                         (uint32_t) (to_x + x - span.left)];
            const ConsoleCell *cell = cell_at(screen, x, y);

            to->ch = cell->ch;
            to->attr = cell->attr;
        }
    }
    rect_from(region, &span);

    return true;
}

/* Rows are moved in the order that never reads a row already written. */
static void move_cells(ConsoleScreen *screen, const Span *target, int32_t dx, int32_t dy)
{
    uint32_t bytes = (uint32_t) (target->right - target->left + 1) * sizeof(ConsoleCell);
    int32_t first = dy > 0 ? target->bottom : target->top;
    int32_t last = dy > 0 ? target->top : target->bottom;
    int32_t step = dy > 0 ? -1 : 1;

    for (int32_t y = first;; y += step) {
        memmove(cell_at(screen, target->left, y), cell_at(screen, target->left - dx, y - dy),
                bytes);
        if (y == last) {
            break;
        }
    }
}

bool console_screen_scroll(ConsoleScreen *screen, const ConsoleRect *source,
                           const ConsoleRect *clip, int32_t dest_x, int32_t dest_y,
                           ConsoleCell fill)
{
    Span page = page_of(screen);
    Span whole = span_of(source);
    Span from = span_cut(&whole, &page);

    if (span_empty(&from)) {
        return false;
    }

    Span bound = page;

    if (clip != NULL) {
        Span asked = span_of(clip);

        bound = span_cut(&asked, &page);
    }

    int32_t dx = dest_x - whole.left;
    int32_t dy = dest_y - whole.top;
    Span moved = {from.left + dx, from.top + dy, from.right + dx, from.bottom + dy};
    Span target = span_cut(&moved, &bound);

    /* PROVISIONAL: a scroll that writes nothing fills nothing either. */
    if (span_empty(&target)) {
        return true;
    }

    Span preimage = {target.left - dx, target.top - dy, target.right - dx, target.bottom - dy};

    move_cells(screen, &target, dx, dy);
    for (int32_t y = preimage.top; y <= preimage.bottom; y++) {
        for (int32_t x = preimage.left; x <= preimage.right; x++) {
            /* PROVISIONAL: the clip bounds the fill too; Q57CON's filled
             * cells all lay inside its clip. */
            if (!span_has(&target, x, y) && span_has(&bound, x, y)) {
                *cell_at(screen, x, y) = fill;
            }
        }
    }

    return true;
}
