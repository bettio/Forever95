/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"
#include "net_heap.h"

#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define LIMIT (8U * NET_HEAP_CHUNK_SIZE)
#define PIECES 4096U

static uint32_t chunks_out;
static bool refusing;
static const void *broken_at;

static void *take_chunk(uint32_t size)
{
    void *chunk = refusing
                      ? NULL
                      : aligned_alloc(NET_HEAP_BOUNDARY, (size + NET_HEAP_BOUNDARY - 1U) /
                                                             NET_HEAP_BOUNDARY * NET_HEAP_BOUNDARY);

    if (chunk != NULL) {
        memset(chunk, 0xCC, size);
        chunks_out++;
    }

    return chunk;
}

static void give_chunk(void *chunk)
{
    chunks_out--;
    free(chunk);
}

/* The heap's own does not return; here it only says what it was told. */
static void broken(const void *memory)
{
    broken_at = memory;
}

static const NetHeapHost heap_test_host = {take_chunk, give_chunk, broken};

static void start(uint32_t limit)
{
    chunks_out = 0;
    refusing = false;
    broken_at = NULL;
    net_heap_init(&heap_test_host, limit);
}

/* Every size, each piece its own from its first byte to its last, on the boundary asked for. */
static void test_pieces(void)
{
    static uint8_t *pieces[PIECES];
    static uint32_t sizes[PIECES];
    uint32_t count = 0;
    uint32_t seed = 1;

    start(LIMIT);
    for (uint32_t i = 0; i < 300; i++) {
        uint32_t alignment = i % 3 == 0 ? 0 : 1U << (i % 13);

        seed = seed * 1103515245U + 12345U;
        sizes[count] = i % 10 == 9 ? 1U + seed % 30000U : 1U + seed % 1500U;
        pieces[count] = net_heap_take(sizes[count], alignment);
        host_expect("a piece", pieces[count] != NULL);
        host_expect("on its boundary",
                    alignment == 0 || (uintptr_t) pieces[count] % alignment == 0);
        memset(pieces[count], (int) (i & 0xFF), sizes[count]);
        count++;
        /* One in three goes back at once, so that places are used again. */
        if (i % 3 == 2) {
            uint32_t which = seed % count;

            net_heap_give(pieces[which]);
            pieces[which] = pieces[--count];
            sizes[which] = sizes[count];
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        bool whole = true;

        for (uint32_t at = 1; at < sizes[i]; at++) {
            whole = whole && pieces[i][at] == pieces[i][0];
        }
        host_expect("nobody else's bytes", whole);
        net_heap_give(pieces[i]);
    }
    host_expect("nothing broken", broken_at == NULL);
    host_expect_u32("one chunk kept", chunks_out, 1);
    host_expect_u32("which is what it holds", net_heap_held(), NET_HEAP_CHUNK_SIZE);
    /* However often one page more is wanted. */
    for (uint32_t i = 0; i < 3U; i++) {
        net_heap_give(net_heap_take(NET_HEAP_PAGE_SIZE, 0));
        host_expect_u32("and kept again", chunks_out, 1);
    }
}

/* Up to its limit, all of it, and after giving it back again; past it nothing. The last pages are
 * for small pieces. */
static void test_limit(void)
{
    static void *pages[LIMIT / NET_HEAP_PAGE_SIZE];
    static void *small[8U * NET_HEAP_FOR_SMALL];
    uint32_t count = 0;
    uint32_t pieces = 0;

    start(LIMIT + NET_HEAP_PAGE_SIZE);
    host_expect_u32("the limit", net_heap_limit(), LIMIT + NET_HEAP_PAGE_SIZE);
    while (count < LIMIT / NET_HEAP_PAGE_SIZE &&
           (pages[count] = net_heap_take(NET_HEAP_PAGE_SIZE, NET_HEAP_PAGE_SIZE)) != NULL) {
        count++;
    }
    host_expect_u32("every page but each chunk's first and the last", count,
                    8U * (NET_HEAP_CHUNK_PAGES - 1U) - NET_HEAP_FOR_SMALL);
    while (pieces < 8U * NET_HEAP_FOR_SMALL && (small[pieces] = net_heap_take(1024, 0)) != NULL) {
        pieces++;
    }
    host_expect_u32("small ones of those", pieces, 4U * NET_HEAP_FOR_SMALL);
    host_expect_u32("held", net_heap_held(), LIMIT);
    for (uint32_t i = 0; i < count; i++) {
        net_heap_give(pages[i]);
    }
    for (uint32_t i = 0; i < pieces; i++) {
        net_heap_give(small[i]);
    }
    host_expect_u32("one chunk kept", chunks_out, 1);
    host_expect("a large one now", net_heap_take(3U * NET_HEAP_CHUNK_SIZE, 0) != NULL);
    host_expect("none past any limit", net_heap_take(UINT32_MAX, 0) == NULL);
    host_expect("nor past this one", net_heap_take(LIMIT, 0) == NULL);
}

/* A run larger than a chunk has one of its own, which goes back with it. */
static void test_large(void)
{
    start(LIMIT);

    uint8_t *large = net_heap_take(2U * NET_HEAP_CHUNK_SIZE + 1U, NET_HEAP_BOUNDARY);

    host_expect("a large one", large != NULL && (uintptr_t) large % NET_HEAP_BOUNDARY == 0);
    memset(large, 0x11, 2U * NET_HEAP_CHUNK_SIZE + 1U);

    uint8_t *page = net_heap_take(NET_HEAP_PAGE_SIZE, 0);

    host_expect("a page is not of its chunk", page + NET_HEAP_PAGE_SIZE <= large ||
                                                  page >= large + 2U * NET_HEAP_CHUNK_SIZE + 1U);
    host_expect_u32("two chunks", chunks_out, 2);
    net_heap_give(large);
    host_expect_u32("one left", chunks_out, 1);
    host_expect("a boundary there is no way to", net_heap_take(1, 2U * NET_HEAP_BOUNDARY) == NULL);
}

/* With no more memory a piece is refused, and what there is goes on. */
static void test_refused(void)
{
    start(LIMIT);

    void *page = net_heap_take(NET_HEAP_PAGE_SIZE, 0);

    refusing = true;
    host_expect("one of the chunk's own", net_heap_take(NET_HEAP_PAGE_SIZE, 0) != NULL);
    host_expect("none that wants another", net_heap_take(NET_HEAP_CHUNK_SIZE, 0) == NULL);
    refusing = false;
    host_expect("then again", net_heap_take(NET_HEAP_CHUNK_SIZE, 0) != NULL);
    net_heap_give(page);
    host_expect("nothing broken", broken_at == NULL);
}

/* What is not the heap's, or not a piece's start, is told, and changes nothing. */
static void test_broken(void)
{
    uint8_t other[64];

    start(LIMIT);

    uint8_t *small = net_heap_take(100, 0);
    uint8_t *run = net_heap_take(3U * NET_HEAP_PAGE_SIZE, 0);

    net_heap_give(other);
    host_expect("another's", broken_at == other);
    net_heap_give(small + 1);
    host_expect("inside a small piece", broken_at == small + 1);
    net_heap_give(run + NET_HEAP_PAGE_SIZE);
    host_expect("inside a run", broken_at == run + NET_HEAP_PAGE_SIZE);
    broken_at = NULL;
    net_heap_give(run);
    net_heap_give(small);
    host_expect("both go back", broken_at == NULL);
    net_heap_give(run);
    host_expect("once", broken_at == run);
}

/* A page of small pieces goes back once the last of them has, in whatever order. */
static void test_small_pages(void)
{
    static void *small[1024];

    start(NET_HEAP_CHUNK_SIZE);
    for (uint32_t round = 0; round < 3; round++) {
        uint32_t count = 0;

        while (count < 1024 && (small[count] = net_heap_take(1024, 0)) != NULL) {
            count++;
        }
        host_expect_u32("four to a page", count, 4U * (NET_HEAP_CHUNK_PAGES - 1U));
        for (uint32_t i = 0; i < count; i++) {
            net_heap_give(small[(i * 11U + round) % count]);
        }

        uint32_t all = (NET_HEAP_CHUNK_PAGES - 1U - NET_HEAP_FOR_SMALL) * NET_HEAP_PAGE_SIZE;
        void *whole = net_heap_take(all, 0);

        host_expect("every page free again", whole != NULL);
        net_heap_give(whole);
        host_expect_u32("and known to be", net_heap_left(), all);
    }
    host_expect("nothing broken", broken_at == NULL);
}

/* What is left is what can be had: up to the limit, and with a host that has no more only what is
 * there. */
static void test_left(void)
{
    static void *pages[LIMIT / NET_HEAP_PAGE_SIZE];
    uint32_t chunk = (NET_HEAP_CHUNK_PAGES - 1U) * NET_HEAP_PAGE_SIZE;
    uint32_t last = NET_HEAP_FOR_SMALL * NET_HEAP_PAGE_SIZE;
    uint32_t count = 0;

    start(LIMIT);
    host_expect_u32("all of it", net_heap_left(), 8U * chunk - last);

    void *small = net_heap_take(24, 0);
    void *large = net_heap_take(2U * NET_HEAP_CHUNK_SIZE, 0);

    host_expect_u32("less a page and a large piece's chunks", net_heap_left(),
                    5U * chunk - NET_HEAP_PAGE_SIZE - last);
    refusing = true;
    while ((pages[count] = net_heap_take(NET_HEAP_PAGE_SIZE, 0)) != NULL) {
        count++;
    }
    host_expect_u32("the rest of the first chunk but the last ones", count,
                    NET_HEAP_CHUNK_PAGES - 2U - NET_HEAP_FOR_SMALL);
    host_expect_u32("then nothing", net_heap_left(), 0);
    net_heap_give(pages[--count]);
    host_expect_u32("but what comes back", net_heap_left(), NET_HEAP_PAGE_SIZE);
    net_heap_ask_again();
    host_expect_u32("refused again", net_heap_left(), NET_HEAP_PAGE_SIZE);
    refusing = false;
    host_expect_u32("not known yet", net_heap_left(), NET_HEAP_PAGE_SIZE);
    net_heap_ask_again();
    host_expect_u32("all of it again", net_heap_left(), 4U * chunk + NET_HEAP_PAGE_SIZE);
    host_expect_u32("with one chunk taken for it", chunks_out, 3);
    net_heap_ask_again();
    host_expect_u32("and no other", chunks_out, 3);

    while (count != 0) {
        net_heap_give(pages[--count]);
    }
    net_heap_give(large);
    net_heap_give(small);
    host_expect_u32("all of it at the end", net_heap_left(), 8U * chunk - last);
    host_expect("nothing broken", broken_at == NULL);
}

/* In hand is what nobody else can take meanwhile. */
static void test_in_hand(void)
{
    const uint32_t half = NET_HEAP_CHUNK_PAGES / 2U;
    const uint32_t rest = NET_HEAP_CHUNK_PAGES - 1U - half - NET_HEAP_FOR_SMALL;

    start(2U * NET_HEAP_CHUNK_SIZE);
    host_expect("a chunk for the first", net_heap_has(1) && chunks_out == 1);
    host_expect("which has that much", net_heap_has(half * NET_HEAP_PAGE_SIZE) && chunks_out == 1);

    void *taken = net_heap_take(half * NET_HEAP_PAGE_SIZE, 0);

    host_expect("and then the rest", net_heap_has(rest * NET_HEAP_PAGE_SIZE) && chunks_out == 1);
    refusing = true;
    host_expect("but no page more", !net_heap_has((rest + 1U) * NET_HEAP_PAGE_SIZE));
    host_expect_u32("which is known then", net_heap_left(), rest * NET_HEAP_PAGE_SIZE);
    refusing = false;
    host_expect("until the host has some",
                net_heap_has((rest + 1U) * NET_HEAP_PAGE_SIZE) && chunks_out == 2);

    void *other =
        net_heap_take((NET_HEAP_CHUNK_PAGES - 1U - NET_HEAP_FOR_SMALL) * NET_HEAP_PAGE_SIZE, 0);

    host_expect("nor any past the limit",
                other != NULL && !net_heap_has(half * NET_HEAP_PAGE_SIZE));
    net_heap_give(other);
    net_heap_give(taken);
    host_expect_u32("one chunk kept", chunks_out, 1);
    host_expect("nothing broken", broken_at == NULL);
}

/* What is asked for again and again goes where the heap is oldest, so that the rest empties. */
static void test_oldest_first(void)
{
    enum
    {
        Chunks = 4,
        Each = NET_HEAP_CHUNK_PAGES - 1
    };
    static void *pages[Chunks * Each];
    static void *again[Chunks];

    start(LIMIT);
    for (uint32_t i = 0; i < Chunks * Each; i++) {
        pages[i] = net_heap_take(NET_HEAP_PAGE_SIZE, NET_HEAP_PAGE_SIZE);
    }
    host_expect_u32("all in use, and one more for the last pages", chunks_out, Chunks + 1);
    /* A page in each stays; each then goes, another in its place, as a busy kernel's do. */
    for (uint32_t i = 0; i < Chunks * Each; i++) {
        if (i % Each != 0) {
            net_heap_give(pages[i]);
        }
    }
    for (uint32_t i = 0; i < Chunks; i++) {
        again[i] = net_heap_take(NET_HEAP_PAGE_SIZE, NET_HEAP_PAGE_SIZE);
        net_heap_give(pages[i * Each]);
    }
    host_expect_u32("the oldest and the one kept", chunks_out, 2);
    for (uint32_t i = 0; i < Chunks; i++) {
        net_heap_give(again[i]);
    }
    host_expect("nothing broken", broken_at == NULL);
}

void test_tcpip_heap(void)
{
    test_pieces();
    test_limit();
    test_large();
    test_refused();
    test_broken();
    test_small_pages();
    test_oldest_first();
    test_left();
    test_in_hand();
}
