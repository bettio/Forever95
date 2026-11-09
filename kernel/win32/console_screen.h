/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CONSOLE_SCREEN_H_
#define _CONSOLE_SCREEN_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A console's screen buffer as Windows 95 keeps it: a page of text-mode
 * cells, one character byte and one attribute byte each, a cursor, the
 * attribute new text takes and the output mode. Each operation does what
 * Q57CON measured; what no trace decides is marked PROVISIONAL where it is
 * chosen. Pure, so the host holds it to Q57CON's trace line by line.
 */

#define CONSOLE_SCREEN_DEFAULT_WIDTH 80U
#define CONSOLE_SCREEN_DEFAULT_HEIGHT 24U
/* Windows 95's largest text page, 80 columns by 50 rows (PROVISIONAL). */
#define CONSOLE_SCREEN_MAX_CELLS (80U * 50U)
#define CONSOLE_SCREEN_DEFAULT_ATTR 0x07U
#define CONSOLE_SCREEN_DEFAULT_CURSOR_SIZE 12U

/* SetConsoleMode's output bits. */
#define CONSOLE_SCREEN_PROCESSED 0x1U
#define CONSOLE_SCREEN_WRAP 0x2U
#define CONSOLE_SCREEN_MODES (CONSOLE_SCREEN_PROCESSED | CONSOLE_SCREEN_WRAP)

typedef struct
{
    uint8_t ch;
    uint8_t attr;
} ConsoleCell;

_Static_assert(sizeof(ConsoleCell) == 2, "a cell is a character and an attribute byte");

/* Inclusive on every side, as SMALL_RECT is. */
typedef struct
{
    int16_t left;
    int16_t top;
    int16_t right;
    int16_t bottom;
} ConsoleRect;

_Static_assert(sizeof(ConsoleRect) == 8, "SMALL_RECT's layout");

/* CHAR_INFO's layout: the character in the low byte of a 16-bit union. */
typedef struct
{
    uint16_t ch;
    uint16_t attr;
} ConsoleCharInfo;

_Static_assert(sizeof(ConsoleCharInfo) == 4, "CHAR_INFO's layout");

typedef struct
{
    ConsoleCell *cells;
    uint16_t width;
    uint16_t height;
    uint16_t cursor_x;
    uint16_t cursor_y;
    uint8_t cursor_size;
    bool cursor_visible;
    uint8_t attr;
    uint32_t mode;
    ConsoleRect window;
} ConsoleScreen;

/**
 * @brief A blank page in Windows 95's defaults
 *
 * Spaces in attribute 7, the cursor at the top left, 12% high and shown,
 * processed and wrapping output, the window the whole page (Q57CON's
 * `sbinfo`, `sbwin` and `curinfo`).
 *
 * @param cells width * height cells, owned by the caller
 */
void console_screen_init(ConsoleScreen *screen, ConsoleCell *cells, uint16_t width,
                         uint16_t height);

/**
 * @brief Whether a cell is on the page
 */
bool console_screen_contains(const ConsoleScreen *screen, int32_t x, int32_t y);

/**
 * @brief Give the page a new size, keeping each cell that still fits where it was
 *
 * The cells must fit the caller's storage, and the window must fit the new
 * page where it is; cells the page gains are blank in the screen's
 * attribute, and the cursor moves in if it would fall off (PROVISIONAL:
 * Windows 95's resize was not measured).
 *
 * @return false, leaving the page alone, when the size is refused
 */
bool console_screen_resize(ConsoleScreen *screen, uint16_t width, uint16_t height);

/**
 * @brief Move or size the window, which must lie on the page
 *
 * @return false, leaving the window alone, when it does not
 */
bool console_screen_set_window(ConsoleScreen *screen, const ConsoleRect *window);

/**
 * @brief Write text at the cursor, as WriteFile and WriteConsoleA do
 *
 * With processed output, CR goes to column 0, LF to column 0 of the next
 * row, TAB to the next multiple of 8, BS one column back without erasing,
 * and BEL nowhere (Q57CON's `wcon`, `wfile` and `text` rows). Every other
 * byte is drawn in the screen's attribute.
 */
void console_screen_write(ConsoleScreen *screen, const uint8_t *bytes, uint32_t count);

/**
 * @brief Move the cursor
 *
 * @return false when the cell is off the page, which leaves the cursor
 */
