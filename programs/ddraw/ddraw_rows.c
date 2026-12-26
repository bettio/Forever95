/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_rows.h"

#include <stdbool.h>

/* A word at a time where both rows have one: a screen is looked over at each DC. */
static bool same_row(const uint8_t *a, const uint8_t *b, uint32_t bytes)
{
    uint32_t at = 0;

    if ((((uintptr_t) a | (uintptr_t) b) & 3U) == 0) {
        for (; at + 4U <= bytes; at += 4U) {
            if (*(const uint32_t *) (const void *) (a + at) !=
                *(const uint32_t *) (const void *) (b + at)) {
                return false;
            }
        }
    }
    for (; at < bytes; at++) {
        if (a[at] != b[at]) {
            return false;
        }
    }
    return true;
}

void ddraw_rows_changed(uint8_t *to, uint32_t to_pitch, const uint8_t *from, uint32_t from_pitch,
                        uint32_t bytes, uint32_t height)
{
    for (uint32_t y = 0; y < height; y++) {
        if (!same_row(to, from, bytes)) {
            for (uint32_t at = 0; at < bytes; at++) {
                to[at] = from[at];
            }
        }
        to += to_pitch;
        from += from_pitch;
    }
}

void ddraw_rows_drawn(uint8_t *to, uint32_t to_pitch, const uint8_t *from, uint32_t from_pitch,
                      uint32_t width, uint32_t height, const uint32_t *colours)
{
    for (uint32_t y = 0; y < height; y++) {
        if (!same_row(to, from, width)) {
            for (uint32_t x = 0; x < width; x++) {
                if (to[x] != from[x] && colours[to[x]] != colours[from[x]]) {
                    to[x] = from[x];
                }
            }
        }
        to += to_pitch;
        from += from_pitch;
    }
}
