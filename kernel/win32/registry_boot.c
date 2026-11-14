/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "registry.h"

#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "thread.h"
#include "wait_queue.h"

/*
 * One key or value of the registry a boot starts with. The source tree
 * writes them as REGEDIT4 text (kernel/win32/advapi32/defaults.reg), our
 * own and never copied from a Windows registry, and tools/reg_defaults.py
 * turns that into this table, so no parser of that text runs here.
 */
typedef struct
{
    uint32_t root;
    const char *path;
    const char *name;
    uint32_t type;
    const uint8_t *data;
    uint32_t length;
} RegistryDefault;

#include "registry_defaults.inc"

static Registry machine;
static RegistryScratch *scratch;

/* INIT.EXE's wait for the registry to change (ADR-192), and what it last heard. */
static WaitQueue keep_waiters;
static uint32_t keep_told;
static bool keep_flush_asked;
static bool keep_ended;

static bool take(PhysAllocator *allocator, uint32_t size, void **out)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }

    *out = phys_to_virt(range.base);

    return true;
}

bool registry_boot(PhysAllocator *allocator)
{
    void *keys;

    wait_queue_init(&keep_waiters);
    void *values;
    void *arena;

    if (!take(allocator, REGISTRY_KEY_CAPACITY * sizeof(RegistryKey), &keys) ||
        !take(allocator, REGISTRY_VALUE_CAPACITY * sizeof(RegistryValue), &values) ||
        !take(allocator, REGISTRY_ARENA_SIZE, &arena) ||
        !take(allocator, sizeof(RegistryScratch), (void **) &scratch) ||
        !registry_init(&machine, keys, REGISTRY_KEY_CAPACITY, values, REGISTRY_VALUE_CAPACITY,
                       arena, REGISTRY_ARENA_SIZE)) {
        return false;
    }

    for (size_t i = 0; i < sizeof(registry_defaults) / sizeof(registry_defaults[0]); i++) {
        const RegistryDefault *entry = &registry_defaults[i];
        uint32_t handle;

        if (registry_open(&machine, entry->root, entry->path, true, &handle, NULL) != RegistryOk) {
            return false;
        }

        bool set = entry->name == NULL || registry_set(&machine, handle, entry->name, entry->type,
                                                       entry->data, entry->length) == RegistryOk;

        registry_close(&machine, handle);

        if (!set) {
            return false;
        }
    }

    return true;
}

Registry *registry_machine(void)
{
    return &machine;
}

RegistryScratch *registry_scratch(void)
{
    return scratch;
}

static void keep_wake_all(void)
{
    Thread *waiter;

    while ((waiter = wait_queue_pop(&keep_waiters)) != NULL) {
        scheduler_wake(waiter, 0);
    }
}

static bool emit_out(void *context, uint32_t offset, const void *bytes, uint32_t count)
{
    return count == 0 || process_copy_out((uint8_t *) context + offset, bytes, count);
}

/* It never waits, so no other call can change the tree while it is copied. */
uint32_t registry_keep_snapshot(uint32_t buffer, uint32_t size, uint32_t *generation_out)
{
    *generation_out = registry_generation(&machine);

    return registry_snapshot(&machine, scratch->path, size, emit_out, (void *) (uintptr_t) buffer);
}

uint32_t registry_keep_wait(uint32_t saved)
{
    for (;;) {
        if (keep_ended) {
            return 0;
        }

        uint32_t generation = registry_generation(&machine);

        keep_told = generation;
        if (generation != saved || keep_flush_asked) {
            uint32_t answer = generation | (keep_flush_asked ? 0x80000000U : 0U);

            keep_flush_asked = false;
            return answer;
        }
        thread_wait_for_reply(&keep_waiters);
    }
}

void registry_keep_changed(void)
{
    if (registry_generation(&machine) != keep_told) {
        keep_wake_all();
    }
}

void registry_keep_flush(void)
{
    keep_flush_asked = true;
    keep_wake_all();
}

void registry_keep_end(void)
{
    keep_ended = true;
    keep_wake_all();
}
