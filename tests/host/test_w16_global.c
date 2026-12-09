/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_global.h"

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static Vm vm;

static void start(void)
{
    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    w16_global_start(&global, &vm);
}

/* The last offset @p selector reaches, as LSL reads it whole. */
static uint32_t limit_of(uint16_t selector)
{
    CpuDescriptor descriptor = {0, 0};
    uint32_t limit;

    if (!cpu_segment_get(&vm, selector, &descriptor) || (descriptor.high & 0x8000U) == 0) {
        return 0xFFFFFFFFU;
    }
    limit = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000U);

    return (descriptor.high & 0x00800000U) != 0 ? (limit << 12) | 0xFFFU : limit;
}

/* GMEM_FIXED 16 bytes, as W1's first: handle the selector minus one, 32 bytes, one selector. */
static void test_small(void)
{
    start();

    uint16_t handle = w16_global_alloc(&global, 0, 16);
    uint16_t selector = (uint16_t) (handle + 1U);

    host_expect("made", handle != 0);
    host_expect_u32("the handle is the selector minus one", handle & 7U, 6);
    host_expect_u32("locked at selector:0", w16_global_lock(&global, handle),
                    (uint32_t) selector << 16);
    host_expect_u32("32 bytes", w16_global_size(&global, handle), 0x20);
    host_expect_u32("no flags", w16_global_flags(&global, handle), 0);
    host_expect_u32("GlobalHandle: selector high, handle low", w16_global_handle(&global, selector),
                    ((uint32_t) selector << 16) | handle);
    host_expect_u32("its limit 1Fh", limit_of(selector), 0x1F);
    host_expect("unlocked answers FALSE", !w16_global_unlock(&global, handle));
    host_expect_u32("grown in place", w16_global_realloc(&global, handle, 16 + 4000, 2), handle);
    host_expect_u32("to FC0h", w16_global_size(&global, handle), 0xFC0);
    host_expect_u32("its limit too", limit_of(selector), 0xFBF);
    host_expect_u32("freed", w16_global_free(&global, handle), 0);
    host_expect_u32("not twice", w16_global_free(&global, handle), handle);
    host_expect_u32("its selector cleared", limit_of(selector), 0xFFFFFFFFU);

    host_expect_u32("100 bytes are 80h",
                    w16_global_size(&global, w16_global_alloc(&global, 0x40, 100)), 0x80);
    host_expect_u32("1 byte is 20h", w16_global_size(&global, w16_global_alloc(&global, 0x42, 1)),
                    0x20);
}

/* A discardable block counts its locks, which GlobalFlags shows; no other block does. */
static void test_locks(void)
{
    start();

    uint16_t handle = w16_global_alloc(&global, W16_GMEM_MOVEABLE | W16_GMEM_DISCARDABLE, 16);
    uint16_t fixed = w16_global_alloc(&global, 0, 16);

    host_expect("locked", w16_global_lock(&global, handle) != 0);
    host_expect_u32("discardable, one lock", w16_global_flags(&global, handle), 0x0101);
    host_expect("locked again", w16_global_lock(&global, handle) != 0);
    host_expect("still locked after one unlock", w16_global_unlock(&global, handle));
    host_expect("not after the second", !w16_global_unlock(&global, handle));
    host_expect_u32("discardable, no lock", w16_global_flags(&global, handle), 0x0100);
    host_expect("a fixed block locked", w16_global_lock(&global, fixed) != 0);
    host_expect_u32("shows nothing", w16_global_flags(&global, fixed), 0);
    host_expect_u32("made not discardable", w16_global_realloc(&global, handle, 0, W16_GMEM_MODIFY),
                    handle);
    host_expect_u32("flags then", w16_global_flags(&global, handle), 0);
}

/* Size 0, moveable: a handle and no memory, discarded, until a reallocation gives it some. */
static void test_discarded(void)
{
    start();

    uint16_t handle = w16_global_alloc(&global, W16_GMEM_MOVEABLE, 0);
    uint16_t selector = (uint16_t) (handle + 1U);

    host_expect("a handle", handle != 0);
    host_expect_u32("locks to NULL", w16_global_lock(&global, handle), 0);
    host_expect_u32("discarded", w16_global_flags(&global, handle), W16_GMEM_DISCARDED);
    host_expect_u32("no size", w16_global_size(&global, handle), 0);
    host_expect_u32("GlobalHandle of its selector 0", w16_global_handle(&global, selector), 0);
    host_expect_u32("memory, same handle", w16_global_realloc(&global, handle, 4000, 2), handle);
    host_expect_u32("FA0h", w16_global_size(&global, handle), 0xFA0);
    host_expect_u32("locked now", w16_global_lock(&global, handle), (uint32_t) selector << 16);
    host_expect_u32("no longer discarded", w16_global_flags(&global, handle), 0);
}

