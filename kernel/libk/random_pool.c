/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "random_pool.h"

#include "libk.h"

#define BLOCK_SIZE 64U
#define KEY_SIZE (RANDOM_POOL_WORDS * sizeof(uint32_t))
#define DOUBLE_ROUNDS 10U

static uint32_t rotate_left(uint32_t value, uint32_t bits)
{
    return value << bits | value >> (32U - bits);
}

static void quarter_round(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d)
{
    *a += *b;
    *d = rotate_left(*d ^ *a, 16);
    *c += *d;
    *b = rotate_left(*b ^ *c, 12);
    *a += *b;
    *d = rotate_left(*d ^ *a, 8);
    *c += *d;
    *b = rotate_left(*b ^ *c, 7);
}

void random_pool_block(const uint32_t key[8], uint32_t counter, const uint32_t nonce[3],
                       uint8_t out[64])
{
    /* "expand 32-byte k" */
    uint32_t start[16] = {0x61707865, 0x3320646E, 0x79622D32, 0x6B206574};
    uint32_t words[16];

    memcpy(&start[4], key, KEY_SIZE);
    start[12] = counter;
    memcpy(&start[13], nonce, 3 * sizeof(nonce[0]));
    memcpy(words, start, sizeof(words));

    for (uint32_t round = 0; round < DOUBLE_ROUNDS; round++) {
        for (uint32_t i = 0; i < 4; i++) {
            quarter_round(&words[i], &words[4 + i], &words[8 + i], &words[12 + i]);
        }
        for (uint32_t i = 0; i < 4; i++) {
            quarter_round(&words[i], &words[4 + (i + 1) % 4], &words[8 + (i + 2) % 4],
                          &words[12 + (i + 3) % 4]);
        }
    }

    for (uint32_t i = 0; i < 16; i++) {
        uint32_t word = words[i] + start[i];

        for (uint32_t byte = 0; byte < 4; byte++) {
            out[4 * i + byte] = (uint8_t) (word >> (8 * byte));
        }
    }
}

void random_pool_note(RandomPool *pool, uint32_t sample)
{
    uint32_t *word = &pool->noise[pool->next];

    *word = rotate_left(*word, 11) + sample;
    pool->next = (pool->next + 1) % RANDOM_POOL_WORDS;
}

void random_pool_take(RandomPool *pool, uint8_t *out, size_t size)
{
    static const uint32_t nonce[3];
    uint8_t block[BLOCK_SIZE];

    for (uint32_t i = 0; i < RANDOM_POOL_WORDS; i++) {
        pool->key[i] ^= pool->noise[i];
    }

    for (uint32_t counter = 0; size != 0; counter++) {
        size_t part = size < BLOCK_SIZE - KEY_SIZE ? size : BLOCK_SIZE - KEY_SIZE;

        random_pool_block(pool->key, counter, nonce, block);
        memcpy(pool->key, block, KEY_SIZE);
        memcpy(out, &block[KEY_SIZE], part);
        out += part;
        size -= part;
    }
    memset(block, 0, sizeof(block));
}
