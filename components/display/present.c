/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The desktop onto the screen (ADR-403): its 32-bit pixels into whatever the
 * mode stores, each colour's top bits at its field's place. A screen whose
 * pixel is the desktop's own takes rows as they are. Pure.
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

void present_rect(const PresentScreen *screen, const PresentDesktop *desktop, int32_t left,
                  int32_t top, int32_t right, int32_t bottom)
{
    uint32_t width = screen->width < desktop->width ? screen->width : desktop->width;
    uint32_t height = screen->height < desktop->height ? screen->height : desktop->height;

    if (left < 0) {
        left = 0;
    }
    if (top < 0) {
        top = 0;
    }
    if (right > (int32_t) width) {
        right = (int32_t) width;
    }
    if (bottom > (int32_t) height) {
        bottom = (int32_t) height;
    }
    if (left >= right || top >= bottom) {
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
