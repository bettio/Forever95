/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_template.h"

#include <stddef.h>
#include <stdbool.h>

#define DS_SETFONT16 0x40U
#define SS_ICON16 0x03U
#define SS_TYPE_MASK16 0x1FU
#define STATIC_CLASS16 0x82U
#define CLASS_BYTE16 0x80U
#define ORDINAL16 0xFFU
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

static uint32_t take_byte(Rewrite *rewrite)
{
    if (rewrite->at >= rewrite->length) {
        rewrite->failed = true;
        return 0;
    }

    return rewrite->in[rewrite->at++];
}

static void put_long(Rewrite *rewrite, uint32_t value)
{
    put_word(rewrite, value & 0xFFFFU);
    put_word(rewrite, value >> 16);
}

static void align_long(Rewrite *rewrite)
{
    while (!rewrite->failed && (rewrite->written & 3U) != 0) {
        if (rewrite->written >= rewrite->size) {
            rewrite->failed = true;
            return;
        }
        rewrite->out[rewrite->written++] = 0;
    }
}

/* A header's class: 0 for none, 0xFF and a number, or a name. */
static void copy_name_or_number(Rewrite *rewrite)
{
    uint32_t first = rewrite->at < rewrite->length ? rewrite->in[rewrite->at] : 0;

    if (first == 0) {
        rewrite->at++;
        put_word(rewrite, 0);
    } else if (first == ORDINAL16) {
        rewrite->at++;
        put_word(rewrite, 0xFFFFU);
        put_word(rewrite, take_word(rewrite));
    } else {
        copy_string(rewrite);
    }
}

/* A header's menu, told in @p found; Win32's has none in its place. */
static void take_menu(Rewrite *rewrite, W16DialogFound *found)
{
    uint32_t first = take_byte(rewrite);

    put_word(rewrite, 0);
    found->menu_name = NULL;
    found->menu_number = first == ORDINAL16 ? (uint16_t) take_word(rewrite) : 0;
    if (first == 0 || first == ORDINAL16 || rewrite->failed) {
        return;
    }
    found->menu_name = (const char *) &rewrite->in[rewrite->at - 1U];
    while (take_byte(rewrite) != 0) {
    }
}

static void copy_item(Rewrite *rewrite, W16DialogFound *found)
{
    uint32_t x = take_word(rewrite);
    uint32_t y = take_word(rewrite);
    uint32_t cx = take_word(rewrite);
    uint32_t cy = take_word(rewrite);
    uint32_t id = take_word(rewrite);
    uint32_t style = take_word(rewrite);
    uint32_t class_byte;

    style |= take_word(rewrite) << 16;
    align_long(rewrite);
    put_long(rewrite, style);
    put_long(rewrite, 0);
    put_word(rewrite, x);
    put_word(rewrite, y);
    put_word(rewrite, cx);
    put_word(rewrite, cy);
    put_word(rewrite, id);
    class_byte = rewrite->at < rewrite->length ? rewrite->in[rewrite->at] : 0;
    if ((class_byte & CLASS_BYTE16) != 0) {
        rewrite->at++;
        put_word(rewrite, 0xFFFFU);
        put_word(rewrite, class_byte);
    } else {
        copy_string(rewrite);
    }
    if (rewrite->at < rewrite->length && rewrite->in[rewrite->at] == ORDINAL16) {
        uint32_t number;

        rewrite->at++;
        number = take_word(rewrite);
        put_word(rewrite, 0xFFFFU);
        put_word(rewrite, number);
        if (class_byte == STATIC_CLASS16 && (style & SS_TYPE_MASK16) == SS_ICON16 &&
            found->icon_count < W16_DIALOG_ICONS) {
            found->icons[found->icon_count].item = (uint16_t) id;
            found->icons[found->icon_count].icon = (uint16_t) number;
            found->icon_count++;
        }
    } else {
        copy_string(rewrite);
    }

    uint32_t extra = take_byte(rewrite);

    put_word(rewrite, extra);
    for (uint32_t at = 0; at < extra; at++) {
        if (rewrite->written >= rewrite->size) {
            rewrite->failed = true;
            return;
        }
        rewrite->out[rewrite->written++] = (uint8_t) take_byte(rewrite);
    }
}

uint32_t w16_dialog_template(const uint8_t *in, uint32_t length, uint8_t *out, uint32_t size,
                             W16DialogFound *found)
{
    Rewrite rewrite = {in, length, 0, out, size, 0, false};
    uint32_t style = take_word(&rewrite);
    uint32_t count;

    found->icon_count = 0;
    style |= take_word(&rewrite) << 16;
    count = take_byte(&rewrite);
    put_long(&rewrite, style);
    put_long(&rewrite, 0);
    put_word(&rewrite, count);
    for (uint32_t side = 0; side < 4U; side++) {
        put_word(&rewrite, take_word(&rewrite));
    }
    take_menu(&rewrite, found);
    copy_name_or_number(&rewrite);
    copy_string(&rewrite);
    if ((style & DS_SETFONT16) != 0) {
        put_word(&rewrite, take_word(&rewrite));
        copy_string(&rewrite);
    }
    for (uint32_t item = 0; item < count && !rewrite.failed; item++) {
        copy_item(&rewrite, found);
    }

    return rewrite.failed ? 0 : rewrite.written;
}
