/*
 * Copyright (C) 2002-2013 Mark Adler, all rights reserved
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Zlib
 *
 * This is an altered version of puff.c 2.3, from zlib's contrib/puff, and not
 * the original software. It was changed for Forever95 in December 2026. Its
 * notice:
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the author be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 * Mark Adler    madler@alumni.caltech.edu
 */

#include "cab_inflate.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define MAX_BITS 15
#define LITERALS 288
#define DISTANCES 30
#define CODE_LENGTH_CODES 19
#define END_OF_BLOCK 256
#define FIRST_LENGTH 257
#define LENGTHS 29
#define WINDOW_MASK (CAB_INFLATE_WINDOW - 1U)

#define BLOCK_STORED 0
#define BLOCK_FIXED 1
#define BLOCK_DYNAMIC 2

/* RFC 1951 3.2.5: each length's and distance's base, and its extra bits. */
static const uint16_t length_base[LENGTHS] = {3,  4,  5,  6,   7,   8,   9,   10,  11, 13,
                                              15, 17, 19, 23,  27,  31,  35,  43,  51, 59,
                                              67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t length_extra[LENGTHS] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                              2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t distance_base[DISTANCES] = {
    1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t distance_extra[DISTANCES] = {0, 0, 0,  0,  1,  1,  2,  2,  3,  3,
                                                  4, 4, 5,  5,  6,  6,  7,  7,  8,  8,
                                                  9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
/* The order a dynamic block lists the code length code's lengths in (RFC 1951 3.2.7). */
static const uint8_t code_length_order[CODE_LENGTH_CODES] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                                             11, 4,  12, 3, 13, 2, 14, 1, 15};

/* Bits taken least significant first, as deflate packs them; past the end, zeros and a mark. */
typedef struct
{
    const uint8_t *in;
    uint32_t size;
    uint32_t at;
    uint32_t buffer;
    uint32_t count;
    bool overrun;
} Bits;

/* A canonical code by how many codes each length has, and its symbols in code order. */
typedef struct
{
    uint16_t count[MAX_BITS + 1];
    uint16_t symbol[LITERALS];
} Huffman;

typedef struct
{
    CabInflate *state;
    uint8_t *out;
    uint32_t size;
    uint32_t at;
} Output;

static uint32_t bits(Bits *b, uint32_t need)
{
    while (b->count < need) {
        uint32_t byte = 0;

        if (b->at < b->size) {
            byte = b->in[b->at++];
        } else {
            b->overrun = true;
        }
        b->buffer |= byte << b->count;
        b->count += 8;
    }

    uint32_t value = b->buffer & ((1U << need) - 1U);

    b->buffer >>= need;
    b->count -= need;

    return value;
}

/* An over-subscribed code is refused; an incomplete one is kept, as one distance code can be. */
static bool build(Huffman *code, const uint8_t *lengths, uint32_t count)
{
    uint16_t offsets[MAX_BITS + 1];
    int32_t left = 1;

    for (uint32_t length = 0; length <= MAX_BITS; length++) {
        code->count[length] = 0;
    }
    for (uint32_t i = 0; i < count; i++) {
        code->count[lengths[i]]++;
    }
    for (uint32_t length = 1; length <= MAX_BITS; length++) {
        left = left * 2 - code->count[length];
        if (left < 0) {
            return false;
        }
    }
    offsets[1] = 0;
    for (uint32_t length = 1; length < MAX_BITS; length++) {
        offsets[length + 1] = (uint16_t) (offsets[length] + code->count[length]);
    }
    for (uint32_t i = 0; i < count; i++) {
        if (lengths[i] != 0) {
            code->symbol[offsets[lengths[i]]++] = (uint16_t) i;
        }
    }

    return true;
}

/* A code's bits come most significant first, one at a time, within the stream's order. */
static int32_t decode(Bits *b, const Huffman *code)
{
    int32_t value = 0;
    int32_t first = 0;
    int32_t index = 0;

    for (uint32_t length = 1; length <= MAX_BITS; length++) {
        int32_t count = code->count[length];

        value |= (int32_t) bits(b, 1);
        if (value - count < first) {
            return code->symbol[index + (value - first)];
        }
        index += count;
        first = (first + count) * 2;
        value *= 2;
    }

    return -1;
}

static bool put(Output *out, uint8_t byte)
{
    CabInflate *state = out->state;

    if (out->at == out->size) {
        return false;
    }
    out->out[out->at++] = byte;
    state->window[state->window_at] = byte;
    state->window_at = (state->window_at + 1U) & WINDOW_MASK;
    if (state->window_filled < CAB_INFLATE_WINDOW) {
        state->window_filled++;
    }

    return true;
}

static cab_inflate_result_t stored(Bits *b, Output *out)
{
    /* The rest of the byte under way is dropped: the block starts on the next. */
    b->buffer = 0;
    b->count = 0;
    if (b->at + 4 > b->size) {
        return CabInflateShortInput;
    }

    uint32_t length = (uint32_t) b->in[b->at] | ((uint32_t) b->in[b->at + 1] << 8);
    uint32_t check = (uint32_t) b->in[b->at + 2] | ((uint32_t) b->in[b->at + 3] << 8);

    b->at += 4;
    if (length != (~check & 0xFFFFU)) {
        return CabInflateBadBlock;
    }
    if (b->at + length > b->size) {
        return CabInflateShortInput;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (!put(out, b->in[b->at++])) {
            return CabInflateWrongSize;
        }
    }

    return CabInflateOk;
}

static cab_inflate_result_t codes(Bits *b, Output *out, const Huffman *literals,
                                  const Huffman *distances)
{
    CabInflate *state = out->state;

    for (;;) {
        int32_t symbol = decode(b, literals);

        if (symbol < 0 || b->overrun) {
            return b->overrun ? CabInflateShortInput : CabInflateBadCode;
        }
        if (symbol < END_OF_BLOCK) {
            if (!put(out, (uint8_t) symbol)) {
                return CabInflateWrongSize;
            }
            continue;
        }
        if (symbol == END_OF_BLOCK) {
            return CabInflateOk;
        }
        symbol -= FIRST_LENGTH;
        if (symbol >= LENGTHS) {
            return CabInflateBadCode;
        }

        uint32_t length = length_base[symbol] + bits(b, length_extra[symbol]);
        int32_t where = decode(b, distances);

        if (where < 0 || where >= DISTANCES) {
            return CabInflateBadCode;
        }

        uint32_t distance = distance_base[where] + bits(b, distance_extra[where]);

        if (distance > state->window_filled) {
            return CabInflateBadDistance;
        }
        for (uint32_t i = 0; i < length; i++) {
            if (!put(out, state->window[(state->window_at - distance) & WINDOW_MASK])) {
                return CabInflateWrongSize;
            }
        }
    }
}

static void fixed_codes(Huffman *literals, Huffman *distances)
{
    uint8_t lengths[LITERALS];
    uint32_t i = 0;

    for (; i < 144; i++) {
        lengths[i] = 8;
    }
    for (; i < 256; i++) {
        lengths[i] = 9;
    }
    for (; i < 280; i++) {
        lengths[i] = 7;
    }
    for (; i < LITERALS; i++) {
        lengths[i] = 8;
    }
    (void) build(literals, lengths, LITERALS);
    for (i = 0; i < DISTANCES; i++) {
        lengths[i] = 5;
    }
    (void) build(distances, lengths, DISTANCES);
}

static cab_inflate_result_t dynamic_codes(Bits *b, Huffman *literals, Huffman *distances)
{
    uint8_t lengths[LITERALS + DISTANCES];
    Huffman length_code;
    uint32_t literal_count = bits(b, 5) + 257;
    uint32_t distance_count = bits(b, 5) + 1;
    uint32_t code_count = bits(b, 4) + 4;
    uint32_t i;

    if (literal_count > 286 || distance_count > DISTANCES) {
        return CabInflateBadBlock;
    }
    for (i = 0; i < CODE_LENGTH_CODES; i++) {
        lengths[code_length_order[i]] = i < code_count ? (uint8_t) bits(b, 3) : 0;
    }
    if (!build(&length_code, lengths, CODE_LENGTH_CODES)) {
        return CabInflateBadBlock;
    }

    i = 0;
    while (i < literal_count + distance_count) {
        int32_t symbol = decode(b, &length_code);
        uint32_t repeat;
        uint8_t length = 0;

        if (symbol < 0 || b->overrun) {
            return b->overrun ? CabInflateShortInput : CabInflateBadCode;
        }
        if (symbol < 16) {
            lengths[i++] = (uint8_t) symbol;
            continue;
        }
        if (symbol == 16) {
            if (i == 0) {
                return CabInflateBadBlock;
            }
            length = lengths[i - 1];
            repeat = 3 + bits(b, 2);
        } else if (symbol == 17) {
            repeat = 3 + bits(b, 3);
        } else {
            repeat = 11 + bits(b, 7);
        }
        if (i + repeat > literal_count + distance_count) {
            return CabInflateBadBlock;
        }
        while (repeat-- != 0) {
            lengths[i++] = length;
        }
    }
    if (lengths[END_OF_BLOCK] == 0 || !build(literals, lengths, literal_count) ||
        !build(distances, lengths + literal_count, distance_count)) {
        return CabInflateBadBlock;
    }

    return CabInflateOk;
}

void cab_inflate_start(CabInflate *state)
{
    state->window_at = 0;
    state->window_filled = 0;
}

/* A deflate stream from byte @p first of @p in, into exactly @p out_size bytes. */
static cab_inflate_result_t inflate_stream(CabInflate *state, const uint8_t *in, uint32_t in_size,
                                           uint32_t first, uint8_t *out, uint32_t out_size)
{
    Bits b = {in, in_size, first, 0, 0, false};
    Output output = {state, out, out_size, 0};
    uint32_t last = 0;

    while (last == 0) {
        Huffman literals;
        Huffman distances;
        cab_inflate_result_t result = CabInflateOk;

        last = bits(&b, 1);
        switch (bits(&b, 2)) {
        case BLOCK_STORED:
            result = stored(&b, &output);
            break;
        case BLOCK_FIXED:
            fixed_codes(&literals, &distances);
            result = codes(&b, &output, &literals, &distances);
            break;
        case BLOCK_DYNAMIC:
            result = dynamic_codes(&b, &literals, &distances);
            if (result == CabInflateOk) {
                result = codes(&b, &output, &literals, &distances);
            }
            break;
        default:
            result = CabInflateBadBlock;
            break;
        }
        if (result != CabInflateOk) {
            return result;
        }
        if (b.overrun) {
            return CabInflateShortInput;
        }
    }

    return output.at == out_size ? CabInflateOk : CabInflateWrongSize;
}

cab_inflate_result_t cab_inflate_block(CabInflate *state, const uint8_t *in, uint32_t in_size,
                                       uint8_t *out, uint32_t out_size)
{
    if (in_size < 2 || in[0] != 'C' || in[1] != 'K') {
        return CabInflateNoSignature;
    }

    return inflate_stream(state, in, in_size, 2, out, out_size);
}

cab_inflate_result_t cab_inflate_raw(CabInflate *state, const uint8_t *in, uint32_t in_size,
                                     uint8_t *out, uint32_t out_size)
{
    return inflate_stream(state, in, in_size, 0, out, out_size);
}
