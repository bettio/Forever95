/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NET_HEAP_H_
#define _NET_HEAP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The memory under NetBSD's kernel (ADR-697), which asks for pages and, for
 * its locks, for pieces of a few bytes. The heap takes chunks from the kernel
 * of ours as it needs them, up to a limit, and gives back those it has no use
 * for but one.
 */

#define NET_HEAP_PAGE_SIZE 0x1000U

/* A chunk's pages, its own first one among them, which says what the others are. */
#define NET_HEAP_CHUNK_PAGES 64U
#define NET_HEAP_CHUNK_SIZE (NET_HEAP_CHUNK_PAGES * NET_HEAP_PAGE_SIZE)

/*
 * How many pages are not given out as pages: the last ones are for small
 * pieces, the kernel's locks, for which it knows no way to do without.
 */
#define NET_HEAP_FOR_SMALL 4U

/* The boundary chunks start on, and so the greatest one a piece can be asked to. */
#define NET_HEAP_BOUNDARY 0x10000U

typedef struct
{
    /* Memory on a NET_HEAP_BOUNDARY, or NULL, and the same given back. */
    void *(*take)(uint32_t size);
    void (*give)(void *memory);
    /* Something was given back that never was the heap's; does not return. */
    void (*broken)(const void *memory);
} NetHeapHost;

/**
 * @brief Start with nothing taken
 *
 * @param limit The most the heap may hold at once, in bytes
 */
void net_heap_init(const NetHeapHost *host, uint32_t limit);

/**
 * @brief A piece of memory, whose bytes are whatever they were
 *
 * @param size How many bytes; one of half a page or more gets whole pages
 * @param alignment A power of two it starts on, 0 for none asked
 * @return The piece, or NULL past the limit or with no more to take
 */
void *net_heap_take(uint32_t size, uint32_t alignment);

/**
 * @brief Give a piece back, by the address net_heap_take() gave it with
 */
void net_heap_give(void *memory);

/**
 * @brief How many bytes the heap holds, used or not, and how many it may
 */
uint32_t net_heap_held(void);
uint32_t net_heap_limit(void);

/**
 * @brief How many bytes there are still to take, page by page
 *
 * That is up to the limit, but once the host has refused memory no more than
 * the heap holds, until net_heap_ask_again() finds that it has some again.
 */
uint32_t net_heap_left(void);
void net_heap_ask_again(void);

/**
 * @brief Whether so many bytes are in hand, page by page
 *
 * The host is asked for another chunk if they are not. What is still to take
 * may not be there when it is wanted, since others take from the host too.
 *
 * @param bytes No more than half a chunk
 */
bool net_heap_has(uint32_t bytes);

#ifdef __cplusplus
}
#endif

#endif /* _NET_HEAP_H_ */
