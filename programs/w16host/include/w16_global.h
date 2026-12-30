/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The global heap of a 16-bit task, as Windows 95 shows it to one (W1
 * Q101GMEM): every block's handle is its first selector minus one, fixed or
 * moveable; sizes are multiples of 32 bytes; a block past 64 KiB has
 * selectors 8 apart, each reaching the rest of the block, as huge pointers
 * expect; and a reallocation keeps the handle while the block keeps its count
 * of selectors. Nothing moves in memory behind a selector, so a lock is a
 * count, kept for discardable blocks and for GlobalFix alone, which GlobalFlags shows. Pure:
 * guest memory and selectors come from the CPU interface.
 */
#ifndef _W16HOST_W16_GLOBAL_H_
#define _W16HOST_W16_GLOBAL_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

#define W16_GMEM_MOVEABLE 0x0002U
#define W16_GMEM_ZEROINIT 0x0040U
#define W16_GMEM_MODIFY 0x0080U
#define W16_GMEM_DISCARDABLE 0x0100U
#define W16_GMEM_DISCARDED 0x4000U

/* A block's bytes are a multiple of this. */
#define W16_GLOBAL_GRAIN 32U
/* The bytes one selector of a huge block reaches before the next one's. */
#define W16_TILE_SIZE 0x10000U
/* The largest block: 16 MiB, as Windows 3.1's enhanced mode allowed. */
#define W16_GLOBAL_SIZE_MAX 0x01000000U

typedef struct
{
    /* Guest memory behind it, or 0 while it is discarded (made with size 0). */
    uint32_t base;
    uint32_t size;
    /* The address space reserved for it: one tile's for each of its selectors. */
    uint32_t reserved;
    uint16_t tiles;
    uint16_t flags;
    uint16_t locks;
    /* Its selectors hold code: a module's code segment. */
    bool code;
    bool used;
} W16GlobalBlock;

/* The task's blocks, each found at its first selector's index. */
typedef struct
{
    Vm *vm;
    W16GlobalBlock blocks[CPU_SELECTORS];
} W16Global;

/** @brief Start @p global, empty, over @p vm's selectors and memory; @p global zeroed, as a static
 * is. */
void w16_global_start(W16Global *global, Vm *vm);

/** @brief GlobalAlloc: a block of @p size bytes, rounded up to 32; its handle, or 0. */
uint16_t w16_global_alloc(W16Global *global, uint16_t flags, uint32_t size);

/** @brief As w16_global_alloc, its selectors holding code (a module's code segment). */
uint16_t w16_global_alloc_code(W16Global *global, uint32_t size);

/**
 * @brief GlobalReAlloc: the same handle while the block keeps its count of
 * selectors, a new one, its bytes copied, when it needs more; 0 when it
 * cannot. GMEM_MODIFY changes the flags only.
 */
uint16_t w16_global_realloc(W16Global *global, uint16_t handle, uint32_t size, uint16_t flags);

/** @brief GlobalFree: 0, or @p handle when it names no block. */
uint16_t w16_global_free(W16Global *global, uint16_t handle);

/** @brief GlobalLock: the block's first byte as selector:0, or 0 for a discarded block. */
uint32_t w16_global_lock(W16Global *global, uint16_t handle);

/** @brief GlobalUnlock: whether a discardable block stays locked; FALSE for any other. */
bool w16_global_unlock(W16Global *global, uint16_t handle);

uint32_t w16_global_size(W16Global *global, uint16_t handle);

/** @brief GlobalFix and GlobalUnfix: a count alone, on any block, for none moves here
 * (run.w16_fix). */
void w16_global_fix(W16Global *global, uint16_t handle, bool fixed);

/** @brief GlobalFlags: discardable and its lock count, or discarded. */
uint16_t w16_global_flags(W16Global *global, uint16_t handle);

/** @brief GlobalHandle: the selector in the high word and the handle in the low; 0 for none. */
uint32_t w16_global_handle(W16Global *global, uint16_t selector);

/** @brief The block @p handle_or_selector names, by its handle or its first selector; NULL for
 * none. */
W16GlobalBlock *w16_global_block(W16Global *global, uint16_t handle_or_selector);

/** @brief The first selector of the block @p handle names. */
uint16_t w16_global_selector(uint16_t handle);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_GLOBAL_H_ */
