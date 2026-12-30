/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_global.h"

#include <stddef.h>

#include "segments.h"

/* As much of a lock count as GlobalFlags has room for. */
#define LOCKS_SHOWN 0xFFU
#define PAGE_SIZE 0x1000U
#define COPY_PIECE 256U

static uint32_t rounded(uint32_t size, uint32_t grain)
{
    return (size + grain - 1U) & ~(grain - 1U);
}

/* The selectors a block of @p size bytes needs: one for each 64 KiB begun, and one for none. */
static uint16_t tiles_for(uint32_t size)
{
    return size == 0 ? 1U : (uint16_t) ((size + W16_TILE_SIZE - 1U) / W16_TILE_SIZE);
}

uint16_t w16_global_selector(uint16_t handle)
{
    return (uint16_t) (handle | 1U);
}

void w16_global_start(W16Global *global, Vm *vm)
{
    global->vm = vm;
}

W16GlobalBlock *w16_global_block(W16Global *global, uint16_t handle_or_selector)
{
    uint16_t selector = w16_global_selector(handle_or_selector);
    uint32_t index = CPU_SELECTOR_INDEX(selector);

    if ((selector & 7U) != 7U || index >= CPU_SELECTORS || !global->blocks[index].used) {
        return NULL;
    }

    return &global->blocks[index];
}

/*
 * The descriptors of @p tiles selectors from @p selector over @p base: each
 * reaches from its own 64 KiB to the block's end, as Windows 95's tiles do
 * (W1: 100,000 bytes are 1869Fh, then 869Fh).
 */
static bool describe(W16Global *global, uint16_t selector, uint16_t tiles, uint32_t base,
                     uint32_t size, bool code)
{
    CpuDescriptor descriptors[CPU_SEGMENTS_SET_MAX];

    if (tiles > CPU_SEGMENTS_SET_MAX) {
        return false;
    }
    for (uint32_t at = 0; at < tiles; at++) {
        uint32_t offset = at * W16_TILE_SIZE;
        uint32_t limit = size > offset ? size - offset - 1U : 0;

        descriptors[at] = cpu_descriptor(base + offset, limit,
                                         code && at == 0 ? CpuSegmentCode16 : CpuSegmentData16);
    }

    return cpu_segments_set(global->vm, selector, tiles, descriptors);
}

/* Guest memory for @p size bytes behind @p tiles selectors: address space for all, pages for the
 * bytes. */
static bool memory_for(W16Global *global, uint32_t size, uint16_t tiles, uint32_t *base_out,
                       uint32_t *reserved_out)
{
    const CpuBackend *backend = global->vm->backend;
    uint32_t reserved = (uint32_t) tiles * W16_TILE_SIZE;
    uint32_t base = 0;

    if (!backend->memory_reserve(global->vm, reserved, &base)) {
        return false;
    }
    if (!backend->memory_commit(global->vm, base, rounded(size, PAGE_SIZE))) {
        backend->memory_release(global->vm, base);
        return false;
    }
    *base_out = base;
    *reserved_out = reserved;

    return true;
}

static void zero(W16Global *global, uint32_t linear, uint32_t size)
{
    static const uint8_t zeroes[COPY_PIECE];

    for (uint32_t done = 0; done < size;) {
        uint32_t piece = size - done < COPY_PIECE ? size - done : COPY_PIECE;

        (void) global->vm->backend->write(global->vm, linear + done, zeroes, piece);
        done += piece;
    }
}

static void copy(W16Global *global, uint32_t to, uint32_t from, uint32_t size)
{
    uint8_t piece[COPY_PIECE];

    for (uint32_t done = 0; done < size;) {
        uint32_t count = size - done < COPY_PIECE ? size - done : COPY_PIECE;

        if (!global->vm->backend->read(global->vm, from + done, piece, count) ||
            !global->vm->backend->write(global->vm, to + done, piece, count)) {
            return;
        }
        done += count;
    }
}

static uint16_t make(W16Global *global, uint16_t flags, uint32_t size, bool code)
{
    uint32_t bytes = rounded(size, W16_GLOBAL_GRAIN);
    uint16_t tiles = tiles_for(bytes);
    uint16_t selector = 0;
    uint32_t base = 0;
    uint32_t reserved = 0;

    if (size > W16_GLOBAL_SIZE_MAX || !cpu_selectors_alloc(global->vm, tiles, &selector)) {
        return 0;
    }
    if (bytes != 0 && (!memory_for(global, bytes, tiles, &base, &reserved) ||
                       !describe(global, selector, tiles, base, bytes, code))) {
        if (base != 0) {
            global->vm->backend->memory_release(global->vm, base);
        }
        cpu_selectors_free(global->vm, selector, tiles);
        return 0;
    }

    W16GlobalBlock *block = &global->blocks[CPU_SELECTOR_INDEX(selector)];

    block->base = base;
    block->size = bytes;
    block->reserved = reserved;
    block->tiles = tiles;
    block->flags = flags;
    block->locks = 0;
    block->code = code;
    block->used = true;

    return (uint16_t) (selector - 1U);
}