/* Past 64 KiB: consecutive selectors, each reaching the rest of the block (W1 §3). */
static void test_huge(void)
{
    start();

    uint16_t handle = w16_global_alloc(&global, W16_GMEM_MOVEABLE, 100000);
    uint16_t selector = (uint16_t) (handle + 1U);

    host_expect("100,000 bytes", handle != 0);
    host_expect_u32("the first selector reaches all of it", limit_of(selector), 0x1869F);
    host_expect_u32("the next, 8 on, the rest", limit_of((uint16_t) (selector + 8)), 0x869F);
    host_expect_u32("104,000 keeps two: the same handle",
                    w16_global_realloc(&global, handle, 104000, 2), handle);
    host_expect_u32("19640h", w16_global_size(&global, handle), 0x19640);
    host_expect_u32("the second's limit grown", limit_of((uint16_t) (selector + 8)), 0x963F);

    uint16_t three = w16_global_alloc(&global, 0, 0x30000);
    uint16_t first = (uint16_t) (three + 1U);

    host_expect_u32("three tiles", limit_of(first), 0x2FFFF);
    host_expect_u32("the second", limit_of((uint16_t) (first + 8)), 0x1FFFF);
    host_expect_u32("the third", limit_of((uint16_t) (first + 16)), 0xFFFF);
}

/* A block that needs more selectors moves: a new handle, its bytes with it, the old one gone. */
static void test_moved(void)
{
    start();

    uint16_t handle = w16_global_alloc(&global, 0, 0x10000);
    W16GlobalBlock *block = w16_global_block(&global, handle);
    uint8_t byte = 0;

    host_expect("64 KiB", block != NULL);
    host_expect_u32("one selector", block != NULL ? block->tiles : 0, 1);
    host_expect("a mark at its start", cpu_write(&vm, (uint16_t) (handle + 1U), 0, "W", 1));
    host_expect("and at its end", cpu_write(&vm, (uint16_t) (handle + 1U), 0xFFFF, "Z", 1));

    uint16_t moved = w16_global_realloc(&global, handle, 0x10000 + 4000, 2);

    host_expect("moved: a new handle", moved != 0 && moved != handle);
    host_expect_u32("10FA0h", w16_global_size(&global, moved), 0x10FA0);
    host_expect_u32("its second selector", limit_of((uint16_t) (moved + 9U)), 0x0F9F);
    host_expect("the old handle gone", w16_global_block(&global, handle) == NULL);
    host_expect("the first byte came",
                cpu_read(&vm, (uint16_t) (moved + 1U), 0, &byte, 1) && byte == 'W');
    host_expect("the last too",
                cpu_read(&vm, (uint16_t) (moved + 1U), 0xFFFF, &byte, 1) && byte == 'Z');
    host_expect("a reallocation to 0 refused", w16_global_realloc(&global, moved, 0, 2) == 0);
    host_expect("one past the largest refused",
                w16_global_alloc(&global, 0, W16_GLOBAL_SIZE_MAX + 1U) == 0);
}

/* GMEM_ZEROINIT on a block grown back: the bytes it had dropped read 0. */
static void test_zeroed(void)
{
    start();

    uint16_t handle = w16_global_alloc(&global, 0, 0x100);
    uint8_t byte = 0xFF;

    host_expect("a byte at 80h", cpu_write(&vm, (uint16_t) (handle + 1U), 0x80, "X", 1));
    host_expect_u32("shrunk", w16_global_realloc(&global, handle, 0x40, 2), handle);
    host_expect_u32("grown again, zeroed", w16_global_realloc(&global, handle, 0x100, 0x42),
                    handle);
    host_expect("the byte reads 0",
                cpu_read(&vm, (uint16_t) (handle + 1U), 0x80, &byte, 1) && byte == 0);
}

void test_w16_global(void)
{
    test_small();
    test_locks();
    test_discarded();
    test_huge();
    test_moved();
    test_zeroed();
}
