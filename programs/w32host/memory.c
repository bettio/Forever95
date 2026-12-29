/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An engine's memory in W32HOST: what is left of its thread's area. A thread has
 * one processor for as long as it lives, and the area goes with it, so nothing
 * is ever given back.
 */
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>

#include "w32host.h"

#define MEMORY_AT W32HOST_THREAD_SIZE
#define MEMORY_END (W32HOST_OWN_END - W32HOST_OWN_AT)
#define ALIGNMENT 16U

/* Where the free memory begins, kept at its own start; the kernel gave the area zeroed. */
typedef struct
{
    uint32_t taken;
} Memory;

void *malloc(size_t size)
{
    uint8_t *thread = w32host_thread();
    Memory *memory = (Memory *) &thread[MEMORY_AT];
    uint32_t from = MEMORY_AT + ALIGNMENT + memory->taken;
    uint32_t wanted = ((uint32_t) size + ALIGNMENT - 1U) & ~(ALIGNMENT - 1U);

    if (size > MEMORY_END || wanted > MEMORY_END - from) {
        return NULL;
    }
    memory->taken += wanted;

    return &thread[from];
}

void free(void *block)
{
    (void) block;
}
