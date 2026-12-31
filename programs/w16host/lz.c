/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_lz.h"

#include <stddef.h>

/* The header: eight bytes of a signature, the way it is packed, the letter, the length. */
#define SIGNATURE_BYTES 8U
#define WAY_AT 8U
#define LAST_AT 9U
#define SIZE_AT 10U
#define THE_WAY 'A'

#define WINDOW_MASK (W16_LZ_WINDOW - 1U)
#define FIRST_AT (W16_LZ_WINDOW - 16U)
#define SHORTEST_RUN 3U
/* The steps' bit above the last one. */
#define STEPS_END 0x100U

#define EXTENSION_LETTERS 3U

w16_lz_t w16_lz_header(const uint8_t *bytes, uint32_t count, W16LzHeader *header_out)
{
    static const uint8_t signature[SIGNATURE_BYTES] = {'S', 'Z', 'D', 'D', 0x88, 0xF0, 0x27, 0x33};

    for (uint32_t at = 0; at < SIGNATURE_BYTES; at++) {
        if (at >= count || bytes[at] != signature[at]) {
            return W16LzPlain;
        }
    }
    if (count < W16_LZ_HEADER || bytes[WAY_AT] != THE_WAY) {
        return W16LzOther;
    }
    header_out->last = (char) bytes[LAST_AT];
    header_out->size = (uint32_t) bytes[SIZE_AT] | (uint32_t) bytes[SIZE_AT + 1U] << 8 |
                       (uint32_t) bytes[SIZE_AT + 2U] << 16 | (uint32_t) bytes[SIZE_AT + 3U] << 24;

    return W16LzPacked;
}

void w16_lz_start(W16LzUnpack *unpack)
{
    for (uint32_t at = 0; at < W16_LZ_WINDOW; at++) {
        unpack->window[at] = ' ';
    }
    unpack->at = FIRST_AT;
    unpack->steps = 1;
    unpack->from = 0;
    unpack->left = 0;
}

/* The next step begun: a byte of its own in @p byte_out, or a run. False at the packed bytes' end.
 */
static bool step(W16LzUnpack *unpack, W16LzNext next, void *context, uint8_t *byte_out)
{
    uint8_t low = 0;
    uint8_t high = 0;
    bool single;

    if (unpack->steps == 1U) {
        if (!next(context, &low)) {
            return false;
        }
        unpack->steps = (uint16_t) (STEPS_END | low);
    }
    single = (unpack->steps & 1U) != 0;
    unpack->steps >>= 1;
    if (single) {
        return next(context, byte_out);
    }
    if (!next(context, &low) || !next(context, &high)) {
        return false;
    }
    unpack->from = (uint16_t) (low | (high & 0xF0U) << 4);
    unpack->left = (uint16_t) ((high & 0x0FU) + SHORTEST_RUN);

    return true;
}

uint32_t w16_lz_unpack(W16LzUnpack *unpack, W16LzNext next, void *context, uint8_t *out,
                       uint32_t count)
{
    for (uint32_t done = 0; done < count; done++) {
        uint8_t byte = 0;

        if (unpack->left == 0 && !step(unpack, next, context, &byte)) {
            return done;
        }
        if (unpack->left != 0) {
            byte = unpack->window[unpack->from];
            unpack->from = (uint16_t) ((unpack->from + 1U) & WINDOW_MASK);
            unpack->left--;
        }
        unpack->window[unpack->at] = byte;
        unpack->at = (uint16_t) ((unpack->at + 1U) & WINDOW_MASK);
        if (out != NULL) {
            out[done] = byte;
        }
    }

    return count;
}

/* @p name in @p out, its length answered and where its extension's dot is, the length for none. */
static bool copy_name(const char *name, char *out, uint32_t size, uint32_t *length_out,
                      uint32_t *dot_out)
{
    uint32_t length = 0;
    uint32_t dot = 0;
    bool dotted = false;

    for (; name[length] != '\0'; length++) {
        if (length + 1U >= size) {
            return false;
        }
        out[length] = name[length];
        if (name[length] == '.') {
            dot = length;
            dotted = true;
        } else if (name[length] == '\\' || name[length] == '/' || name[length] == ':') {
            dotted = false;
        }
    }
    out[length] = '\0';
    *length_out = length;
    *dot_out = dotted ? dot : length;

    return true;
}

bool w16_lz_name_before(const char *name, char last, char *out, uint32_t size)
{
    uint32_t length;
    uint32_t dot;

    if (!copy_name(name, out, size, &length, &dot)) {
        return false;
    }
    if (dot == length || out[length - 1U] != '_') {
        return true;
    }
    if (last != '\0') {
        out[length - 1U] = last >= 'a' && last <= 'z' ? (char) (last - 'a' + 'A') : last;
    } else {
        out[length - 1U - (dot + 2U == length ? 1U : 0U)] = '\0';
    }

    return true;
}

bool w16_lz_name_packed(const char *name, char *out, uint32_t size)
{
    uint32_t length;
    uint32_t dot;

    if (!copy_name(name, out, size, &length, &dot)) {
        return false;
    }
    if (length > dot + EXTENSION_LETTERS) {
        out[length - 1U] = '_';
        return true;
    }
    if (length + 3U > size) {
        return false;
    }
    if (dot == length) {
        out[length++] = '.';
    }
    out[length++] = '_';
    out[length] = '\0';

    return true;
}
