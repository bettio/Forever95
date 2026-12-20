/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "heap.h"

#include <stddef.h>

/* What a move or a clear goes through; small enough for any kernel stack. */
#define HEAP_CHUNK 64U

/* Keeps a length with its header inside a header's 28 bits, and far from wrapping. */
#define HEAP_MAX_BODY (HEAP_LENGTH_MASK - HEAP_RESERVE_GRANULARITY)

static uint32_t round_up(uint32_t value, uint32_t unit)
{
    return (value + unit - 1U) & ~(unit - 1U);
}

/* The block a request needs, header included, or 0 if it can never fit. */
static uint32_t block_length(uint32_t size)
{
    if (size > HEAP_MAX_BODY) {
        return 0;
    }
    if (size < HEAP_MIN_BODY) {
        size = HEAP_MIN_BODY;
    }

    return round_up(size, 4U) + HEAP_HEADER_SIZE;
}

static bool read_word(const Heap *heap, uint32_t address, uint32_t *word_out)
{
    return heap->memory.read(heap->memory.context, address, word_out, sizeof(*word_out));
}

static bool write_header(const Heap *heap, uint32_t address, uint32_t tag, uint32_t length)
{
    uint32_t word = tag | length;

    return heap->memory.write(heap->memory.context, address, &word, sizeof(word));
}

/*
 * The header at address, believed only if it is one the heap could have
 * written: a known tag, a length of whole words no shorter than a block, and
 * an end inside the used part of the segment.
 */
static bool read_header(const Heap *heap, const HeapSegment *segment, uint32_t address,
                        uint32_t *tag_out, uint32_t *length_out)
{
    uint32_t word;

    if (!read_word(heap, address, &word)) {
        return false;
    }

    uint32_t tag = word & HEAP_TAG_MASK;
    uint32_t length = word & HEAP_LENGTH_MASK;

    if ((tag != HEAP_TAG_USED && tag != HEAP_TAG_FREE) || length < HEAP_MIN_BLOCK ||
        (length & 3U) != 0 || length > segment->top - address) {
        return false;
    }

    *tag_out = tag;
    *length_out = length;

    return true;
}

static bool clear(const Heap *heap, uint32_t address, uint32_t size)
{
    static const uint8_t zeros[HEAP_CHUNK];

    while (size > 0) {
        uint32_t step = size < HEAP_CHUNK ? size : HEAP_CHUNK;

        if (!heap->memory.write(heap->memory.context, address, zeros, step)) {
            return false;
        }
        address += step;
        size -= step;
    }

    return true;
}

static bool copy(const Heap *heap, uint32_t to, uint32_t from, uint32_t size)
{
    uint8_t buffer[HEAP_CHUNK];

    while (size > 0) {
        uint32_t step = size < HEAP_CHUNK ? size : HEAP_CHUNK;

        if (!heap->memory.read(heap->memory.context, from, buffer, step) ||
            !heap->memory.write(heap->memory.context, to, buffer, step)) {
            return false;
        }
        from += step;
        to += step;
        size -= step;
    }

    return true;
}

/* Commit whatever of [segment->committed, end) is not yet. */
static bool commit_to(const Heap *heap, HeapSegment *segment, uint32_t end)
{
    if (end <= segment->committed) {
        return true;
    }

    uint32_t to = round_up(end, HEAP_PAGE_SIZE);

    if (!heap->memory.commit(heap->memory.context, segment->committed, to - segment->committed)) {
        return false;
    }
    segment->committed = to;

    return true;
}

static bool segment_holds(const HeapSegment *segment, uint32_t address)
{
    return address >= segment->first + HEAP_HEADER_SIZE && address < segment->top;
}

static HeapSegment *segment_of(Heap *heap, uint32_t address)
{
    for (uint32_t i = 0; i < heap->segments_len; i++) {
        if (segment_holds(&heap->segments[i], address)) {
            return &heap->segments[i];
        }
    }

    return NULL;
}

bool heap_contains(const Heap *heap, uint32_t address)
{
    for (uint32_t i = 0; i < heap->segments_len; i++) {
        if (segment_holds(&heap->segments[i], address)) {
            return true;
        }
    }

    return false;
}

