/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* KERNEL's heap calls, over the task's global heap (global.c) and its modules' local heaps. */

#include "w16_handlers.h"

#include "w16_local.h"

#define SEGMENT_OF_CALLER 0xFFFFU
/* The locks that GlobalFlags counts. */
#define LOCKS_MASK 0xFFU

/* GlobalDOSAlloc's nominal first megabyte: its first paragraph, and the one it cannot reach. */
#define DOS_PARAGRAPH_FIRST 0x2000U
#define DOS_PARAGRAPH_END 0xA000U

/* GlobalAlloc(wFlags, dwBytes): a handle, 0 when there is no memory. */
cpu_next_t k16_GlobalAlloc(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               w16_global_alloc(host->global, w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* GlobalReAlloc(hMem, dwBytes, wFlags): the block's handle, a new one if it moved, or 0. */
cpu_next_t k16_GlobalReAlloc(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_global_realloc(host->global, w16_arg16(host, regs, 6),
                                        w16_arg32(host, regs, 2), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* GlobalFree(hMem): 0, or the handle when it names no block. */
cpu_next_t k16_GlobalFree(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_global_free(host->global, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* An icon's handle is a block to a program that locks it (iconmem16.c). */
uint16_t w16_block_of(W16Host *host, uint16_t handle)
{
    uint16_t icon = 0;

    if (host->icon_block != NULL && w16_global_size(host->global, handle) == 0) {
        icon = host->icon_block(host, handle);
    }

    return icon != 0 ? icon : handle;
}

/* GlobalLock(hMem): the block's first byte, its selector:0, or NULL. */
cpu_next_t k16_GlobalLock(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs,
                  w16_global_lock(host->global, w16_block_of(host, w16_arg16(host, regs, 0))));

    return CpuGoOn;
}

/* GlobalUnlock(hMem): whether the block is still locked. */
cpu_next_t k16_GlobalUnlock(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_global_unlock(host->global, w16_block_of(host, w16_arg16(host, regs, 0)))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

cpu_next_t k16_GlobalFix(W16Host *host, GuestRegs *regs)
{
    w16_global_fix(host->global, w16_arg16(host, regs, 0), true);

    return CpuGoOn;
}

cpu_next_t k16_GlobalUnfix(W16Host *host, GuestRegs *regs)
{
    w16_global_fix(host->global, w16_arg16(host, regs, 0), false);

    return CpuGoOn;
}

/* GlobalWire(hMem): the block's address, held as GlobalFix holds it: nothing moves here, so none
 * need go low in memory. */
cpu_next_t k16_GlobalWire(W16Host *host, GuestRegs *regs)
{
    uint16_t block = w16_arg16(host, regs, 0);
    uint32_t selector = w16_global_handle(host->global, block) >> 16;

    w16_global_fix(host->global, block, true);
    w16_set_dx_ax(regs, selector << 16);

    return CpuGoOn;
}

/* GlobalUnWire(hMem): -1 once nothing holds the block any more, else 0 (run.w16_wired). */
cpu_next_t k16_GlobalUnWire(W16Host *host, GuestRegs *regs)
{
    uint16_t block = w16_arg16(host, regs, 0);
    bool there = w16_global_handle(host->global, block) != 0;

    w16_global_fix(host->global, block, false);
    w16_set_ax(regs,
               there && (w16_global_flags(host->global, block) & LOCKS_MASK) == 0 ? 0xFFFFU : 0U);

    return CpuGoOn;
}

/* GlobalSize(hMem): its bytes, rounded as the heap rounds them. */
cpu_next_t k16_GlobalSize(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs,
                  w16_global_size(host->global, w16_block_of(host, w16_arg16(host, regs, 0))));

    return CpuGoOn;
}

/* GlobalHandle(wMem): the block's selector and handle, DX:AX. */
cpu_next_t k16_GlobalHandle(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, w16_global_handle(host->global, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/*
 * GlobalDOSAlloc(dwBytes): a fixed block, its selector in the low word and
 * its paragraph in the first megabyte in the high word, or 0. A task here
 * has no first megabyte, real mode or DPMI to reach one through, so the
 * paragraph is nominal: handed out from 2000h up, never twice, as if from
 * free conventional memory, failing at A000h (PROVISIONAL: B8 measures
 * Windows 95's answers).
 */
cpu_next_t k16_GlobalDOSAlloc(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg32(host, regs, 0);
    uint32_t paragraphs = (size + 15U) >> 4;
    uint32_t next = host->dos_paragraph != 0 ? host->dos_paragraph : DOS_PARAGRAPH_FIRST;
    uint16_t handle = 0;

    if (size != 0 && paragraphs <= DOS_PARAGRAPH_END - next) {
        handle = w16_global_alloc(host->global, 0, size);
    }
    if (handle == 0) {
        w16_set_dx_ax(regs, 0);
        return CpuGoOn;
    }
    w16_set_dx_ax(regs, (next << 16) | w16_global_selector(handle));
    host->dos_paragraph = (uint16_t) (next + paragraphs);

    return CpuGoOn;
}

/* GlobalDOSFree(uSelector): 0, or the selector when it names no block. */
cpu_next_t k16_GlobalDOSFree(W16Host *host, GuestRegs *regs)
{
    uint16_t selector = w16_arg16(host, regs, 0);

    w16_set_ax(regs, w16_global_free(host->global, selector) == 0 ? 0 : selector);

    return CpuGoOn;
}

/* GlobalFlags(hMem): discardable and discarded, and a discardable block's lock count. */
cpu_next_t k16_GlobalFlags(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_global_flags(host->global, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* The segment LockSegment and UnlockSegment name: -1 for the caller's data segment. */
static uint16_t segment_named(const GuestRegs *regs, uint16_t segment)
{
    return segment == SEGMENT_OF_CALLER ? regs->ds : segment;
}

/* LockSegment(wSegment): the segment's handle, locked as GlobalLock locks it. */
cpu_next_t k16_LockSegment(W16Host *host, GuestRegs *regs)
{
    uint32_t handle =
        w16_global_handle(host->global, segment_named(regs, w16_arg16(host, regs, 0)));

    (void) w16_global_lock(host->global, (uint16_t) handle);
    w16_set_ax(regs, (uint16_t) handle);

    return CpuGoOn;
}

/* UnlockSegment(wSegment). */
cpu_next_t k16_UnlockSegment(W16Host *host, GuestRegs *regs)
{
    uint32_t handle =
        w16_global_handle(host->global, segment_named(regs, w16_arg16(host, regs, 0)));

    (void) w16_global_unlock(host->global, (uint16_t) handle);

    return CpuGoOn;
}

/*
 * GlobalCompact(dwMinFree) and GetFreeSpace(wFlags): what the system says is
 * free, as the largest block a task could get (PROVISIONAL: B8 compares
 * Windows 95's answers with GlobalMemoryStatus's).
 */
cpu_next_t k16_GlobalCompact(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, host->os->free_memory(host->os_context));

    return CpuGoOn;
}

cpu_next_t k16_GetFreeSpace(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, host->os->free_memory(host->os_context));

    return CpuGoOn;
}

/* The local heap a call names: the one in the caller's data segment. */
static uint16_t heap_of(const GuestRegs *regs)
{
    return regs->ds;
}

/* LocalInit(wSegment, pStart, pEnd): a heap in the segment, the caller's for 0. */
cpu_next_t k16_LocalInit(W16Host *host, GuestRegs *regs)
{
    uint16_t segment = w16_arg16(host, regs, 4) != 0 ? w16_arg16(host, regs, 4) : regs->ds;
    uint16_t start = w16_arg16(host, regs, 2);
    uint16_t end = w16_arg16(host, regs, 0);

    /*
     * Start 0, as LIBENTRY.ASM asks: the heap the loader made room for in a
     * module's data segment, after its data (PROVISIONAL).
     */
    for (uint32_t at = 0; start == 0 && at < host->library_count; at++) {
        const W16Library *library = host->libraries[at];

        if (library->used && library->loaded.dgroup == segment) {
            start = library->loaded.heap_start;
            end = library->loaded.heap_end;
        }
    }
    w16_set_ax(regs, w16_local_init(host->vm, segment, start, end) ? 1U : 0U);

    return CpuGoOn;
}

/* LocalAlloc(wFlags, wBytes): a fixed block's address or a moveable one's handle, or 0. */
cpu_next_t k16_LocalAlloc(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_alloc(host->global, heap_of(regs), w16_arg16(host, regs, 2),
                                     w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalReAlloc(hMem, wBytes, wFlags). */
cpu_next_t k16_LocalReAlloc(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_realloc(host->global, heap_of(regs), w16_arg16(host, regs, 4),
                                       w16_arg16(host, regs, 2), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalFree(hMem): 0, or the handle when it names no block. */
cpu_next_t k16_LocalFree(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_free(host->vm, heap_of(regs), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalLock(hMem): the block's address in the segment, 0 for none. */
cpu_next_t k16_LocalLock(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_lock(host->vm, heap_of(regs), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalUnlock(hMem): whether the block is still locked. */
cpu_next_t k16_LocalUnlock(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_unlock(host->vm, heap_of(regs), w16_arg16(host, regs, 0)) ? 1U : 0U);

    return CpuGoOn;
}

/* LocalSize(hMem). */
cpu_next_t k16_LocalSize(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_size(host->vm, heap_of(regs), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalHandle(wMem): the handle of the block at an address. */
cpu_next_t k16_LocalHandle(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_handle(host->vm, heap_of(regs), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalFlags(hMem): discarded, and the lock count. */
cpu_next_t k16_LocalFlags(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_flags(host->vm, heap_of(regs), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* LocalCompact(wMinFree): whatever is asked for, the whole heap is gathered. */
cpu_next_t k16_LocalCompact(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_local_compact(host->vm, heap_of(regs)));

    return CpuGoOn;
}

/* LocalShrink(hSeg, cbSize): the heap's size, which stays: only a need for memory makes one
 * smaller. */
cpu_next_t k16_LocalShrink(W16Host *host, GuestRegs *regs)
{
    uint16_t segment = w16_arg16(host, regs, 2);

    w16_set_ax(regs, w16_local_span(host->vm,
                                    segment != 0 ? w16_global_selector(segment) : heap_of(regs)));

    return CpuGoOn;
}
