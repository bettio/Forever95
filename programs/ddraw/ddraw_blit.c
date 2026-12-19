/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_blit.h"

#include <stddef.h>

/*
 * A word read or written at any address and through any type: a surface's
 * bytes are a program's, written through its own pointers. A fixed size
 * makes each a single move, never a call.
 */
static uint32_t load_word(const uint8_t *at)
{
    uint32_t value;

    __builtin_memcpy(&value, at, sizeof(value));
    return value;
}

static void store_word(uint8_t *at, uint32_t value)
{
    __builtin_memcpy(at, &value, sizeof(value));
}

static uint32_t load_pixel(const uint8_t *at, uint32_t bytes)
{
    uint32_t value = 0;

    for (uint32_t index = 0; index < bytes; index++) {
        value |= (uint32_t) at[index] << (8U * index);
    }
    return value;
}

static void store_pixel(uint8_t *at, uint32_t bytes, uint32_t value)
{
    for (uint32_t index = 0; index < bytes; index++) {
        at[index] = (uint8_t) (value >> (8U * index));
    }
}

static bool keyed(const DdrawKey *key, uint32_t value)
{
    if (key == NULL) {
        return false;
    }
    return (value & key->mask) >= key->low && (value & key->mask) <= key->high;
}

void ddraw_blit_fill(const DdrawView *destination, uint32_t colour)
{
    uint32_t bytes = destination->bytes_per_pixel;
    uint32_t row_bytes = destination->width * bytes;
    uint32_t pattern = colour;

    if (bytes == 1U) {
        pattern = (colour & 0xFFU) * 0x01010101U;
    } else if (bytes == 2U) {
        pattern = (colour & 0xFFFFU) | (colour << 16);
    }
    for (uint32_t y = 0; y < destination->height; y++) {
        uint8_t *row = destination->pixels + y * destination->pitch;
        uint32_t done = 0;

        if (bytes == 3U) {
            for (; done < row_bytes; done += 3U) {
                store_pixel(row + done, 3U, colour);
            }
            continue;
        }
        for (; done + 4U <= row_bytes; done += 4U) {
            store_word(row + done, pattern);
        }
        store_pixel(row + done, row_bytes - done, pattern);
    }
}

/* One row's bytes, low addresses first, a word at a time. */
static void copy_forward(uint8_t *to, const uint8_t *from, uint32_t count)
{
    uint32_t done = 0;

    for (; done + 4U <= count; done += 4U) {
        store_word(to + done, load_word(from + done));
    }
    for (; done < count; done++) {
        to[done] = from[done];
    }
}

/* One row's bytes, high addresses first, for a copy to a place after its source. */
static void copy_backward(uint8_t *to, const uint8_t *from, uint32_t count)
{
    uint32_t left = count;

    for (; left >= 4U; left -= 4U) {
        store_word(to + left - 4U, load_word(from + left - 4U));
    }
    while (left > 0) {
        left--;
        to[left] = from[left];
    }
}

/* One row's pixels, those the key takes left as they were, in the copy's direction. */
static void copy_keyed(uint8_t *to, const uint8_t *from, uint32_t width, uint32_t bytes,
                       const DdrawKey *key, bool backward)
{
    for (uint32_t step = 0; step < width; step++) {
        uint32_t x = backward ? width - 1U - step : step;
        uint32_t value = load_pixel(from + x * bytes, bytes);

        if (!keyed(key, value)) {
            store_pixel(to + x * bytes, bytes, value);
        }
    }
}

/*
 * Within one surface the two views are a fixed distance apart, so going
 * through the bytes away from the destination reads each before it is
 * written over: rows and bytes from the last when the destination comes
 * after the source.
 */
void ddraw_blit_copy(const DdrawView *destination, const DdrawView *source, const DdrawKey *key)
{
    bool backward = destination->pixels > source->pixels;
    uint32_t bytes = destination->bytes_per_pixel;
    uint32_t row_bytes = destination->width * bytes;

    for (uint32_t step = 0; step < destination->height; step++) {
        uint32_t y = backward ? destination->height - 1U - step : step;
        uint8_t *to = destination->pixels + y * destination->pitch;
        const uint8_t *from = source->pixels + y * source->pitch;

        if (key != NULL) {
            copy_keyed(to, from, destination->width, bytes, key, backward);
        } else if (backward) {
            copy_backward(to, from, row_bytes);
        } else {
            copy_forward(to, from, row_bytes);
        }
    }
}

/*
 * The nearest source pixel at or before each place, as the destination's
 * fraction of its size. PROVISIONAL until Q106SURF's stretches, whose
 * pixels name their place.
 */
void ddraw_blit_stretch(const DdrawView *destination, const DdrawView *source, const DdrawKey *key)
{
    uint32_t bytes = destination->bytes_per_pixel;

    for (uint32_t y = 0; y < destination->height; y++) {
        uint8_t *to = destination->pixels + y * destination->pitch;
        uint32_t from_y = y * source->height / destination->height;
        const uint8_t *from = source->pixels + from_y * source->pitch;

        for (uint32_t x = 0; x < destination->width; x++) {
            uint32_t from_x = x * source->width / destination->width;
            uint32_t value = load_pixel(from + from_x * bytes, bytes);

            if (!keyed(key, value)) {
                store_pixel(to + x * bytes, bytes, value);
            }
        }
    }
}