/* The block in use whose body starts at address, and its segment. */
static heap_error_t find_used(Heap *heap, uint32_t address, HeapSegment **segment_out,
                              uint32_t *length_out)
{
    HeapSegment *segment = segment_of(heap, address);
    uint32_t tag;
    uint32_t length;

    if (segment == NULL || (address & 3U) != 0 ||
        !read_header(heap, segment, address - HEAP_HEADER_SIZE, &tag, &length) ||
        tag != HEAP_TAG_USED) {
        return HeapInvalidBlock;
    }

    *segment_out = segment;
    *length_out = length;

    return HeapOk;
}

/*
 * Fold the free blocks that follow the one ending at next into one run, and
 * say where the run ends. The run's own header is left to the caller.
 */
static heap_error_t merge_following(const Heap *heap, const HeapSegment *segment, uint32_t next,
                                    uint32_t *end_out)
{
    while (next < segment->top) {
        uint32_t tag;
        uint32_t length;

        if (!read_header(heap, segment, next, &tag, &length)) {
            return HeapCorrupt;
        }
        if (tag != HEAP_TAG_FREE) {
            break;
        }
        next += length;
    }

    *end_out = next;

    return HeapOk;
}

/*
 * Make the run [block, block + available) a block of need bytes in use, and
 * give the rest back as a free block when it can be one.
 */
static bool take(const Heap *heap, uint32_t block, uint32_t available, uint32_t need)
{
    if (available - need >= HEAP_MIN_BLOCK) {
        return write_header(heap, block, HEAP_TAG_USED, need) &&
               write_header(heap, block + need, HEAP_TAG_FREE, available - need);
    }

    return write_header(heap, block, HEAP_TAG_USED, available);
}

/*
 * Put a block of need bytes at the segment's top, if the reservation allows.
 * What the commit leaves after it becomes a free block, as Windows 95's heap
 * keeps its unused space, so a program that writes past its last block writes
 * over a header the next walk reads (Q17BAD case 12).
 */
static bool extend(const Heap *heap, HeapSegment *segment, uint32_t block, uint32_t need)
{
    if (need > segment->limit - block || !commit_to(heap, segment, block + need) ||
        !write_header(heap, block, HEAP_TAG_USED, need)) {
        return false;
    }

    uint32_t end = block + need;
    uint32_t rest = segment->committed - end;

    if (rest >= HEAP_MIN_BLOCK && write_header(heap, end, HEAP_TAG_FREE, rest)) {
        end = segment->committed;
    }
    segment->top = end;

    return true;
}

static heap_error_t alloc_in(Heap *heap, HeapSegment *segment, uint32_t need, uint32_t *block_out)
{
    uint32_t block = segment->first;

    while (block < segment->top) {
        uint32_t tag;
        uint32_t length;

        if (!read_header(heap, segment, block, &tag, &length)) {
            return HeapCorrupt;
        }
        if (tag == HEAP_TAG_USED) {
            block += length;
            continue;
        }

        uint32_t end;
        heap_error_t error = merge_following(heap, segment, block + length, &end);
        if (error != HeapOk) {
            return error;
        }

        if (end == segment->top) {
            /* A free run at the top is only the top, lower than it was. */
            segment->top = block;
            break;
        }
        if (end - block != length && !write_header(heap, block, HEAP_TAG_FREE, end - block)) {
            return HeapCorrupt;
        }
        if (end - block >= need) {
            if (!take(heap, block, end - block, need)) {
                return HeapCorrupt;
            }
            *block_out = block;
            return HeapOk;
        }
        block = end;
    }

    if (!extend(heap, segment, segment->top, need)) {
        return HeapNoMemory;
    }
    *block_out = block;

    return HeapOk;
}

static bool add_segment(Heap *heap, uint32_t reserve, uint32_t commit)
{
    if (heap->segments_len == HEAP_SEGMENTS) {
        return false;
    }

    uint32_t size = round_up(reserve, HEAP_RESERVE_GRANULARITY);
    uint32_t base;

    if (size < reserve || !heap->memory.reserve(heap->memory.context, size, &base)) {
        return false;
    }

    HeapSegment *segment = &heap->segments[heap->segments_len];

    segment->base = base;
    segment->limit = base + size;
    segment->first = base + HEAP_FIRST_BLOCK_OFFSET;
    segment->top = segment->first;
    segment->committed = base;

    if (commit < HEAP_PAGE_SIZE) {
        commit = HEAP_PAGE_SIZE;
    }
    if (commit > size) {
        commit = size;
    }
    if (!commit_to(heap, segment, base + commit)) {
        heap->memory.release(heap->memory.context, base);
        return false;
    }
    heap->segments_len++;

    return true;
}

