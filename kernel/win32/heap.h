/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HEAP_H_
#define _HEAP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A Win32 heap whose blocks live in a program's memory (ADR-099). Each block
 * is a 4-byte header followed by its body, as Windows 95 lays them out: the
 * header's top four bits say whether the block is in use and the rest is its
 * whole length. Bodies are rounded up to 4 bytes and are never under 12.
 *
 * The program can write over any header, so every header is checked before it
 * is believed, and a walk only ever moves forward by a checked length, within
 * the segment. A header that fails the check is reported, never followed. The
 * heap itself never touches the memory: it goes through HeapMemory, which the
 * kernel backs with checked copies into the program's space and the host test
 * with a plain buffer.
 *
 * The heap keeps only what it must trust, where its segments are and how far
 * each is used and committed, outside the program's reach. That is a few
 * words per segment, however many blocks there are.
 */

/* In use: the header's top bits; the rest of the word is the block's length. */
#define HEAP_TAG_USED 0xA0000000U
#define HEAP_TAG_FREE 0xF0000000U
#define HEAP_TAG_MASK 0xF0000000U
#define HEAP_LENGTH_MASK 0x0FFFFFFFU

#define HEAP_HEADER_SIZE 4U
#define HEAP_MIN_BODY 12U
#define HEAP_MIN_BLOCK (HEAP_HEADER_SIZE + HEAP_MIN_BODY)

/* Where a segment's first header goes, past a word or two left unused. */
#define HEAP_FIRST_BLOCK_OFFSET 8U

/* A heap that outgrows its first reservation takes up to this many in all. */
#define HEAP_SEGMENTS 8U

/* The smallest reservation a segment after the first gets. */
#define HEAP_GROWTH (1024U * 1024U)

#define HEAP_PAGE_SIZE 4096U
#define HEAP_RESERVE_GRANULARITY 0x10000U

/* Flags for heap_alloc and heap_realloc. */
#define HEAP_BLOCK_ZERO 0x1U
#define HEAP_BLOCK_IN_PLACE 0x2U

typedef enum
{
    HeapOk,
    /* The address names no block in use. */
    HeapInvalidBlock,
    HeapNoMemory,
    /* The block could only grow by moving, and was not allowed to. */
    HeapNotInPlace,
    /* A header on the way failed its check: the program wrote over it. */
    HeapCorrupt
} heap_error_t;

/*
 * How the heap reaches its memory. read and write fail for memory that is not
 * committed; commit makes a page-aligned range usable, reserve finds room
 * for a new segment, and release gives a segment's whole reservation back.
 */
typedef struct
{
    void *context;
    bool (*read)(void *context, uint32_t address, void *buffer, uint32_t size);
    bool (*write)(void *context, uint32_t address, const void *buffer, uint32_t size);
    bool (*commit)(void *context, uint32_t address, uint32_t size);
    bool (*reserve)(void *context, uint32_t size, uint32_t *base_out);
    void (*release)(void *context, uint32_t base);
} HeapMemory;

typedef struct
{
    uint32_t base;
    uint32_t limit;
    uint32_t first;
    uint32_t top;
    uint32_t committed;
} HeapSegment;

typedef struct
{
    HeapMemory memory;
    HeapSegment segments[HEAP_SEGMENTS];
    uint32_t segments_len;

    /* A heap made with a maximum size never takes a second segment. */
    bool bounded;
} Heap;

/**
 * @brief Reserve a heap's first segment and commit the start of it
 *
 * @param reserve Bytes to reserve, rounded up to 64 KiB
 * @param commit Bytes to commit at once, rounded up to a page, at least one
 * @param base_out The segment's base, which names the heap
 * @return false when there is no room for the reservation or the commit
 */
bool heap_create(Heap *heap, const HeapMemory *memory, uint32_t reserve, uint32_t commit,
                 uint32_t *base_out);

/**
 * @brief Give every segment back and leave the heap with none
 *
 * Nothing is read: blocks still in use go with their segments.
 */
void heap_destroy(Heap *heap);

/**
 * @brief Allocate a block of at least size bytes, first fit
 *
 * Free neighbours met on the way are merged. A request that fits nowhere gets
 * a segment of its own, of at least HEAP_GROWTH.
 *
 * @param flags HEAP_BLOCK_ZERO to clear the body
 * @return HeapOk, HeapNoMemory, or HeapCorrupt
 */
heap_error_t heap_alloc(Heap *heap, uint32_t size, uint32_t flags, uint32_t *address_out);

/**
 * @brief Free the block whose body starts at address
 * @return HeapOk or HeapInvalidBlock
 */
heap_error_t heap_free(Heap *heap, uint32_t address);

/**
 * @brief The body's usable size, the request rounded as the block was made
 * @return HeapOk or HeapInvalidBlock
 */
heap_error_t heap_size(Heap *heap, uint32_t address, uint32_t *size_out);

/**
 * @brief Resize a block, in place when the block or its free neighbours allow
 *
 * Otherwise the body moves to a new block, unless flags has
 * HEAP_BLOCK_IN_PLACE. The body is kept up to the smaller size, and with
 * HEAP_BLOCK_ZERO whatever the block gains is cleared.
 *
 * @return HeapOk, HeapInvalidBlock, HeapNotInPlace, HeapNoMemory or HeapCorrupt
 */
heap_error_t heap_realloc(Heap *heap, uint32_t address, uint32_t size, uint32_t flags,
                          uint32_t *address_out);

/**
 * @brief Whether address lies in the used part of one of the heap's segments
 *
 * Only where it is: whether a block starts there is heap_size's to say.
 */
bool heap_contains(const Heap *heap, uint32_t address);

#ifdef __cplusplus
}
#endif

#endif /* _HEAP_H_ */