uint16_t w16_global_alloc(W16Global *global, uint16_t flags, uint32_t size)
{
    return make(global, flags, size, false);
}

uint16_t w16_global_alloc_code(W16Global *global, uint32_t size)
{
    return make(global, 0, size, true);
}

/* A block grown or shrunk behind its own selectors: pages committed, limits moved. */
static bool resize_in_place(W16Global *global, W16GlobalBlock *block, uint16_t selector,
                            uint32_t bytes, uint16_t flags)
{
    uint32_t base = block->base;
    uint32_t reserved = block->reserved;

    if (base == 0) {
        if (!memory_for(global, bytes, block->tiles, &base, &reserved)) {
            return false;
        }
    } else if (!global->vm->backend->memory_commit(global->vm, base, rounded(bytes, PAGE_SIZE))) {
        return false;
    }
    if (!describe(global, selector, block->tiles, base, bytes, block->code)) {
        return false;
    }
    if (bytes > block->size && block->base != 0 && (flags & W16_GMEM_ZEROINIT) != 0) {
        zero(global, base + block->size, bytes - block->size);
    }
    block->base = base;
    block->reserved = reserved;
    block->size = bytes;

    return true;
}

uint16_t w16_global_realloc(W16Global *global, uint16_t handle, uint32_t size, uint16_t flags)
{
    W16GlobalBlock *block = w16_global_block(global, handle);
    uint16_t selector = w16_global_selector(handle);
    uint32_t bytes = rounded(size, W16_GLOBAL_GRAIN);
    uint16_t tiles = tiles_for(bytes);

    if (block == NULL) {
        return 0;
    }
    if ((flags & W16_GMEM_MODIFY) != 0) {
        block->flags =
            (uint16_t) ((block->flags & ~W16_GMEM_DISCARDABLE) | (flags & W16_GMEM_DISCARDABLE));
        return handle;
    }
    if (size > W16_GLOBAL_SIZE_MAX) {
        return 0;
    }
    if (tiles <= block->tiles && bytes != 0) {
        return resize_in_place(global, block, selector, bytes, flags) ? handle : 0;
    }
    if (bytes == 0) {
        return 0;
    }

    uint16_t moved = make(global, block->flags, bytes, block->code);

    if (moved == 0) {
        return 0;
    }
    if (block->base != 0) {
        copy(global, w16_global_block(global, moved)->base, block->base,
             block->size < bytes ? block->size : bytes);
    }
    w16_global_block(global, moved)->locks = block->locks;
    (void) w16_global_free(global, handle);

    return moved;
}

uint16_t w16_global_free(W16Global *global, uint16_t handle)
{
    W16GlobalBlock *block = w16_global_block(global, handle);

    if (block == NULL) {
        return handle;
    }
    if (block->base != 0) {
        global->vm->backend->memory_release(global->vm, block->base);
    }
    cpu_selectors_free(global->vm, w16_global_selector(handle), block->tiles);
    block->used = false;

    return 0;
}

uint32_t w16_global_lock(W16Global *global, uint16_t handle)
{
    W16GlobalBlock *block = w16_global_block(global, handle);

    if (block == NULL || block->base == 0) {
        return 0;
    }
    if ((block->flags & W16_GMEM_DISCARDABLE) != 0) {
        block->locks++;
    }

    return (uint32_t) w16_global_selector(handle) << 16;
}

bool w16_global_unlock(W16Global *global, uint16_t handle)
{
    W16GlobalBlock *block = w16_global_block(global, handle);

    if (block == NULL || (block->flags & W16_GMEM_DISCARDABLE) == 0 || block->locks == 0) {
        return false;
    }
    block->locks--;

    return block->locks != 0;
}

uint32_t w16_global_size(W16Global *global, uint16_t handle)
{
    W16GlobalBlock *block = w16_global_block(global, handle);

    return block != NULL ? block->size : 0;
}

void w16_global_fix(W16Global *global, uint16_t handle, bool fixed)
{
    W16GlobalBlock *block = w16_global_block(global, handle);

    if (block == NULL) {
        return;
    }
    if (fixed && block->locks < LOCKS_SHOWN) {
        block->locks++;
    } else if (!fixed && block->locks != 0) {
        block->locks--;
    }
}

uint16_t w16_global_flags(W16Global *global, uint16_t handle)
{
    W16GlobalBlock *block = w16_global_block(global, handle);
    uint16_t flags;

    if (block == NULL) {
        return 0;
    }
    flags = (uint16_t) ((block->flags & W16_GMEM_DISCARDABLE) | (block->locks & LOCKS_SHOWN));
    if (block->base == 0) {
        flags |= W16_GMEM_DISCARDED;
    }

    return flags;
}

uint32_t w16_global_handle(W16Global *global, uint16_t selector)
{
    W16GlobalBlock *block = w16_global_block(global, selector);

    if (block == NULL || block->base == 0) {
        return 0;
    }

    return ((uint32_t) w16_global_selector(selector) << 16) | (uint16_t) (selector & ~1U);
}