bool heap_create(Heap *heap, const HeapMemory *memory, uint32_t reserve, uint32_t commit,
                 uint32_t *base_out)
{
    heap->memory = *memory;
    heap->segments_len = 0;
    heap->bounded = false;

    if (!add_segment(heap, reserve, commit)) {
        return false;
    }
    *base_out = heap->segments[0].base;

    return true;
}

void heap_destroy(Heap *heap)
{
    for (uint32_t i = 0; i < heap->segments_len; i++) {
        heap->memory.release(heap->memory.context, heap->segments[i].base);
    }
    heap->segments_len = 0;
}

/* What the heap's segments reserve together. */
static uint32_t held_bytes(const Heap *heap)
{
    uint32_t held = 0;

    for (uint32_t i = 0; i < heap->segments_len; i++) {
        uint32_t size = heap->segments[i].limit - heap->segments[i].base;

        held = held > UINT32_MAX - size ? UINT32_MAX : held + size;
    }

    return held;
}

/*
 * A block that needs a segment of its own gets one of at least @p room, when
 * the space can be had, else one just big enough. A new segment reserves at
 * least what the others do together, so a heap's few segments reach as far
 * as a program's memory goes (a game's C runtime heap outgrew eight of 1 MB
 * while loading a level; PROVISIONAL: Windows 95's growth is unmeasured).
 */
static heap_error_t alloc_block(Heap *heap, uint32_t need, uint32_t room, uint32_t *block_out)
{
    for (uint32_t i = 0; i < heap->segments_len; i++) {
        heap_error_t error = alloc_in(heap, &heap->segments[i], need, block_out);
        if (error != HeapNoMemory) {
            return error;
        }
    }

    if (heap->bounded) {
        return HeapNoMemory;
    }

    uint32_t reserve = need + HEAP_FIRST_BLOCK_OFFSET;
    uint32_t held = held_bytes(heap);

    if (reserve < HEAP_GROWTH) {
        reserve = HEAP_GROWTH;
    }
    if (!(room > reserve && add_segment(heap, room, HEAP_PAGE_SIZE)) &&
        !(held > reserve && add_segment(heap, held, HEAP_PAGE_SIZE)) &&
        !add_segment(heap, reserve, HEAP_PAGE_SIZE)) {
        return HeapNoMemory;
    }

    return alloc_in(heap, &heap->segments[heap->segments_len - 1], need, block_out);
}

static heap_error_t alloc_with_room(Heap *heap, uint32_t size, uint32_t flags, uint32_t room,
                                    uint32_t *address_out)
{
    uint32_t need = block_length(size);
    uint32_t block;

    if (need == 0) {
        return HeapNoMemory;
    }

    heap_error_t error = alloc_block(heap, need, room, &block);
    if (error != HeapOk) {
        return error;
    }

    /*
     * The header was written just now, but the program's other threads may
     * run in between: a length shorter than the block asked for is theirs.
     */
    uint32_t word;
    if (!read_word(heap, block, &word) || (word & HEAP_LENGTH_MASK) < need) {
        return HeapCorrupt;
    }

    if ((flags & HEAP_BLOCK_ZERO) != 0 &&
        !clear(heap, block + HEAP_HEADER_SIZE, (word & HEAP_LENGTH_MASK) - HEAP_HEADER_SIZE)) {
        return HeapCorrupt;
    }
    *address_out = block + HEAP_HEADER_SIZE;

    return HeapOk;
}

heap_error_t heap_alloc(Heap *heap, uint32_t size, uint32_t flags, uint32_t *address_out)
{
    return alloc_with_room(heap, size, flags, 0, address_out);
}

/*
 * A segment past the first that freeing has left with nothing in it goes
 * back, its reservation and its pages: a block that grows by moving would
 * otherwise leave one behind at every move, until the heap could take no
 * more. Paint's copy of a 1024x768 picture grows an OLE stream past a
 * megabyte a few kilobytes at a time.
 */
static void give_back_if_empty(Heap *heap, HeapSegment *segment)
{
    uint32_t index = (uint32_t) (segment - heap->segments);

    if (index == 0 || segment->top != segment->first) {
        return;
    }
    heap->memory.release(heap->memory.context, segment->base);
    for (; index + 1U < heap->segments_len; index++) {
        heap->segments[index] = heap->segments[index + 1U];
    }
    heap->segments_len--;
}

