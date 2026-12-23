/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "net_heap.h"

#include <stddef.h>
#include <string.h>
#include <stdbool.h>

/* Small pieces are powers of two, from 16 bytes to a quarter of a page. */
#define SMALLEST_SHIFT 4U
#define SMALL_CLASSES 7U
#define LARGEST_SMALL (1U << (SMALLEST_SHIFT + SMALL_CLASSES - 1U))

typedef enum
{
    PageFree,
    /* The first page of a run, and the ones behind it. */
    PageRun,
    PageRunRest,
    /* One divided into small pieces, all of one size. */
    PageSmall
} page_kind_t;

/* No piece starts there, since a page's pieces all start before its last bytes. */
#define NO_PIECE 0xFFFFU

/* What a page of a chunk is, kept in the chunk's first one. */
typedef struct Page
{
    /* The next page with free pieces of the same size. */
    struct Page *next;
    page_kind_t kind;
    /* A run's pages, or a divided page's class. */
    uint32_t value;
    /* A divided page's pieces in use, and the first free one's offset; each free one has the
     * next's. */
    uint16_t used;
    uint16_t free;
} Page;

typedef struct Chunk
{
    struct Chunk *next;
    uint32_t pages;
    uint32_t free;
    Page page[];
} Chunk;

_Static_assert(NET_HEAP_CHUNK_PAGES / 2U + NET_HEAP_FOR_SMALL < NET_HEAP_CHUNK_PAGES - 1U,
               "a spare chunk has more than is ever asked to be in hand");
_Static_assert(offsetof(Chunk, page) + NET_HEAP_CHUNK_PAGES * sizeof(Page) <= NET_HEAP_PAGE_SIZE,
               "what a chunk says of its pages fits its first one");

static const NetHeapHost *host;
static uint32_t limit;
static uint32_t held;
static Chunk *chunks;
/* A chunk nothing is used of, kept so that one page more or less does not take and give it for
 * ever. */
static Chunk *spare;
static Page *with_room[SMALL_CLASSES];
/* The free pages of the chunks there are, and whether the host had no more for another. */
static uint32_t free_pages;
static bool refused;

void net_heap_init(const NetHeapHost *with, uint32_t most)
{
    host = with;
    limit = most;
    held = 0;
    chunks = NULL;
    spare = NULL;
    memset(with_room, 0, sizeof(with_room));
    free_pages = 0;
    refused = false;
}

static Chunk *chunk_of(Page *page)
{
    return (Chunk *) ((uintptr_t) page & ~(uintptr_t) (NET_HEAP_PAGE_SIZE - 1U));
}

static uint8_t *address_of(Page *page)
{
    Chunk *chunk = chunk_of(page);

    return (uint8_t *) chunk + (uint32_t) (page - chunk->page) * NET_HEAP_PAGE_SIZE;
}

/*
 * A chunk larger than the others is for one run alone, whose pages it can say
 * nothing of but the first's: there is no room for more.
 */
static uint32_t described(const Chunk *chunk)
{
    return chunk->pages < NET_HEAP_CHUNK_PAGES ? chunk->pages : NET_HEAP_CHUNK_PAGES;
}

static Chunk *take_chunk(uint32_t pages)
{
    uint32_t size = pages * NET_HEAP_PAGE_SIZE;

    if (pages > limit / NET_HEAP_PAGE_SIZE || size > limit - held) {
        return NULL;
    }

    Chunk *chunk = host->take(size);

    refused = chunk == NULL;
    if (refused) {
        return NULL;
    }
    memset(chunk, 0, NET_HEAP_PAGE_SIZE);
    chunk->pages = pages;
    chunk->free = pages - 1U;
    free_pages += chunk->free;
    chunk->page[0].kind = PageRunRest;
    chunk->next = NULL;

    /* Behind the others, which are asked first: so the last ones made are the first to be free. */
    Chunk **place = &chunks;

    while (*place != NULL) {
        place = &(*place)->next;
    }
    *place = chunk;
    held += size;

    return chunk;
}

