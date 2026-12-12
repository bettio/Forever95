/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ldt_table.h"

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "cpu.h"
#include "gdt.h"
#include "libk.h"
#include "panic.h"
#include "physmap.h"
#include "process.h"

#define DESCRIPTOR_SIZE 8U
#define SELECTOR_LOCAL 0x4U
#define SELECTOR_INDEX_SHIFT 3U
#define SELECTOR_MAX 0xFFFFU

/* What SYSCALL_LDT_SET's ECX points at, the descriptors following it. */
typedef struct
{
    uint32_t selector;
    uint32_t count;
} LdtSetHeader;

/*
 * The table LDTR was last loaded from, NULL for none. A table that moves while
 * it is the one loaded is loaded again, since LDTR keeps the base and limit it
 * read when it was loaded.
 */
static const LdtTable *loaded;

static uint32_t capacity(const LdtTable *table)
{
    return table->range.size / DESCRIPTOR_SIZE;
}

static LdtDescriptor *entries(const LdtTable *table)
{
    return phys_to_virt(table->range.base);
}

/*
 * A table changes, and is loaded, only with interrupts off: a thread on its
 * way back to ring 3 reads it without the kernel lock, and a switch loads it,
 * and neither may see it half changed (ADR-353).
 */
static void load_range(const LdtTable *table)
{
    if (cpu_interrupts_enabled()) {
        panic("an LDT was loaded with interrupts on");
    }

    if (table == NULL || table->range.size == 0) {
        gdt_set_local_table(0, 0);
    } else {
        gdt_set_local_table((uint32_t) (uintptr_t) entries(table), table->range.size);
    }
}

bool ldt_table_find(const LdtTable *table, uint32_t selector, LdtDescriptor *out)
{
    uint32_t index = selector >> SELECTOR_INDEX_SHIFT;

    if (table == NULL || selector > SELECTOR_MAX || (selector & SELECTOR_LOCAL) == 0 ||
        index >= capacity(table)) {
        return false;
    }

    *out = entries(table)[index];

    return true;
}

void ldt_table_load(const LdtTable *table)
{
    uint32_t flags = cpu_interrupts_save();

    if (table != loaded) {
        loaded = table;
        load_range(table);
    }

    cpu_interrupts_restore(flags);
}

void ldt_table_release(LdtTable *table)
{
    PhysRange range = table->range;
    PhysAllocator *allocator = table->allocator;
    uint32_t flags = cpu_interrupts_save();

    if (loaded == table) {
        loaded = NULL;
        load_range(NULL);
    }
    memset(table, 0, sizeof(*table));

    cpu_interrupts_restore(flags);

    if (range.size != 0) {
        phys_release_range(allocator, range);
    }
}

/*
 * By doubling, from one page to the sixteen every selector reaches, so a host
 * that hands out selectors from the bottom moves its table a few times at most.
 */
static bool grow(LdtTable *table, PhysAllocator *allocator, uint32_t needed)
{
    if (needed <= capacity(table)) {
        return true;
    }

    uint32_t size = table->range.size != 0 ? table->range.size : PHYS_FRAME_SIZE;

    while (size / DESCRIPTOR_SIZE < needed) {
        size *= 2U;
    }

    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }

    /*
     * The new table is whole before anything can reach it, and the old one is
     * given back only once nothing can: the copy is made with interrupts off,
     * so no entry changes behind it.
     */
    PhysRange old = table->range;
    PhysAllocator *old_allocator = table->allocator;
    uint32_t flags = cpu_interrupts_save();

    memset(phys_to_virt(range.base), 0, range.size);
    if (old.size != 0) {
        memcpy(phys_to_virt(range.base), entries(table), old.size);
    }
    table->range = range;
    table->allocator = allocator;
    if (loaded == table) {
        load_range(table);
    }

    cpu_interrupts_restore(flags);

    if (old.size != 0) {
        phys_release_range(old_allocator, old);
    }

    return true;
}

static uint32_t put(LdtTable *table, PhysAllocator *allocator, uint32_t first,
                    const LdtDescriptor *descriptors, uint32_t count)
{
    for (uint32_t index = 0; index < count; index++) {
        if (!ldt_descriptor_allowed(descriptors[index])) {
            return ERROR_INVALID_PARAMETER;
        }
    }

    if (!grow(table, allocator, first + count)) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    uint32_t flags = cpu_interrupts_save();

    memcpy(&entries(table)[first], descriptors, count * DESCRIPTOR_SIZE);

    cpu_interrupts_restore(flags);

    return 0;
}

/*
 * The descriptors are read once, into frames of their own for the call, so
 * what is checked is what is put: the table never holds a descriptor that
 * was not checked, and a refused block changes nothing.
 */
uint32_t ldt_table_serve_set(LdtTable *table, PhysAllocator *allocator, uint32_t request_address)
{
    LdtSetHeader header;

    if (!process_copy_in(&header, (const void *) (uintptr_t) request_address, sizeof(header))) {
        return ERROR_NOACCESS;
    }

    uint32_t first = header.selector >> SELECTOR_INDEX_SHIFT;

    if (header.selector > SELECTOR_MAX || (header.selector & SELECTOR_LOCAL) == 0 ||
        header.count == 0 || header.count > LDT_TABLE_MAX_ENTRIES - first) {
        return ERROR_INVALID_PARAMETER;
    }

    uint32_t size = header.count * DESCRIPTOR_SIZE;
    PhysRange scratch;

    if (phys_allocate_aligned_range(allocator,
                                    (size + PHYS_FRAME_SIZE - 1U) & ~(PHYS_FRAME_SIZE - 1U),
                                    PHYS_FRAME_SIZE, &scratch) != PhysOk) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    LdtDescriptor *descriptors = phys_to_virt(scratch.base);
    uint32_t answer = ERROR_NOACCESS;

    if (process_copy_in(descriptors, (const void *) (uintptr_t) (request_address + sizeof(header)),
                        size)) {
        answer = put(table, allocator, first, descriptors, header.count);
    }

    phys_release_range(allocator, scratch);

    return answer;
}

/*
 * A frame that still names a cleared entry is settled at its return to ring 3
 * (user_frame_returnable), so nothing here has to look for one.
 */
void ldt_table_serve_clear(LdtTable *table, uint32_t first_selector, uint32_t count)
{
    uint32_t first = first_selector >> SELECTOR_INDEX_SHIFT;

    if (first_selector > SELECTOR_MAX || (first_selector & SELECTOR_LOCAL) == 0 ||
        first >= capacity(table)) {
        return;
    }

    uint32_t room = capacity(table) - first;
    uint32_t flags = cpu_interrupts_save();

    memset(&entries(table)[first], 0, (count < room ? count : room) * DESCRIPTOR_SIZE);

    cpu_interrupts_restore(flags);
}