heap_error_t heap_free(Heap *heap, uint32_t address)
{
    HeapSegment *segment;
    uint32_t length;

    heap_error_t error = find_used(heap, address, &segment, &length);
    if (error != HeapOk) {
        return error;
    }

    uint32_t block = address - HEAP_HEADER_SIZE;

    if (!write_header(heap, block, HEAP_TAG_FREE, length)) {
        return HeapInvalidBlock;
    }

    /* Freed into the unused space after it, the block is the top again. */
    uint32_t end;

    if (merge_following(heap, segment, block + length, &end) == HeapOk && end == segment->top) {
        segment->top = block;
    }
    give_back_if_empty(heap, segment);

    return HeapOk;
}

heap_error_t heap_size(Heap *heap, uint32_t address, uint32_t *size_out)
{
    HeapSegment *segment;
    uint32_t length;

    heap_error_t error = find_used(heap, address, &segment, &length);
    if (error != HeapOk) {
        return error;
    }
    *size_out = length - HEAP_HEADER_SIZE;

    return HeapOk;
}

/* Grow the block in place into free neighbours or the segment's top. */
static heap_error_t grow_in_place(Heap *heap, HeapSegment *segment, uint32_t block, uint32_t length,
                                  uint32_t need, bool *grown_out)
{
    uint32_t end;

    *grown_out = false;

    heap_error_t error = merge_following(heap, segment, block + length, &end);
    if (error != HeapOk) {
        return error;
    }

    if (end - block >= need) {
        if (!take(heap, block, end - block, need)) {
            return HeapCorrupt;
        }
        *grown_out = true;
        return HeapOk;
    }

    if (end == segment->top && extend(heap, segment, block, need)) {
        *grown_out = true;
    }

    return HeapOk;
}

heap_error_t heap_realloc(Heap *heap, uint32_t address, uint32_t size, uint32_t flags,
                          uint32_t *address_out)
{
    HeapSegment *segment;
    uint32_t length;

    heap_error_t error = find_used(heap, address, &segment, &length);
    if (error != HeapOk) {
        return error;
    }

    uint32_t need = block_length(size);
    if (need == 0) {
        return HeapNoMemory;
    }

    uint32_t block = address - HEAP_HEADER_SIZE;
    uint32_t body = length - HEAP_HEADER_SIZE;

    if (need <= length) {
        if (!take(heap, block, length, need)) {
            return HeapCorrupt;
        }
        *address_out = address;
        return HeapOk;
    }

    bool grown;
    error = grow_in_place(heap, segment, block, length, need, &grown);
    if (error != HeapOk) {
        return error;
    }

    if (grown) {
        uint32_t word;

        if (!read_word(heap, block, &word) || (word & HEAP_LENGTH_MASK) < need) {
            return HeapCorrupt;
        }
        if ((flags & HEAP_BLOCK_ZERO) != 0 &&
            !clear(heap, address + body, (word & HEAP_LENGTH_MASK) - length)) {
            return HeapCorrupt;
        }
        *address_out = address;
        return HeapOk;
    }

    if ((flags & HEAP_BLOCK_IN_PLACE) != 0) {
        return HeapNotInPlace;
    }

    /*
     * A block that outgrows its place and moves to a segment of its own takes
     * one of twice what it needs, so that it grows in place for as long
     * again: Paint's copy of a 1024x768 picture writes an OLE stream a few
     * kilobytes at a time past two megabytes, which moved about every 64 KiB,
     * copied whole and held twice at each move (PROVISIONAL: how Windows 95's
     * own heap grows a block is not measured).
     */
    uint32_t room = need <= (UINT32_MAX - HEAP_FIRST_BLOCK_OFFSET) / 2U
                        ? 2U * need + HEAP_FIRST_BLOCK_OFFSET
                        : 0U;
    uint32_t moved;
    error = alloc_with_room(heap, size, flags & HEAP_BLOCK_ZERO, room, &moved);
    if (error != HeapOk) {
        return error;
    }
    if (!copy(heap, moved, address, body)) {
        return HeapCorrupt;
    }

    /* The old block was checked above and nothing since has touched its header. */
    (void) heap_free(heap, address);
    *address_out = moved;

    return HeapOk;
}
