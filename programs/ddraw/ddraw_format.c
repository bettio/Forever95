/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_format.h"

#include <stddef.h>

typedef struct FormatEntry
{
    ddraw_format_t format;
    uint32_t flags;
    uint32_t bits;
    uint32_t red;
    uint32_t green;
    uint32_t blue;
    uint32_t bytes;
} FormatEntry;

/* An 8-bit surface says RGB beside its indexes, as the ones DirectX describes do. */
static const FormatEntry formats[] = {
    {DdrawFormatPalette8, DDRAW_PIXEL_INDEXED8 | DDRAW_PIXEL_RGB, 8, 0, 0, 0, 1},
    {DdrawFormatRgb555, DDRAW_PIXEL_RGB, 16, 0x7C00U, 0x03E0U, 0x001FU, 2},
    {DdrawFormatRgb565, DDRAW_PIXEL_RGB, 16, 0xF800U, 0x07E0U, 0x001FU, 2},
    {DdrawFormatRgb24, DDRAW_PIXEL_RGB, 24, 0xFF0000U, 0x00FF00U, 0x0000FFU, 3},
    {DdrawFormatRgb32, DDRAW_PIXEL_RGB, 32, 0xFF0000U, 0x00FF00U, 0x0000FFU, 4},
};

#define FORMATS_COUNT (sizeof(formats) / sizeof(formats[0]))

static const FormatEntry *entry_of(ddraw_format_t format)
{
    for (uint32_t index = 0; index < FORMATS_COUNT; index++) {
        if (formats[index].format == format) {
            return &formats[index];
        }
    }
    return NULL;
}

void ddraw_format_words(ddraw_format_t format, DdrawPixelWords *words)
{
    const FormatEntry *entry = entry_of(format);

    words->flags = 0;
    words->fourcc = 0;
    words->bits = 0;
    words->red = 0;
    words->green = 0;
    words->blue = 0;
    words->alpha = 0;
    if (entry == NULL) {
        return;
    }
    words->flags = entry->flags;
    words->bits = entry->bits;
    words->red = entry->red;
    words->green = entry->green;
    words->blue = entry->blue;
}

/*
 * Indexes are taken with or without the RGB flag, their masks unread; a
 * colour format must be one of ours to the mask, with no other flag. Which
 * of these DirectX 3 refuses is PROVISIONAL until Q106SURF's format cases.
 */
ddraw_format_t ddraw_format_read(const DdrawPixelWords *words)
{
    uint32_t indexes = DDRAW_PIXEL_INDEXED1 | DDRAW_PIXEL_INDEXED2 | DDRAW_PIXEL_INDEXED4 |
                       DDRAW_PIXEL_INDEXED_TO8 | DDRAW_PIXEL_INDEXED8;

    if ((words->flags & DDRAW_PIXEL_FOURCC) != 0) {
        return DdrawFormatNone;
    }
    if ((words->flags & indexes) != 0) {
        if ((words->flags & ~DDRAW_PIXEL_RGB) == DDRAW_PIXEL_INDEXED8 && words->bits == 8) {
            return DdrawFormatPalette8;
        }
        return DdrawFormatNone;
    }
    if (words->flags != DDRAW_PIXEL_RGB) {
        return DdrawFormatNone;
    }
    for (uint32_t index = 0; index < FORMATS_COUNT; index++) {
        const FormatEntry *entry = &formats[index];

        if (entry->flags == DDRAW_PIXEL_RGB && entry->bits == words->bits &&
            entry->red == words->red && entry->green == words->green &&
            entry->blue == words->blue) {
            return entry->format;
        }
    }
    return DdrawFormatNone;
}

uint32_t ddraw_format_bytes(ddraw_format_t format)
{
    const FormatEntry *entry = entry_of(format);

    return entry != NULL ? entry->bytes : 0;
}

/* 16 bits are 5-6-5 on our display; PROVISIONAL until Q106DDRW's mode list. */
/*
 * A key leaves out the bits no colour has, 32 bits' top byte among them.
 * PROVISIONAL until Q106SURF's key cases.
 */
uint32_t ddraw_format_key_mask(ddraw_format_t format)
{
    const FormatEntry *entry = entry_of(format);

    if (entry == NULL) {
        return 0;
    }
    if (entry->format == DdrawFormatPalette8) {
        return 0xFFU;
    }
    return entry->red | entry->green | entry->blue;
}

ddraw_format_t ddraw_format_of_depth(uint32_t bits)
{
    switch (bits) {
    case 8:
        return DdrawFormatPalette8;
    case 16:
        return DdrawFormatRgb565;
    case 24:
        return DdrawFormatRgb24;
    case 32:
        return DdrawFormatRgb32;
    default:
        return DdrawFormatNone;
    }
}

/*
 * A 16-bit screen holds 5:5:5 words, as Windows 95's Cirrus driver sets it
 * up and as the display server shows them (Q106FULL; ADR-415), though DirectX
 * lists its 16-bit modes as 5:6:5 (Q106DDRW).
 */
ddraw_format_t ddraw_format_of_screen(uint32_t bits)
{
    return bits == 16U ? DdrawFormatRgb555 : ddraw_format_of_depth(bits);
}
