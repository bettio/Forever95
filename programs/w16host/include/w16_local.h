/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A local heap inside a 16-bit segment, laid out as Windows' own, which a
 * program can see and W1 dumped byte for byte (Q101LMEM): arenas 4-aligned,
 * each starting with its previous arena's offset (bit 0 set while busy) and
 * its next's; a free arena adds its size and the free list's links; a
 * 10-byte busy sentinel at each end; the heap's information block, ending in
 * "LH", as the first busy block, which DGROUP's word 6 or the segment's names;
 * fixed blocks taken from the bottom, moveable ones from the top, each of the
 * latter behind a handle in a table of 20h entries and with a word pointing
 * back at it. A heap with no room for a block moves those that may move
 * together, then grows with its segment, up to 64 KB, as KERNEL's do whoever
 * made them. Pure: the heap is only the segment's bytes, reached through the
 * CPU interface.
 */
#ifndef _W16HOST_W16_LOCAL_H_
#define _W16HOST_W16_LOCAL_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "w16_global.h"

#ifdef __cplusplus
extern "C" {
#endif

#define W16_LMEM_MOVEABLE 0x0002U
#define W16_LMEM_NOCOMPACT 0x0010U
#define W16_LMEM_ZEROINIT 0x0040U
#define W16_LMEM_MODIFY 0x0080U
#define W16_LMEM_DISCARDABLE 0x0F00U
#define W16_LMEM_DISCARDED 0x4000U

/* Where a segment keeps its heap's information block. */
#define W16_LOCAL_HEAP_WORD 0x0006U

/**
 * @brief LocalInit: a heap from @p start to @p end of @p selector's segment;
 * false when the two leave no room for it.
 */
bool w16_local_init(Vm *vm, uint16_t selector, uint16_t start, uint16_t end);

/** @brief LocalAlloc in the heap of @p selector's segment: a fixed block's offset, a moveable one's
 * handle, or 0. */
uint16_t w16_local_alloc(W16Global *global, uint16_t selector, uint16_t flags, uint16_t size);

/** @brief LocalReAlloc: the same handle, its block moved or not; 0 when it cannot. */
uint16_t w16_local_realloc(W16Global *global, uint16_t selector, uint16_t handle, uint16_t size,
                           uint16_t flags);

/** @brief LocalFree: 0, or @p handle when it names no block. */
uint16_t w16_local_free(Vm *vm, uint16_t selector, uint16_t handle);

/** @brief LocalLock: the block's offset, a moveable one's lock counted; 0 for a discarded one. */
uint16_t w16_local_lock(Vm *vm, uint16_t selector, uint16_t handle);

/** @brief LocalUnlock: whether a moveable block stays locked. */
bool w16_local_unlock(Vm *vm, uint16_t selector, uint16_t handle);

/** @brief LocalSize: the bytes a block can hold, its arena's room less its header. */
uint16_t w16_local_size(Vm *vm, uint16_t selector, uint16_t handle);

/** @brief LocalFlags: a moveable block's lock count, discardable and discarded marks. */
uint16_t w16_local_flags(Vm *vm, uint16_t selector, uint16_t handle);

/** @brief LocalHandle: the handle of the block at @p address. */
uint16_t w16_local_handle(Vm *vm, uint16_t selector, uint16_t address);

/** @brief LocalCompact: the blocks that may move gathered, and the largest moveable one there is
 * room for. */
uint16_t w16_local_compact(Vm *vm, uint16_t selector);

/** @brief The bytes of the segment that its heap takes; 0 without one. */
uint16_t w16_local_span(Vm *vm, uint16_t selector);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_LOCAL_H_ */
