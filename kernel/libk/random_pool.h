/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RANDOM_POOL_H_
#define _RANDOM_POOL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/*
 * Random bytes out of moments nobody can foresee (ADR-694). Samples are
 * folded into a few words, cheaply, wherever one is to be had; each request
 * adds those words to a key, and the ChaCha20 block function (RFC 8439) makes
 * the bytes from it. The first half of every block is the next key, so what
 * was handed out before cannot be worked out from the pool as it is later.
 */

#define RANDOM_POOL_WORDS 8U

typedef struct
{
    uint32_t key[RANDOM_POOL_WORDS];
    uint32_t noise[RANDOM_POOL_WORDS];
    uint32_t next;
} RandomPool;

/**
 * @brief Fold one sample in
 *
 * A few instructions, for an interrupt's top half.
 */
void random_pool_note(RandomPool *pool, uint32_t sample);

/**
 * @brief Hand out bytes
 *
 * As good as the samples noted before the first of them was asked for.
 *
 * @param[out] out size bytes
 */
void random_pool_take(RandomPool *pool, uint8_t *out, size_t size);

/**
 * @brief ChaCha20's block function: 64 bytes from a key, a counter and a nonce
 */
void random_pool_block(const uint32_t key[8], uint32_t counter, const uint32_t nonce[3],
                       uint8_t out[64]);

#ifdef __cplusplus
}
#endif

#endif /* _RANDOM_POOL_H_ */
