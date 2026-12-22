/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A cabinet's MSZIP blocks: each is "CK", then a whole deflate stream (RFC
 * 1951) that makes the block's bytes. A block's matches may reach back into
 * the blocks before it in its folder, so the last 32 KiB made stay in a
 * window from one block to the next.
 */

#ifndef _CAB_INFLATE_H_
#define _CAB_INFLATE_H_

#include <stdbool.h>
#include <stdint.h>

#define CAB_INFLATE_WINDOW 32768U

typedef struct CabInflate
{
    uint8_t window[CAB_INFLATE_WINDOW];
    uint32_t window_at;
    uint32_t window_filled;
} CabInflate;

typedef enum
{
    CabInflateOk,
    CabInflateNoSignature,
    CabInflateShortInput,
    CabInflateBadBlock,
    CabInflateBadCode,
    CabInflateBadDistance,
    CabInflateWrongSize
} cab_inflate_result_t;

void cab_inflate_start(CabInflate *state);

/**
 * @brief Inflate one MSZIP block into exactly @p out_size bytes
 */
cab_inflate_result_t cab_inflate_block(CabInflate *state, const uint8_t *in, uint32_t in_size,
                                       uint8_t *out, uint32_t out_size);

/**
 * @brief Inflate a deflate stream with no MSZIP signature, a ZIP entry's,
 *        into exactly @p out_size bytes
 */
cab_inflate_result_t cab_inflate_raw(CabInflate *state, const uint8_t *in, uint32_t in_size,
                                     uint8_t *out, uint32_t out_size);

#endif
