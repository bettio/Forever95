/*
 * Copyright (C) 2003-2023 Stuart Caie
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Follows libmspack's qtmd.c and qtm.h (https://www.cabextract.org.uk/libmspack/),
 * changed for Forever95 in December 2026. The Quantum method was created by David
 * Stafford, adapted by Microsoft Corporation. libmspack's decompressor is based
 * on an implementation by Matthew Russotto, used with permission.
 */

#include "cab_quantum.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define LITERAL_MODEL_SIZE 64U
#define LENGTH_SLOTS 27U
#define SELECTORS 7U
#define MATCHES_3_MOST 24U
#define MATCHES_4_MOST 36U
#define POSITION_SLOTS 42U
#define SELECTOR_LITERALS 4U
#define SELECTOR_MATCH_3 4U
#define SELECTOR_MATCH_4 5U
/* A model's counts grow by this at each symbol, and are halved once its total passes the limit. */
#define MODEL_STEP 8U
#define MODEL_LIMIT 3800U
/* Halvings between two resorts of a model by its symbols' counts. */
#define MODEL_SHIFTS_FIRST 4U
#define MODEL_SHIFTS 50U
#define TRAILER 0xFFU

/* A match's distance: each position slot's base, and the extra bits after it. */
static const uint32_t position_base[POSITION_SLOTS] = {
    0,     1,      2,      3,      4,      6,      8,      12,      16,     24,    32,
    48,    64,     96,     128,    192,    256,    384,    512,     768,    1024,  1536,
    2048,  3072,   4096,   6144,   8192,   12288,  16384,  24576,   32768,  49152, 65536,
    98304, 131072, 196608, 262144, 393216, 524288, 786432, 1048576, 1572864};
static const uint8_t position_extra[POSITION_SLOTS] = {
    0, 0,  0,  0,  1,  1,  2,  2,  3,  3,  4,  4,  5,  5,  6,  6,  7,  7,  8,  8,  9,
    9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19};
/* A long match's length, past its first five bytes: each slot's base and extra bits. */
static const uint8_t length_base[LENGTH_SLOTS] = {0,  1,  2,  3,   4,   5,   6,   8,   10,
                                                  12, 14, 18, 22,  26,  30,  38,  46,  54,
                                                  62, 78, 94, 110, 126, 158, 190, 222, 254};
static const uint8_t length_extra[LENGTH_SLOTS] = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                                                   3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};

/*
 * Bits taken most significant first. Past the block's bytes comes one 0xFF,
 * the byte a frame's end looks for; past that, zeros and a mark.
 */
typedef struct
{
    const uint8_t *in;
    uint32_t size;
    uint32_t at;
    uint32_t buffer;
    uint32_t count;
    bool overrun;
} Input;

static uint32_t read_bits(Input *input, uint32_t need)
{
    if (need == 0) {
        return 0;
    }
    while (input->count < need) {
        uint32_t byte = 0;

        if (input->at < input->size) {
            byte = input->in[input->at];
        } else if (input->at == input->size) {
            byte = TRAILER;
        } else {
            input->overrun = true;
        }
        input->at++;
        input->buffer |= byte << (24U - input->count);
        input->count += 8;
    }

    uint32_t value = input->buffer >> (32U - need);

    input->buffer <<= need;
    input->count -= need;

    return value;
}

static void model_start(CabQuantumModel *model, uint32_t first, uint32_t entries)
{
    model->shifts_left = MODEL_SHIFTS_FIRST;
    model->entries = entries;
    for (uint32_t i = 0; i <= entries; i++) {
        model->symbols[i].symbol = (uint16_t) (first + i);
        model->symbols[i].cumulative = (uint16_t) (entries - i);
    }
}

/*
 * A model whose total passed the limit is halved, its order kept; every
 * MODEL_SHIFTS halvings it is instead turned into counts, halved, sorted by
 * count, most first, and made cumulative again. The sort must be this one:
 * symbols with equal counts keep the order the encoder gave them.
 */
static void model_update(CabQuantumModel *model)
{
    CabQuantumSymbol *symbols = model->symbols;

    if (--model->shifts_left != 0) {
        for (int32_t i = (int32_t) model->entries - 1; i >= 0; i--) {
            symbols[i].cumulative >>= 1;
            if (symbols[i].cumulative <= symbols[i + 1].cumulative) {
                symbols[i].cumulative = (uint16_t) (symbols[i + 1].cumulative + 1);
            }
        }
        return;
    }

    model->shifts_left = MODEL_SHIFTS;
    for (uint32_t i = 0; i < model->entries; i++) {
        symbols[i].cumulative = (uint16_t) (symbols[i].cumulative - symbols[i + 1].cumulative);
        symbols[i].cumulative = (uint16_t) ((symbols[i].cumulative + 1U) >> 1);
    }
    for (uint32_t i = 0; i + 1 < model->entries; i++) {
        for (uint32_t j = i + 1; j < model->entries; j++) {
            if (symbols[i].cumulative < symbols[j].cumulative) {
                CabQuantumSymbol moving = symbols[i];

                symbols[i] = symbols[j];
                symbols[j] = moving;
            }
        }
    }
    for (int32_t i = (int32_t) model->entries - 1; i >= 0; i--) {
        symbols[i].cumulative = (uint16_t) (symbols[i].cumulative + symbols[i + 1].cumulative);
    }
}

/*
 * One symbol through the arithmetic coder: its interval found in the
 * model's cumulative counts, the coder narrowed to it and renormalised a bit
 * at a time, then the model taught the symbol. The coder's registers are
 * sixteen bits wide.
 */
