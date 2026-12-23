/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"
#include "random_pool.h"

#include <string.h>

/* RFC 8439, section 2.3.2: the block function's own example. */
static void test_block(void)
{
    static const uint8_t expected[64] = {
        0x10, 0xF1, 0xE7, 0xE4, 0xD1, 0x3B, 0x59, 0x15, 0x50, 0x0F, 0xDD, 0x1F, 0xA3,
        0x20, 0x71, 0xC4, 0xC7, 0xD1, 0xF4, 0xC7, 0x33, 0xC0, 0x68, 0x03, 0x04, 0x22,
        0xAA, 0x9A, 0xC3, 0xD4, 0x6C, 0x4E, 0xD2, 0x82, 0x64, 0x46, 0x07, 0x9F, 0xAA,
        0x09, 0x14, 0xC2, 0xD7, 0x05, 0xD9, 0x8B, 0x02, 0xA2, 0xB5, 0x12, 0x9C, 0xD1,
        0xDE, 0x16, 0x4E, 0xB9, 0xCB, 0xD0, 0x83, 0xE8, 0xA2, 0x50, 0x3C, 0x4E};
    /* The nonce 000000090000004a00000000 and the key 00 to 1f, as little-endian words. */
    static const uint32_t nonce[3] = {0x09000000, 0x4A000000, 0x00000000};
    uint32_t key[8];
    uint8_t out[64];

    for (uint32_t i = 0; i < 8; i++) {
        key[i] = 0x03020100U + i * 0x04040404U;
    }
    random_pool_block(key, 1, nonce, out);
    host_expect("the block of RFC 8439", memcmp(out, expected, sizeof(out)) == 0);
}

/* One sample more or less, in any of the words, and everything after it is another. */
static void test_samples_matter(void)
{
    uint8_t without[64];

    RandomPool plain = {0};
    random_pool_take(&plain, without, sizeof(without));

    for (uint32_t before = 0; before < 2 * RANDOM_POOL_WORDS; before++) {
        RandomPool pool = {0};
        uint8_t with[64];

        for (uint32_t i = 0; i < before; i++) {
            random_pool_note(&pool, 0);
        }
        random_pool_note(&pool, 1);
        random_pool_take(&pool, with, sizeof(with));
        host_expect("a sample changes what is taken", memcmp(with, without, sizeof(with)) != 0);
    }
}

/* A sample in a word that has one already does not take the older one's place. */
static void test_samples_add_up(void)
{
    RandomPool both = {0};
    RandomPool last = {0};
    uint8_t from_both[32];
    uint8_t from_last[32];

    random_pool_note(&both, 7);
    for (uint32_t i = 1; i < RANDOM_POOL_WORDS; i++) {
        random_pool_note(&both, 0);
    }
    for (uint32_t i = 0; i < RANDOM_POOL_WORDS; i++) {
        random_pool_note(&last, 0);
    }
    random_pool_note(&both, 1);
    random_pool_note(&last, 1);
    random_pool_take(&both, from_both, sizeof(from_both));
    random_pool_take(&last, from_last, sizeof(from_last));
    host_expect("the older sample still counts",
                memcmp(from_both, from_last, sizeof(from_both)) != 0);
}

/*
 * What was handed out is not made of anything the pool still holds: the key
 * it came from has given way to another, and the noise alone does not give it
 * again.
 */
static void test_taken_is_gone(void)
{
    RandomPool pool = {0};
    uint8_t first[96];
    uint8_t again[96];

    random_pool_note(&pool, 0x12345678);
    random_pool_take(&pool, first, sizeof(first));
    for (uint32_t i = 0; i + sizeof(pool.key) <= sizeof(first); i += sizeof(pool.key[0])) {
        host_expect("the key is none of what was taken",
                    memcmp(&first[i], pool.key, sizeof(pool.key)) != 0);
    }
    random_pool_take(&pool, again, sizeof(again));
    host_expect("the next is another", memcmp(first, again, sizeof(first)) != 0);
}

/* However it is cut, an odd length is written to its last byte and not past it. */
static void test_lengths(void)
{
    for (size_t size = 1; size < 100; size++) {
        RandomPool pool = {0};
        RandomPool whole = {0};
        uint8_t out[101];
        uint8_t expected[128];

        memset(out, 0xEE, sizeof(out));
        random_pool_note(&pool, 5);
        random_pool_note(&whole, 5);
        random_pool_take(&pool, out, size);
        random_pool_take(&whole, expected, sizeof(expected));
        host_expect("the bytes of a longer answer", memcmp(out, expected, size) == 0);
        host_expect("nothing past the end", out[size] == 0xEE);
    }
}

void test_random_pool(void)
{
    test_block();
    test_samples_matter();
    test_samples_add_up();
    test_taken_is_gone();
    test_lengths();
}
