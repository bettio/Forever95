/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The desktop onto the screen (ADR-403): its 32-bit pixels into whatever the
 * mode stores, each colour's top bits at its field's place. A screen whose
 * pixel is the desktop's own takes rows as they are. An exclusive program's
 * 16-bit buffer goes through a table of every word (M4), each field widened as
 * a card shows a 16-bit mode, its bits moved up with nothing below them, so
 * that a screen of the buffer's own kind takes the words as they are. Pure.
 */

#include "present.h"

#include <stddef.h>
#include <stdbool.h>

static bool same_as_desktop(const PresentScreen *screen)
{
    return screen->bits_per_pixel == 32U && screen->red.size == 8U && screen->red.position == 16U &&
           screen->green.size == 8U && screen->green.position == 8U && screen->blue.size == 8U &&
           screen->blue.position == 0U;
}

static uint32_t field_of(uint32_t value, PresentField field)
{
    return (value >> (8U - field.size)) << field.position;
}

uint32_t present_pack(const PresentScreen *screen, uint32_t xrgb)
{
    return field_of((xrgb >> 16) & 0xFFU, screen->red) |
           field_of((xrgb >> 8) & 0xFFU, screen->green) | field_of(xrgb & 0xFFU, screen->blue);
}

static uint32_t bytes_per_pixel(const PresentScreen *screen)
{
    return (screen->bits_per_pixel + 7U) / 8U;
}

static void copy_row(const PresentScreen *screen, uint8_t *into, const uint32_t *out_of,
                     uint32_t count)
{
    uint32_t bytes = bytes_per_pixel(screen);

    if (same_as_desktop(screen)) {
        for (uint32_t x = 0; x < count; x++) {
            ((uint32_t *) into)[x] = out_of[x];
        }
        return;
    }
    for (uint32_t x = 0; x < count; x++) {
        uint32_t value = present_pack(screen, out_of[x]);

        for (uint32_t byte = 0; byte < bytes; byte++) {
            into[x * bytes + byte] = (uint8_t) (value >> (8U * byte));
        }
    }
}

/* A rectangle cut to what the screen and the source both have; false when nothing is left. */
static bool cut(const PresentScreen *screen, uint32_t source_width, uint32_t source_height,
                int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    uint32_t width = screen->width < source_width ? screen->width : source_width;
    uint32_t height = screen->height < source_height ? screen->height : source_height;

    if (*left < 0) {
        *left = 0;
    }
    if (*top < 0) {
        *top = 0;
    }
    if (*right > (int32_t) width) {
        *right = (int32_t) width;
    }
    if (*bottom > (int32_t) height) {
        *bottom = (int32_t) height;
    }

    return *left < *right && *top < *bottom;
}

void present_rect(const PresentScreen *screen, const PresentDesktop *desktop, int32_t left,
                  int32_t top, int32_t right, int32_t bottom)
{
    if (!cut(screen, desktop->width, desktop->height, &left, &top, &right, &bottom)) {
        return;
    }

    uint32_t bytes = bytes_per_pixel(screen);

    for (int32_t y = top; y < bottom; y++) {
        const uint32_t *out_of =
            (const uint32_t *) (desktop->pixels + (uint32_t) y * desktop->pitch) + left;
        uint8_t *into = screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) left * bytes;

        copy_row(screen, into, out_of, (uint32_t) (right - left));
    }
}

static uint32_t widened(uint32_t value, uint32_t bits)
{
    return value << (8U - bits);
}

void present_table_make(PresentTable *table, const PresentScreen *screen, present_words_t words)
{
    table->words = words;
    for (uint32_t word = 0; word < PRESENT_WORDS; word++) {
        uint32_t red =
            words == PresentWords565 ? widened(word >> 11, 5U) : widened((word >> 10) & 0x1FU, 5U);
        uint32_t green = words == PresentWords565 ? widened((word >> 5) & 0x3FU, 6U)
                                                  : widened((word >> 5) & 0x1FU, 5U);
        uint32_t blue = widened(word & 0x1FU, 5U);

        table->value[word] = present_pack(screen, red << 16 | green << 8 | blue);
    }
}

