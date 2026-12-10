/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_template.h"

#include <stdbool.h>

#define MF_POPUP16 0x0010U
#define MF_END16 0x0080U
#define POPUP_DEPTH_MAX 8U
#define CP1252_HIGH 0x80U
#define CP1252_HIGH_END 0xA0U

/* Windows-1252's 80h-9Fh; every other byte is its own code point. */
static const uint16_t cp1252_high[CP1252_HIGH_END - CP1252_HIGH] = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};

typedef struct
{
    const uint8_t *in;
    uint32_t length;
    uint32_t at;
    uint8_t *out;
    uint32_t size;
    uint32_t written;
    bool failed;
} Rewrite;

uint16_t w16_ansi_unicode(uint8_t byte)
{
    return byte >= CP1252_HIGH && byte < CP1252_HIGH_END ? cp1252_high[byte - CP1252_HIGH] : byte;
}

static uint32_t take_word(Rewrite *rewrite)
{
    if (rewrite->at + 2U > rewrite->length) {
        rewrite->failed = true;
        return 0;
    }
    rewrite->at += 2U;

    return (uint32_t) rewrite->in[rewrite->at - 2U] | (uint32_t) rewrite->in[rewrite->at - 1U] << 8;
}

static void put_word(Rewrite *rewrite, uint32_t value)
{
    if (rewrite->written + 2U > rewrite->size) {
        rewrite->failed = true;
        return;
    }
    rewrite->out[rewrite->written] = (uint8_t) value;
    rewrite->out[rewrite->written + 1U] = (uint8_t) (value >> 8);
    rewrite->written += 2U;
}

/* An ANSI string to its NUL, widened. */
static void copy_string(Rewrite *rewrite)
{
    while (!rewrite->failed) {
        if (rewrite->at >= rewrite->length) {
            rewrite->failed = true;
            return;
        }

        uint8_t byte = rewrite->in[rewrite->at++];

        put_word(rewrite, w16_ansi_unicode(byte));
        if (byte == 0) {
            return;
        }
    }
}

/* One level's items, to the one that carries MF_END. */
static void copy_items(Rewrite *rewrite, uint32_t depth)
{
    if (depth > POPUP_DEPTH_MAX) {
        rewrite->failed = true;
        return;
    }
    while (!rewrite->failed) {
        uint32_t flags = take_word(rewrite);

        put_word(rewrite, flags);
        if ((flags & MF_POPUP16) != 0) {
            copy_string(rewrite);
            copy_items(rewrite, depth + 1U);
        } else {
            put_word(rewrite, take_word(rewrite));
            copy_string(rewrite);
        }
        if ((flags & MF_END16) != 0) {
            return;
        }
    }
}

uint32_t w16_menu_template(const uint8_t *in, uint32_t length, uint8_t *out, uint32_t size)
{
    Rewrite rewrite = {in, length, 0, out, size, 0, false};

    put_word(&rewrite, take_word(&rewrite));

    /* The header's offset skips bytes before the first item; Win32's then starts at once. */
    uint32_t offset = take_word(&rewrite);

    put_word(&rewrite, 0);
    rewrite.at += offset;
    copy_items(&rewrite, 0);

    return rewrite.failed ? 0 : rewrite.written;
}
