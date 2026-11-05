/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process.h"

#include "abi.h"
#include "execution_context.h"
#include "irq.h"

/*
 * Windows 95 reserves the header's count and 64 KiB more for the process
 * heap, in one allocation (Q17HEAP), and a linker that wrote no count gets
 * the 1 MiB every VC++ 2.0 program asks for.
 */
#define PROCESS_HEAP_EXTRA 0x10000U
#define PROCESS_HEAP_DEFAULT_RESERVE 0x100000U

/*
 * Windows 95 kept Global and Local blocks well away from the process heap,
 * in a heap of their own (Q17HEAP). Its size was not measured.
 */
#define GLOBAL_MEMORY_RESERVE 0x100000U

/*
 * Every block is read and written through the running program's page
 * tables (ADR-065), so a heap can only be walked by its own process. At
 * creation nothing is read or written, only reserved and committed.
 */
static bool heap_read(void *context, uint32_t address, void *buffer, uint32_t size)
{
    return process_current() == context &&
           process_copy_in(buffer, (const void *) (uintptr_t) address, size);
}

static bool heap_write(void *context, uint32_t address, const void *buffer, uint32_t size)
{
    return process_current() == context &&
           process_copy_out((void *) (uintptr_t) address, buffer, size);
}

static bool heap_commit(void *context, uint32_t address, uint32_t size)
{
    AddressSpace *space = process_address_space_of(context);

    /* Every page committed is zeroed; a large block takes longer than a tick (ADR-079). */
    irq_window_enter();
    regions_error_t error =
        address_space_commit(space, address, size, PAGE_READWRITE, VmPageWritable | VmPageUser);
    irq_window_leave();

    return error == RegionsOk;
}

/* Reserved with no access, as VirtualQuery showed Windows 95's heap (Q17HEAP). */
static bool heap_reserve(void *context, uint32_t size, uint32_t *base_out)
{
    return address_space_reserve(process_address_space_of(context), 0, size, RegionReservation,
                                 PAGE_NOACCESS, base_out) == RegionsOk;
}

static void heap_release(void *context, uint32_t base)
{
    (void) address_space_release(process_address_space_of(context), base);
}

bool process_heap_create(Win32Process *process)
{
    const PeHeaders *headers = &process_loaded_image_of(process)->headers;
    const HeapMemory memory = {process,     heap_read,    heap_write,
                               heap_commit, heap_reserve, heap_release};
    uint32_t reserve = headers->size_of_heap_reserve;
    uint32_t base;

    if (reserve == 0) {
        reserve = PROCESS_HEAP_DEFAULT_RESERVE;
    }
    reserve =
        ((reserve + PROCESS_HEAP_EXTRA - 1U) & ~(PROCESS_HEAP_EXTRA - 1U)) + PROCESS_HEAP_EXTRA;

    return heap_create(process_heap_of(process), &memory, reserve, headers->size_of_heap_commit,
                       &base);
}

uint32_t process_heap_handle(void)
{
    const Heap *heap = process_heap();

    return heap == NULL ? 0 : heap->segments[0].base;
}

/*
 * A heap that may grow reserves only its initial size, rounded to 64 KiB, and
 * takes more segments as it needs them: Q42SYS's 4 KiB heap refused to grow a
 * block in place to 100000 bytes and then served 3 MB, which a first
 * reservation of a megabyte would not have done (PROVISIONAL beyond that). One
 * with a maximum reserves exactly that and never takes a second segment, which
 * is how Q42SYS's bounded heap refused its fourth 16 KiB block.
 */
uint32_t process_heap_create_private(uint32_t initial, uint32_t maximum)
{
    Win32Process *process = process_current();

    if (process == NULL) {
        return 0;
    }

    for (uint32_t i = 0; i < PROCESS_PRIVATE_HEAPS; i++) {
        Heap *heap = process_private_heap_of(process, i);

        if (heap->segments_len != 0) {
            continue;
        }

        const HeapMemory memory = {process,     heap_read,    heap_write,
                                   heap_commit, heap_reserve, heap_release};
        uint32_t reserve = maximum;
        uint32_t base;

        if (initial > reserve) {
            reserve = initial;
        }
        if (reserve == 0) {
            reserve = HEAP_RESERVE_GRANULARITY;
        }
        if (!heap_create(heap, &memory, reserve, initial, &base)) {
            return 0;
        }
        heap->bounded = maximum != 0;

        return base;
    }

    return 0;
}

Heap *process_heap_named(uint32_t handle)
{
    Win32Process *process = process_current();
    Heap *heap = process_heap();

    if (heap != NULL && handle == heap->segments[0].base) {
        return heap;
    }
    if (process == NULL || handle == 0) {
        return NULL;
    }
    for (uint32_t i = 0; i < PROCESS_PRIVATE_HEAPS; i++) {
        heap = process_private_heap_of(process, i);
        if (heap->segments_len != 0 && handle == heap->segments[0].base) {
            return heap;
        }
    }

    return NULL;
}

bool process_heap_destroy_private(uint32_t handle)
{
    Heap *heap = process_heap_named(handle);

    if (heap == NULL || heap == process_heap()) {
        return false;
    }
    heap_destroy(heap);

    return true;
}

GlobalMemory *process_global_memory(void)
{
    Win32Process *process = process_current();

    if (process == NULL) {
        return NULL;
    }

    GlobalMemory *global = process_global_memory_of(process);

    if (!global->ready) {
        const HeapMemory memory = {process,     heap_read,    heap_write,
                                   heap_commit, heap_reserve, heap_release};

        if (!global_memory_create(global, &memory, GLOBAL_MEMORY_RESERVE)) {
            return NULL;
        }
    }

    return global;
}