static uint32_t symbol_of(CabQuantum *state, Input *input, CabQuantumModel *model)
{
    CabQuantumSymbol *symbols = model->symbols;
    int32_t range = (int32_t) ((state->high - state->low) & 0xFFFFU) + 1;
    int32_t total = symbols[0].cumulative;
    int32_t target =
        ((((int32_t) state->code - (int32_t) state->low + 1) * total - 1) / range) & 0xFFFF;
    uint32_t i = 1;

    while (i < model->entries && symbols[i].cumulative > (uint32_t) target) {
        i++;
    }

    uint32_t symbol = symbols[i - 1].symbol;
    uint32_t span = (state->high - state->low) + 1U;

    state->high =
        (state->low + (symbols[i - 1].cumulative * span) / (uint32_t) total - 1U) & 0xFFFFU;
    state->low = (state->low + (symbols[i].cumulative * span) / (uint32_t) total) & 0xFFFFU;

    do {
        i--;
        symbols[i].cumulative = (uint16_t) (symbols[i].cumulative + MODEL_STEP);
    } while (i > 0);
    if (symbols[0].cumulative > MODEL_LIMIT) {
        model_update(model);
    }

    for (;;) {
        if ((state->low & 0x8000U) != (state->high & 0x8000U)) {
            if ((state->low & 0x4000U) == 0 || (state->high & 0x4000U) != 0) {
                break;
            }
            /* The interval straddles the middle: drop its second bit. */
            state->code ^= 0x4000U;
            state->low &= 0x3FFFU;
            state->high |= 0x4000U;
        }
        state->low = (state->low << 1) & 0xFFFFU;
        state->high = ((state->high << 1) | 1U) & 0xFFFFU;
        state->code = ((state->code << 1) | read_bits(input, 1)) & 0xFFFFU;
    }

    return symbol;
}

cab_quantum_result_t cab_quantum_start(CabQuantum *state, uint32_t window_bits, uint8_t *window,
                                       uint32_t window_size)
{
    uint32_t slots = window_bits * 2;

    if (window_bits < CAB_QUANTUM_WINDOW_BITS_LOWEST ||
        window_bits > CAB_QUANTUM_WINDOW_BITS_HIGHEST || window == NULL ||
        window_size < (1U << window_bits)) {
        return CabQuantumBadWindow;
    }
    state->window = window;
    state->window_size = 1U << window_bits;
    state->window_at = 0;
    state->frame_left = 0;
    state->frame_started = false;
    for (uint32_t i = 0; i < SELECTOR_LITERALS; i++) {
        model_start(&state->literals[i], i * LITERAL_MODEL_SIZE, LITERAL_MODEL_SIZE);
    }
    model_start(&state->matches_3, 0, slots < MATCHES_3_MOST ? slots : MATCHES_3_MOST);
    model_start(&state->matches_4, 0, slots < MATCHES_4_MOST ? slots : MATCHES_4_MOST);
    model_start(&state->matches_long, 0, slots);
    model_start(&state->lengths, 0, LENGTH_SLOTS);
    model_start(&state->selector, 0, SELECTORS);

    return CabQuantumOk;
}

static void put(CabQuantum *state, uint8_t *out, uint32_t *made, uint8_t byte)
{
    out[(*made)++] = byte;
    state->window[state->window_at] = byte;
    state->window_at = (state->window_at + 1U) & (state->window_size - 1U);
}

/* A frame ended: realign to a byte, and find the 0xFF after the block's padding. */
static cab_quantum_result_t frame_end(CabQuantum *state, Input *input)
{
    read_bits(input, input->count & 7U);
    while (read_bits(input, 8) != TRAILER) {
        if (input->overrun) {
            return CabQuantumNoTrailer;
        }
    }
    state->frame_started = false;

    return CabQuantumOk;
}

cab_quantum_result_t cab_quantum_block(CabQuantum *state, const uint8_t *in, uint32_t in_size,
                                       uint8_t *out, uint32_t out_size)
{
    Input input = {in, in_size, 0, 0, 0, false};
    uint32_t made = 0;

    while (made < out_size) {
        if (!state->frame_started) {
            state->high = 0xFFFFU;
            state->low = 0;
            state->code = read_bits(&input, 16);
            state->frame_left = CAB_QUANTUM_FRAME;
            state->frame_started = true;
        }

        uint32_t selector = symbol_of(state, &input, &state->selector);

        if (selector < SELECTOR_LITERALS) {
            put(state, out, &made, (uint8_t) symbol_of(state, &input, &state->literals[selector]));
            state->frame_left--;
        } else {
            uint32_t slot;
            uint32_t length;

            if (selector == SELECTOR_MATCH_3) {
                slot = symbol_of(state, &input, &state->matches_3);
                length = 3;
            } else if (selector == SELECTOR_MATCH_4) {
                slot = symbol_of(state, &input, &state->matches_4);
                length = 4;
            } else {
                uint32_t length_slot = symbol_of(state, &input, &state->lengths);

                length =
                    length_base[length_slot] + read_bits(&input, length_extra[length_slot]) + 5;
                slot = symbol_of(state, &input, &state->matches_long);
            }
            if (slot >= POSITION_SLOTS) {
                return CabQuantumBadMatch;
            }

            uint32_t distance = position_base[slot] + read_bits(&input, position_extra[slot]) + 1;

            if (length > state->frame_left || length > out_size - made ||
                distance > state->window_size) {
                return CabQuantumBadMatch;
            }
            for (uint32_t i = 0; i < length; i++) {
                put(state, out, &made,
                    state->window[(state->window_at - distance) & (state->window_size - 1U)]);
            }
            state->frame_left -= length;
        }
        if (input.overrun) {
            return CabQuantumShortInput;
        }
        if (state->frame_left == 0) {
            cab_quantum_result_t result = frame_end(state, &input);

            if (result != CabQuantumOk) {
                return result;
            }
        }
    }

    return CabQuantumOk;
}
