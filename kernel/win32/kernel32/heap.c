/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The process heap (ADR-099). Every answer here, including every refusal, is
 * the one Windows 95 gave Q17HEAP and Q17BAD.
 */

#include "kernel32.h"

#include "execution_context.h"
#include "heap.h"
#include "process.h"
#include "thread.h"

/*
 * Windows 95 ended a process whose heap it found written over, with this
 * status and nothing printed (Q17BAD case 12).
 */
#define HEAP_CORRUPT_EXIT_CODE 0xFFFFFFFFU

static uint32_t block_flags(DWORD dwFlags)
{
    uint32_t flags = 0;

    if ((dwFlags & HEAP_ZERO_MEMORY) != 0) {
        flags |= HEAP_BLOCK_ZERO;
    }
    if ((dwFlags & HEAP_REALLOC_IN_PLACE_ONLY) != 0) {
        flags |= HEAP_BLOCK_IN_PLACE;
    }

    return flags;
}

static Heap *named_heap(DWORD hHeap)
{
    return process_heap_named(hHeap);
}

/* Success leaves the last error alone, as Windows 95 does. */
static bool failed(heap_error_t error)
{
    switch (error) {
    case HeapOk:
        return false;
    case HeapNoMemory:
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return true;
    case HeapNotInPlace:
        thread_set_last_error(ERROR_LOCKED);
        return true;
    case HeapCorrupt:
        process_exit(HEAP_CORRUPT_EXIT_CODE);
        return true;
    case HeapInvalidBlock:
    default:
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return true;
    }
}

DWORD WINAPI k32_GetProcessHeap(void)
{
    return process_heap_handle();
}

/*
 * HEAP_NO_SERIALIZE changes nothing here: the kernel is never preempted, so
 * every heap is serialized. A heap there is no room for is error 8, as
 * Q42SYS's 2 GB request was.
 */
DWORD WINAPI k32_HeapCreate(DWORD flOptions, DWORD dwInitialSize, DWORD dwMaximumSize)
{
    (void) flOptions;

    DWORD heap = process_heap_create_private(dwInitialSize, dwMaximumSize);

    if (heap == 0) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
    }

    return heap;
}

/*
 * A handle that names no private heap, the process heap's included, is refused
 * as a bad parameter (PROVISIONAL: Q42SYS destroyed only heaps it made). Its
 * memory goes, so a block of it used afterwards is a block of no heap.
 */
BOOL WINAPI k32_HeapDestroy(DWORD hHeap)
{
    if (!process_heap_destroy_private(hHeap)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

void *WINAPI k32_HeapAlloc(DWORD hHeap, DWORD dwFlags, SIZE_T dwBytes)
{
    Heap *heap = named_heap(hHeap);
    uint32_t address;

    if (heap == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (failed(heap_alloc(heap, dwBytes, block_flags(dwFlags), &address))) {
        return NULL;
    }

    return (void *) (uintptr_t) address;
}

void *WINAPI k32_HeapReAlloc(DWORD hHeap, DWORD dwFlags, void *lpMem, SIZE_T dwBytes)
{
    Heap *heap = named_heap(hHeap);
    uint32_t address;

    if (heap == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (failed(heap_realloc(heap, (uint32_t) (uintptr_t) lpMem, dwBytes, block_flags(dwFlags),
                            &address))) {
        return NULL;
    }

    return (void *) (uintptr_t) address;
}

BOOL WINAPI k32_HeapFree(DWORD hHeap, DWORD dwFlags, void *lpMem)
{
    Heap *heap = named_heap(hHeap);

    (void) dwFlags;

    if (heap == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return failed(heap_free(heap, (uint32_t) (uintptr_t) lpMem)) ? FALSE : TRUE;
}

/*
 * Windows 95 answers 0 for a block it does not know, not the -1 of later
 * Windows, and sizes a fixed Global block through the process heap's handle
 * too (Q17HEAP). Global memory that was never used is not made for this.
 */
SIZE_T WINAPI k32_HeapSize(DWORD hHeap, DWORD dwFlags, const void *lpMem)
{
    Heap *heap = named_heap(hHeap);
    Win32Process *process = process_current();
    uint32_t address = (uint32_t) (uintptr_t) lpMem;
    uint32_t size;

    (void) dwFlags;

    if (heap == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (heap_size(heap, address, &size) == HeapOk) {
        return size;
    }

    GlobalMemory *global = process_global_memory_of(process);

    if (global->ready && heap_size(&global->heap, address, &size) == HeapOk) {
        return size;
    }
    thread_set_last_error(ERROR_INVALID_PARAMETER);

    return 0;
}