bool console_screen_set_cursor(ConsoleScreen *screen, int32_t x, int32_t y);

/**
 * @brief Fill cells with one character from (x, y), row after row
 *
 * A fill runs on into the next row and stops at the page's end (Q57CON's
 * `wrap` fill); it leaves attributes alone.
 *
 * @return How many cells were filled: 0 when (x, y) is off the page
 */
uint32_t console_screen_fill_chars(ConsoleScreen *screen, uint8_t ch, uint32_t count, int32_t x,
                                   int32_t y);

/**
 * @brief Fill cells with one attribute from (x, y), row after row
 *
 * Only the attribute's low byte is kept (PROVISIONAL: a text page has no
 * room for more).
 *
 * @return How many cells were filled
 */
uint32_t console_screen_fill_attrs(ConsoleScreen *screen, uint16_t attr, uint32_t count, int32_t x,
                                   int32_t y);

/**
 * @brief Read characters from (x, y), row after row
 *
 * @return How many were read
 */
uint32_t console_screen_read_chars(const ConsoleScreen *screen, uint8_t *out, uint32_t count,
                                   int32_t x, int32_t y);

/**
 * @brief Read attributes from (x, y), row after row, as WORDs
 *
 * @return How many were read
 */
uint32_t console_screen_read_attrs(const ConsoleScreen *screen, uint16_t *out, uint32_t count,
                                   int32_t x, int32_t y);

/**
 * @brief Write characters from (x, y), row after row, keeping attributes
 *
 * @return How many were written
 */
uint32_t console_screen_write_chars(ConsoleScreen *screen, const uint8_t *chars, uint32_t count,
                                    int32_t x, int32_t y);

/**
 * @brief Write attributes from (x, y), row after row, keeping characters
 *
 * @return How many were written
 */
uint32_t console_screen_write_attrs(ConsoleScreen *screen, const uint16_t *attrs, uint32_t count,
                                    int32_t x, int32_t y);

/**
 * @brief Where a block of CHAR_INFOs and a region of the page meet
 *
 * The region is cut to what the block holds from (at_x, at_y), then to the
 * page; whatever is cut off its left and top moves the block's start on.
 *
 * @param at_x In: the block's column for the region's left. Out: moved on
 * @param region In: the region asked for. Out: the region that meets
 * @return false when they do not meet
 */
bool console_screen_block_meet(const ConsoleScreen *screen, uint16_t block_width,
                               uint16_t block_height, int32_t *at_x, int32_t *at_y,
                               ConsoleRect *region);

/**
 * @brief Copy a block of CHAR_INFOs into a region of the page
 *
 * The region is cut to the page and to what the block holds from
 * (from_x, from_y); the region written is handed back (Q57CON's `cells`).
 *
 * @param block block_width * block_height entries
 * @param region In: where to write. Out: where was written
 * @return false when nothing could be written
 */
bool console_screen_write_rect(ConsoleScreen *screen, const ConsoleCharInfo *block,
                               uint16_t block_width, uint16_t block_height, int32_t from_x,
                               int32_t from_y, ConsoleRect *region);

/**
 * @brief Copy a region of the page into a block of CHAR_INFOs
 *
 * @param region In: what to read. Out: what was read
 * @return false when nothing could be read
 */
bool console_screen_read_rect(const ConsoleScreen *screen, ConsoleCharInfo *block,
                              uint16_t block_width, uint16_t block_height, int32_t to_x,
                              int32_t to_y, ConsoleRect *region);

/**
 * @brief Move a region, as ScrollConsoleScreenBufferA does
 *
 * Only the part of the destination inside the clip (and the page) is
 * written, from the source cells that land there; then the cells of that
 * source part which were not written over take the fill (Q57CON's `scroll`
 * and `scrollclip`: six cells filled, not the ten the whole clipped source
 * would give). One clipped case was measured, so the rule is PROVISIONAL
 * past it.
 *
 * @param clip The clip rectangle, or NULL for the whole page
 * @return false when the source misses the page
 */
bool console_screen_scroll(ConsoleScreen *screen, const ConsoleRect *source,
                           const ConsoleRect *clip, int32_t dest_x, int32_t dest_y,
                           ConsoleCell fill);

#ifdef __cplusplus
}
#endif

#endif /* _CONSOLE_SCREEN_H_ */