/* Whether the screen stores the words as they are: 5:6:5 in 16 bits, or 5:5:5 in 15. */
static bool same_as_words(const PresentScreen *screen, present_words_t words)
{
    uint32_t green_bits = words == PresentWords565 ? 6U : 5U;

    return screen->bits_per_pixel == (words == PresentWords565 ? 16U : 15U) &&
           screen->red.size == 5U && screen->red.position == 5U + green_bits &&
           screen->green.size == green_bits && screen->green.position == 5U &&
           screen->blue.size == 5U && screen->blue.position == 0U;
}

void present_words_rect(const PresentScreen *screen, const PresentTable *table,
                        const PresentBuffer *buffer, int32_t left, int32_t top, int32_t right,
                        int32_t bottom)
{
    if (!cut(screen, buffer->width, buffer->height, &left, &top, &right, &bottom)) {
        return;
    }

    uint32_t bytes = bytes_per_pixel(screen);
    bool as_they_are = same_as_words(screen, table->words);

    for (int32_t y = top; y < bottom; y++) {
        const uint16_t *out_of =
            (const uint16_t *) (buffer->pixels + (uint32_t) y * buffer->pitch) + left;
        uint8_t *into = screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) left * bytes;
        uint32_t count = (uint32_t) (right - left);

        if (as_they_are) {
            for (uint32_t x = 0; x < count; x++) {
                ((uint16_t *) into)[x] = out_of[x];
            }
        } else if (bytes == 4U) {
            for (uint32_t x = 0; x < count; x++) {
                ((uint32_t *) into)[x] = table->value[out_of[x]];
            }
        } else {
            for (uint32_t x = 0; x < count; x++) {
                uint32_t value = table->value[out_of[x]];

                for (uint32_t byte = 0; byte < bytes; byte++) {
                    into[x * bytes + byte] = (uint8_t) (value >> (8U * byte));
                }
            }
        }
    }
}

/*
 * A pointer drawn as Windows draws a cursor, over what the screen shows: each
 * pixel ANDed with its mask bit's all or nothing, then XORed with its colour
 * as the screen stores it; cut at the screen's edges.
 */
void present_pointer(const PresentScreen *screen, const uint8_t *and_mask, const uint32_t *colours,
                     int32_t left, int32_t top)
{
    uint32_t bytes = bytes_per_pixel(screen);

    for (uint32_t row = 0; row < PRESENT_POINTER_SIZE; row++) {
        int32_t y = top + (int32_t) row;

        if (y < 0 || y >= (int32_t) screen->height) {
            continue;
        }
        for (uint32_t column = 0; column < PRESENT_POINTER_SIZE; column++) {
            int32_t x = left + (int32_t) column;

            if (x < 0 || x >= (int32_t) screen->width) {
                continue;
            }

            uint32_t bit = row * PRESENT_POINTER_SIZE + column;
            bool keep = (and_mask[bit / 8U] & (0x80U >> (bit % 8U))) != 0;
            uint8_t *at = screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) x * bytes;
            uint32_t value = 0;

            for (uint32_t byte = 0; byte < bytes; byte++) {
                value |= (uint32_t) at[byte] << (8U * byte);
            }
            value = (keep ? value : 0U) ^ present_pack(screen, colours[bit]);
            for (uint32_t byte = 0; byte < bytes; byte++) {
                at[byte] = (uint8_t) (value >> (8U * byte));
            }
        }
    }
}

void present_clear_outside(const PresentScreen *screen, const PresentDesktop *desktop)
{
    uint32_t bytes = bytes_per_pixel(screen);

    for (uint32_t y = 0; y < screen->height; y++) {
        uint32_t from = y < desktop->height ? desktop->width : 0;
        uint8_t *row = screen->pixels + y * screen->pitch;

        for (uint32_t at = from * bytes; at < screen->width * bytes; at++) {
            row[at] = 0;
        }
    }
}