static void give_chunk(Chunk *chunk)
{
    Chunk **place = &chunks;

    while (*place != chunk) {
        place = &(*place)->next;
    }
    *place = chunk->next;
    held -= chunk->pages * NET_HEAP_PAGE_SIZE;
    free_pages -= chunk->free;
    host->give(chunk);
}

/* A run in a chunk, the lowest that fits, or NULL. */
static Page *run_in(Chunk *chunk, uint32_t pages, uint32_t step)
{
    if (chunk->free < pages || chunk->pages > NET_HEAP_CHUNK_PAGES) {
        return NULL;
    }

    for (uint32_t first = step; first + pages <= chunk->pages; first += step) {
        uint32_t clear = 0;

        while (clear < pages && chunk->page[first + clear].kind == PageFree) {
            clear++;
        }
        if (clear == pages) {
            return &chunk->page[first];
        }
    }

    return NULL;
}

static Page *take_run(uint32_t pages, uint32_t alignment)
{
    uint32_t step = alignment > NET_HEAP_PAGE_SIZE ? alignment / NET_HEAP_PAGE_SIZE : 1U;
    Page *run = NULL;

    if (alignment > NET_HEAP_BOUNDARY) {
        return NULL;
    }

    for (Chunk *chunk = chunks; chunk != NULL && run == NULL; chunk = chunk->next) {
        run = run_in(chunk, pages, step);
    }
    if (run == NULL) {
        bool own = step + pages > NET_HEAP_CHUNK_PAGES;
        Chunk *chunk = take_chunk(own ? step + pages : NET_HEAP_CHUNK_PAGES);

        if (chunk == NULL) {
            return NULL;
        }
        run = &chunk->page[step];
    }

    Chunk *chunk = chunk_of(run);
    uint32_t first = (uint32_t) (run - chunk->page);

    if (chunk == spare) {
        spare = NULL;
    }
    chunk->free -= pages;
    free_pages -= pages;
    run->kind = PageRun;
    run->value = pages;
    for (uint32_t i = first + 1U; i < first + pages && i < described(chunk); i++) {
        chunk->page[i].kind = PageRunRest;
    }

    return run;
}

/* A chunk nothing is used of. */
static void keep_or_give(Chunk *chunk)
{
    if (chunk->pages == NET_HEAP_CHUNK_PAGES && spare == NULL) {
        spare = chunk;
    } else {
        give_chunk(chunk);
    }
}

/* For when so few pages are free that no spare chunk can be among them. */
static bool another_chunk(void)
{
    spare = take_chunk(NET_HEAP_CHUNK_PAGES);

    return spare != NULL;
}

static void give_run(Page *run)
{
    Chunk *chunk = chunk_of(run);
    uint32_t first = (uint32_t) (run - chunk->page);
    uint32_t pages = run->value;

    for (uint32_t i = first; i < first + pages && i < described(chunk); i++) {
        chunk->page[i].kind = PageFree;
    }
    chunk->free += pages;
    free_pages += pages;
    if (chunk->free == chunk->pages - 1U) {
        keep_or_give(chunk);
    }
}

static uint32_t class_for(uint32_t size)
{
    uint32_t class = 0;

    while ((1U << (SMALLEST_SHIFT + class)) < size) {
        class++;
    }

    return class;
}

/* A page divided into pieces of a class, each with the offset of the next. */
static Page *divide(uint32_t class)
{
    Page *page = take_run(1, 0);

    if (page == NULL) {
        return NULL;
    }

    uint8_t *bytes = address_of(page);
    uint32_t size = 1U << (SMALLEST_SHIFT + class);

    for (uint32_t offset = 0; offset < NET_HEAP_PAGE_SIZE; offset += size) {
        uint16_t next = offset + size < NET_HEAP_PAGE_SIZE ? (uint16_t) (offset + size) : NO_PIECE;

        memcpy(&bytes[offset], &next, sizeof(next));
    }
    page->kind = PageSmall;
    page->value = class;
    page->used = 0;
    page->free = 0;
    page->next = with_room[class];
    with_room[class] = page;

    return page;
}

