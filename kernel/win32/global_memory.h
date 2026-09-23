/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GLOBAL_MEMORY_H_
#define _GLOBAL_MEMORY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "heap.h"

/*
 * Win32's Global and Local memory, which in Windows 95 are one allocator with
 * a heap of its own, apart from the process heap (ADR-100, Q17HEAP).
 *
 * A fixed block's handle is its body's address. A moveable block's handle is
 * the address of an 8-byte slot plus 2, so it is never a multiple of 4, and
 * the block's address is stored at the handle itself, where Windows 95 keeps
 * it: a program that reads *handle finds the block. The lock count is the
 * byte at handle + 5. In front of a moveable block's body is the address of
 * its slot, which is how GlobalHandle goes back from the body.
 *
 * The slots are in tables allocated from the heap like any block, so the
 * program can write over them. Which tables there are, and which of their
 * slots are in use, is kept out of its reach: a handle names a moveable block
 * only if it is a slot the allocator gave out. What a slot holds is checked
 * again before it is used.
 */

#define GLOBAL_TABLES 16U
#define GLOBAL_SLOTS_PER_TABLE 64U
#define GLOBAL_SLOT_SIZE 8U

/* Where in a slot the handle points, and where from the handle the lock count is. */
#define GLOBAL_HANDLE_OFFSET 2U
#define GLOBAL_LOCK_OFFSET 5U

/* The prefix in front of a moveable block's body. */
#define GLOBAL_BACK_POINTER_SIZE 4U

/* Flags, with the values GMEM_ and LMEM_ give them. */
#define GLOBAL_FLAG_MOVEABLE 0x0002U
#define GLOBAL_FLAG_ZEROINIT 0x0040U
#define GLOBAL_FLAG_MODIFY 0x0080U
#define GLOBAL_VALID_FLAGS 0x7F72U

/* What global_flags answers besides the lock count. */
#define GLOBAL_DISCARDED 0x4000U

#define GLOBAL_LOCK_MAX 0xFFU

typedef enum
{
    GlobalOk,
    /* Neither a block of this heap nor a slot the allocator gave out. */
    GlobalInvalidHandle,
    /* A slot the allocator gave out and took back. */
    GlobalFreedHandle,
    GlobalBadFlags,
    GlobalNoMemory,
    /* Locked or fixed, it could only grow by moving, and was not allowed to. */
    GlobalNotInPlace,
    GlobalCorrupt
} global_error_t;

typedef struct
{
    Heap heap;
    bool ready;
    uint32_t tables[GLOBAL_TABLES];
    bool used[GLOBAL_TABLES][GLOBAL_SLOTS_PER_TABLE];
    uint32_t tables_len;
} GlobalMemory;

/**
 * @brief Make the allocator's heap
 * @return false when there is no room for it
 */
bool global_memory_create(GlobalMemory *global, const HeapMemory *memory, uint32_t reserve);

/**
 * @brief Allocate a fixed block, or a moveable one with GLOBAL_FLAG_MOVEABLE
 *
 * A moveable block of size 0 is a handle with no block, discarded from the
 * start.
 *
 * @return GlobalOk, GlobalBadFlags, GlobalNoMemory or GlobalCorrupt
 */
global_error_t global_alloc(GlobalMemory *global, uint32_t flags, uint32_t size,
                            uint32_t *handle_out);

/**
 * @brief Lock a block and give its address: 0 for a discarded one
 */
global_error_t global_lock(GlobalMemory *global, uint32_t handle, uint32_t *pointer_out);

/**
 * @brief Unlock a moveable block
 *
 * @param locked_out Whether it is still locked; always false for a fixed
 *                   block or one that was not locked
 */
global_error_t global_unlock(GlobalMemory *global, uint32_t handle, bool *locked_out);

/**
 * @brief Free a block, locked or not, and its handle
 */
global_error_t global_free(GlobalMemory *global, uint32_t handle);

/**
 * @brief The block's usable size: 0 for a discarded one
 */
global_error_t global_size(GlobalMemory *global, uint32_t handle, uint32_t *size_out);

/**
 * @brief The lock count, with GLOBAL_DISCARDED for a discarded block; 0 for a fixed one
 */
global_error_t global_flags(GlobalMemory *global, uint32_t handle, uint32_t *flags_out);

/**
 * @brief The handle of the block whose body starts at pointer
 */
global_error_t global_handle(GlobalMemory *global, uint32_t pointer, uint32_t *handle_out);

/**
 * @brief Resize a block
 *
 * A fixed block moves only with GLOBAL_FLAG_MOVEABLE, and then comes back as
 * a new fixed handle. A moveable block keeps its handle and moves unless it
 * is locked and GLOBAL_FLAG_MOVEABLE is absent. GLOBAL_FLAG_ZEROINIT clears
 * what the block gains.
 */
global_error_t global_realloc(GlobalMemory *global, uint32_t handle, uint32_t size, uint32_t flags,
                              uint32_t *handle_out);

#ifdef __cplusplus
}
#endif

#endif /* _GLOBAL_MEMORY_H_ */