static void *take_small(uint32_t class)
{
    Page *page = with_room[class] != NULL ? with_room[class] : divide(class);

    if (page == NULL) {
        return NULL;
    }

    uint8_t *piece = address_of(page) + page->free;

    memcpy(&page->free, piece, sizeof(page->free));
    page->used++;
    if (page->free == NO_PIECE) {
        with_room[class] = page->next;
    }

    return piece;
}

static void give_small(Page *page, uint8_t *piece)
{
    uint32_t class = page->value;
    uint16_t offset = (uint16_t) (piece - address_of(page));

    if (page->free == NO_PIECE) {
        page->next = with_room[class];
        with_room[class] = page;
    }
    memcpy(piece, &page->free, sizeof(page->free));
    page->free = offset;
    page->used--;
    if (page->used != 0) {
        return;
    }

    Page **place = &with_room[class];

    while (*place != page) {
        place = &(*place)->next;
    }
    *place = page->next;
    page->kind = PageRun;
    page->value = 1;
    give_run(page);
}

void *net_heap_take(uint32_t size, uint32_t alignment)
{
    if (size <= LARGEST_SMALL && alignment <= LARGEST_SMALL) {
        return take_small(class_for(size > alignment ? size : alignment));
    }
    if (size > UINT32_MAX - NET_HEAP_PAGE_SIZE) {
        return NULL;
    }

    Page *run = take_run((size + NET_HEAP_PAGE_SIZE - 1U) / NET_HEAP_PAGE_SIZE, alignment);

    if (run != NULL && free_pages < NET_HEAP_FOR_SMALL && !another_chunk()) {
        give_run(run);
        return NULL;
    }

    return run != NULL ? address_of(run) : NULL;
}

void net_heap_give(void *memory)
{
    uintptr_t address = (uintptr_t) memory;

    for (Chunk *chunk = chunks; chunk != NULL; chunk = chunk->next) {
        uintptr_t offset = address - (uintptr_t) chunk;
        uint32_t index = (uint32_t) (offset / NET_HEAP_PAGE_SIZE);

        if (address < (uintptr_t) chunk || index >= described(chunk)) {
            continue;
        }

        Page *page = &chunk->page[index];
        uint32_t into = (uint32_t) (offset % NET_HEAP_PAGE_SIZE);

        if (page->kind == PageRun && into == 0) {
            give_run(page);
            return;
        }
        if (page->kind == PageSmall && into % (1U << (SMALLEST_SHIFT + page->value)) == 0) {
            give_small(page, memory);
            return;
        }
        break;
    }

    host->broken(memory);
}

uint32_t net_heap_held(void)
{
    return held;
}

uint32_t net_heap_limit(void)
{
    return limit;
}

uint32_t net_heap_left(void)
{
    uint32_t more = refused ? 0 : (limit - held) / NET_HEAP_CHUNK_SIZE;
    uint32_t pages = free_pages + more * (NET_HEAP_CHUNK_PAGES - 1U);

    return pages > NET_HEAP_FOR_SMALL ? (pages - NET_HEAP_FOR_SMALL) * NET_HEAP_PAGE_SIZE : 0;
}

bool net_heap_has(uint32_t bytes)
{
    return free_pages * NET_HEAP_PAGE_SIZE >= bytes + NET_HEAP_FOR_SMALL * NET_HEAP_PAGE_SIZE ||
           another_chunk();
}

void net_heap_ask_again(void)
{
    if (!refused) {
        return;
    }

    Chunk *chunk = take_chunk(NET_HEAP_CHUNK_PAGES);

    if (chunk != NULL) {
        keep_or_give(chunk);
    }
}
