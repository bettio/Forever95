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
#include "w16_local.h"

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static Vm vm;

/* The addresses in the heap's information block, which are Windows 95's, not ours. */
#define KERNEL_EXPAND 0x3AU
#define KERNEL_NOTIFY 0x3EU
#define KERNEL_NOTIFY_SEGMENT 0x40U

/* W1's Q101LMEM: LocalInit(selector, 16, 4095) in a zeroed 4 KiB block. */
static const uint8_t after_init[64] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x11, 0x00, 0x1C, 0x00, 0x0A, 0x00, 0x10, 0x00, 0x4C, 0x00, 0x00, 0x00, 0x11, 0x00, 0x4C, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x10, 0x00, 0x00, 0x00, 0xF4, 0x0F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x90, 0x30, 0x00, 0x00, 0x2D, 0x34,
};

/* Then LocalAlloc(LMEM_FIXED, 32) and LocalAlloc(LMEM_MOVEABLE, 32) with DS that selector. */
static const uint8_t after_allocs[128] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x11, 0x00, 0x1C, 0x00, 0x0A, 0x00, 0x10, 0x00, 0xF8, 0x00, 0x00, 0x00, 0x11, 0x00, 0x4C, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x10, 0x00, 0x00, 0x00, 0xF4, 0x0F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x74, 0x00, 0x7A, 0x00, 0x20, 0x00, 0x90, 0x30, 0x00, 0x00, 0x2D, 0x34,
    0x1F, 0x01, 0x00, 0x00, 0x00, 0x02, 0xEE, 0x0F, 0x4C, 0x48, 0x00, 0x00, 0x1D, 0x00, 0x70, 0x00,
    0x24, 0x00, 0x10, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x4D, 0x00, 0xF8, 0x00, 0x20, 0x00, 0xD2, 0x0F, 0x00, 0x00, 0x7E, 0x00, 0xFF, 0xFF, 0x82, 0x00,
};

static uint16_t segment_of(uint32_t size)
{
    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    w16_global_start(&global, &vm);

    return (uint16_t) (w16_global_alloc(&global, 0x0040, size) + 1U);
}

/* Whether the segment's first @p size bytes are W1's, but for KERNEL's code addresses. */
static bool as_dumped(uint16_t selector, const uint8_t *expected, uint32_t size)
{
    uint8_t bytes[128];
    bool same = cpu_read(&vm, selector, 0, bytes, size);

    for (uint32_t at = 0; same && at < size; at++) {
        bool kernel_word = (at & ~1U) == KERNEL_EXPAND || (at & ~1U) == KERNEL_NOTIFY ||
                           (at & ~1U) == KERNEL_NOTIFY_SEGMENT;

        if (!kernel_word && bytes[at] != expected[at]) {
            same = false;
        }
    }

    return same;
}

/* LocalInit and two blocks in a global block, byte for byte as W1 dumped them. */
static void test_dumped(void)
{
    uint16_t selector = segment_of(4096);

    host_expect("LocalInit", w16_local_init(&vm, selector, 16, 4095));
    host_expect("the heap as W1 dumped it", as_dumped(selector, after_init, sizeof(after_init)));
    host_expect_u32("a fixed block at 50h", w16_local_alloc(&global, selector, 0, 32), 0x0050);
    host_expect_u32("a moveable one's handle 76h",
                    w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 32), 0x0076);
    host_expect("then as W1 dumped it", as_dumped(selector, after_allocs, sizeof(after_allocs)));
    host_expect_u32("the moveable data at FD2h", w16_local_lock(&vm, selector, 0x0076), 0x0FD2);
}

/* DGROUP's heap after a 210h-byte data segment and a 4000h stack, as Q101LMEM's was. */
static void test_dgroup(void)
{
    uint16_t selector = segment_of(0x5220);

    host_expect("LocalInit", w16_local_init(&vm, selector, 0x4220, 0x521F));

    uint16_t info = 0;

    host_expect("its word 6", cpu_read16(&vm, selector, 6, &info));
    host_expect_u32("pLocalHeap 4230h", info, 0x4230);

    uint16_t f1 = w16_local_alloc(&global, selector, 0, 10);
    uint16_t f2 = w16_local_alloc(&global, selector, 0, 10);

    host_expect_u32("f1 4260h", f1, 0x4260);
    host_expect_u32("f2 16 on", f2, 0x4270);
    host_expect_u32("LocalSize 12", w16_local_size(&vm, selector, f1), 12);
    host_expect_u32("no flags", w16_local_flags(&vm, selector, f1), 0);

    uint16_t m1 = w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 10);

    host_expect_u32("a handle 4282h", m1, 0x4282);
    host_expect_u32("locked at 520Ah", w16_local_lock(&vm, selector, m1), 0x520A);
    host_expect_u32("LocalSize 10", w16_local_size(&vm, selector, m1), 10);
    host_expect_u32("one lock", w16_local_flags(&vm, selector, m1), 1);
    host_expect_u32("LocalHandle of its data", w16_local_handle(&vm, selector, 0x520A), m1);
    host_expect("unlocked", !w16_local_unlock(&vm, selector, m1));
    host_expect_u32("no lock left", w16_local_flags(&vm, selector, m1), 0);

    uint16_t m2 = w16_local_realloc(&global, selector, m1, 300, W16_LMEM_MOVEABLE);

    host_expect_u32("the same handle", m2, m1);
    host_expect_u32("moved below the old block", w16_local_lock(&vm, selector, m2), 0x50D6);
    host_expect_u32("LocalSize 302", w16_local_size(&vm, selector, m2), 302);
    host_expect_u32("fixed, 0 bytes: none",
                    w16_local_alloc(&global, selector, W16_LMEM_ZEROINIT, 0), 0);
    host_expect_u32("LocalSize of none", w16_local_size(&vm, selector, 0), 0);

    uint16_t e1 = w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 0);

    host_expect_u32("moveable, 0 bytes: the next handle", e1, 0x4286);
    host_expect_u32("discarded", w16_local_flags(&vm, selector, e1), W16_LMEM_DISCARDED);
    host_expect_u32("f1 freed", w16_local_free(&vm, selector, f1), 0);
    host_expect_u32("m2 freed", w16_local_free(&vm, selector, m2), 0);
    host_expect_u32("none freed", w16_local_free(&vm, selector, 0), 0);
    host_expect_u32("e1 freed", w16_local_free(&vm, selector, e1), 0);
    host_expect_u32("a freed handle is the next one taken",
                    w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 4), e1);
}

/* Freed neighbours join, so the heap's largest block is whole again once everything is freed. */
static void test_coalesced(void)
{
    uint16_t selector = segment_of(4096);
    uint16_t blocks[8];

    host_expect("LocalInit", w16_local_init(&vm, selector, 16, 4095));

    uint16_t whole = w16_local_compact(&vm, selector);

    for (uint32_t at = 0; at < 8; at++) {
        blocks[at] = w16_local_alloc(&global, selector, 0, 40);
    }
    host_expect("smaller with blocks", w16_local_compact(&vm, selector) < whole);
    for (uint32_t at = 0; at < 8; at += 2) {
        (void) w16_local_free(&vm, selector, blocks[at]);
    }
    for (uint32_t at = 1; at < 8; at += 2) {
        (void) w16_local_free(&vm, selector, blocks[at]);
    }
    host_expect_u32("whole again", w16_local_compact(&vm, selector), whole);

    uint16_t items = 0;

    host_expect("items", cpu_read16(&vm, selector, 0x20 + 4, &items));
    host_expect_u32("back to four", items, 4);
}

/* A fixed block grows in place when it can, and moves only when asked to. */
static void test_fixed_realloc(void)
{
    uint16_t selector = segment_of(4096);

    host_expect("LocalInit", w16_local_init(&vm, selector, 16, 4095));

    uint16_t block = w16_local_alloc(&global, selector, 0, 10);
    uint16_t after = w16_local_alloc(&global, selector, 0, 10);

    host_expect("a byte in it", cpu_write(&vm, selector, block, "Q", 1));
    host_expect_u32("within its room", w16_local_realloc(&global, selector, block, 12, 0), block);
    host_expect_u32("not past it unless moveable",
                    w16_local_realloc(&global, selector, block, 40, 0), 0);

    uint16_t moved = w16_local_realloc(&global, selector, block, 40, W16_LMEM_MOVEABLE);
    uint8_t byte = 0;

    host_expect("moved", moved != 0 && moved != block);
    host_expect("its byte came", cpu_read(&vm, selector, moved, &byte, 1) && byte == 'Q');
    host_expect("its neighbour stayed", after == 0x0060);
}

#define BLOCKS 6

/* @p size bytes of a block hold its own mark, or are given it. */
static void mark(uint16_t selector, uint16_t handle, uint16_t size, uint8_t value)
{
    uint16_t data = w16_local_lock(&vm, selector, handle);

    for (uint16_t at = 0; at < size; at++) {
        uint8_t byte = (uint8_t) (value + at);

        (void) cpu_write(&vm, selector, (uint16_t) (data + at), &byte, 1);
    }
    (void) w16_local_unlock(&vm, selector, handle);
}

static bool marked(uint16_t selector, uint16_t handle, uint16_t size, uint8_t value)
{
    uint16_t data = w16_local_lock(&vm, selector, handle);
    bool same = data != 0;

    for (uint16_t at = 0; same && at < size; at++) {
        uint8_t byte = 0;

        same = cpu_read(&vm, selector, (uint16_t) (data + at), &byte, 1) &&
               byte == (uint8_t) (value + at);
    }
    (void) w16_local_unlock(&vm, selector, handle);

    return same;
}

static uint16_t place(uint16_t selector, uint16_t handle)
{
    uint16_t data = 0;

    (void) cpu_read16(&vm, selector, handle, &data);

    return data;
}

/* Six moveable blocks in a heap of 2 KB, each marked with its number. */
static uint16_t six_blocks(const uint16_t *sizes, uint16_t *blocks)
{
    uint16_t selector = segment_of(0x800);

    host_expect("LocalInit", w16_local_init(&vm, selector, 0x10, 0x7FF));
    for (uint32_t at = 0; at < BLOCKS; at++) {
        blocks[at] = w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, sizes[at]);
        mark(selector, blocks[at], sizes[at], (uint8_t) (0x11U * at));
    }

    return selector;
}

static uint32_t segment_size(uint16_t selector)
{
    return w16_global_size(&global, (uint16_t) w16_global_handle(&global, selector));
}

/* The blocks moved together as W16LGROW's were on Windows 95, their bytes with them. */
static void test_gathered(void)
{
    static const uint16_t sizes[BLOCKS] = {0x100, 0x80, 0x40, 0x90, 0xF0, 0x60};
    uint16_t blocks[BLOCKS];
    uint16_t selector = six_blocks(sizes, blocks);

    (void) w16_local_free(&vm, selector, blocks[3]);
    host_expect_u32("room for the largest", w16_local_compact(&vm, selector), 0x03E2);
    host_expect_u32("the third stays", place(selector, blocks[2]), 0x0622);
    host_expect_u32("the fifth slides up", place(selector, blocks[4]), 0x052A);
    host_expect_u32("the sixth after it", place(selector, blocks[5]), 0x04C2);

    (void) w16_local_free(&vm, selector, blocks[0]);
    (void) w16_local_lock(&vm, selector, blocks[1]);
    host_expect_u32("room above a locked block filled", w16_local_compact(&vm, selector), 0x04DA);
    host_expect_u32("the locked one stays", place(selector, blocks[1]), 0x066A);
    host_expect_u32("the largest that fits goes there", place(selector, blocks[4]), 0x0702);
    for (uint32_t at = 1; at < BLOCKS; at++) {
        host_expect("a block's bytes went with it",
                    at == 3 || marked(selector, blocks[at], sizes[at], (uint8_t) (0x11U * at)));
    }
}

/* A block enlarged where making room moves the block itself. */
static void test_moved_realloc(void)
{
    static const uint16_t sizes[BLOCKS] = {0x100, 0x100, 0x100, 0x100, 0x100, 0x100};
    uint16_t blocks[BLOCKS];
    uint16_t selector = six_blocks(sizes, blocks);

    (void) w16_local_free(&vm, selector, blocks[0]);
    (void) w16_local_free(&vm, selector, blocks[2]);
    host_expect_u32("the same handle",
                    w16_local_realloc(&global, selector, blocks[1], 0x200, W16_LMEM_MOVEABLE),
                    blocks[1]);
    host_expect_u32("no larger a segment", segment_size(selector), 0x800);
    host_expect("its bytes", marked(selector, blocks[1], 0x100, 0x11));
    host_expect("the others'", marked(selector, blocks[3], 0x100, 0x33) &&
                                   marked(selector, blocks[4], 0x100, 0x44) &&
                                   marked(selector, blocks[5], 0x100, 0x55));
}

/* The segment grown when no block fits, by what W16LGROW's grew on Windows 95. */
static void test_grown(void)
{
    static const uint16_t sizes[BLOCKS] = {0x100, 0x100, 0x100, 0x100, 0x100, 0x100};
    uint16_t blocks[BLOCKS];
    uint16_t selector = six_blocks(sizes, blocks);

    (void) w16_local_free(&vm, selector, blocks[1]);
    (void) w16_local_free(&vm, selector, blocks[3]);

    uint16_t large = w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 0x400);

    host_expect_u32("the segment", segment_size(selector), 0xE20);
    host_expect_u32("the block at its top", place(selector, large), 0x0A12);
    host_expect("another's bytes", marked(selector, blocks[5], 0x100, 0x55));

    selector = six_blocks(sizes, blocks);
    (void) w16_local_free(&vm, selector, blocks[0]);
    (void) w16_local_free(&vm, selector, blocks[2]);
    (void) w16_local_free(&vm, selector, blocks[4]);
    (void) w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE | W16_LMEM_NOCOMPACT, 0x180);
    host_expect_u32("told to move none, it grows", segment_size(selector), 0xBA0);
    host_expect_u32("and moved none", place(selector, blocks[1]), 0x05EA);

    host_expect_u32("more than 64 KB: none",
                    w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 0xFF00), 0);
    host_expect_u32("and as large as before", segment_size(selector), 0xBA0);
}

/* The arenas in their order, each naming the one before it, as many as the heap says there are. */
static bool is_whole(uint16_t selector)
{
    uint16_t info = place(selector, 6);
    uint16_t at = place(selector, (uint16_t) (info + 6));
    uint16_t last = place(selector, (uint16_t) (info + 0x0A));
    uint16_t items = 1;

    while (at != last) {
        uint16_t next = place(selector, (uint16_t) (at + 2));

        if (next <= at || (place(selector, next) & ~3U) != at) {
            return false;
        }
        at = next;
        items++;
    }

    return items == place(selector, (uint16_t) (info + 4));
}

/* Blocks of a byte have room for what a free arena keeps, so freeing them harms no neighbour. */
static void test_least(void)
{
    uint16_t selector = segment_of(0x800);
    uint16_t blocks[12];

    host_expect("LocalInit", w16_local_init(&vm, selector, 0x10, 0x7FF));
    for (uint32_t at = 0; at < 12; at++) {
        blocks[at] = w16_local_alloc(&global, selector, (at & 1U) != 0 ? W16_LMEM_MOVEABLE : 0U, 1);
    }
    host_expect_u32("a fixed one has 8 bytes", w16_local_size(&vm, selector, blocks[0]), 8);
    host_expect_u32("a moveable one 6", w16_local_size(&vm, selector, blocks[1]), 6);
    for (uint32_t at = 0; at < 12; at++) {
        (void) w16_local_free(&vm, selector, blocks[(at * 5U) % 12U]);
        host_expect("whole", is_whole(selector));
    }
}

/* LocalReAlloc as W16LGROW's was answered on Windows 95. */
static void test_resized(void)
{
    static const uint16_t sizes[BLOCKS] = {100, 100, 100, 100, 100, 100};
    uint16_t blocks[BLOCKS];
    uint16_t selector = six_blocks(sizes, blocks);
    uint16_t lies = place(selector, blocks[1]);

    (void) w16_local_free(&vm, selector, blocks[0]);
    host_expect_u32("larger where it lies",
                    w16_local_realloc(&global, selector, blocks[1], 150, W16_LMEM_MOVEABLE),
                    blocks[1]);
    host_expect_u32("into the room after it", place(selector, blocks[1]), lies);
    host_expect("its bytes", marked(selector, blocks[1], 100, 0x11) && is_whole(selector));
    host_expect_u32("smaller gives room back",
                    w16_local_realloc(&global, selector, blocks[1], 20, W16_LMEM_MOVEABLE),
                    blocks[1]);
    host_expect_u32("22 bytes left", w16_local_size(&vm, selector, blocks[1]), 22);
    host_expect("whole", is_whole(selector));

    (void) w16_local_lock(&vm, selector, blocks[3]);
    host_expect_u32("a locked one stays",
                    w16_local_realloc(&global, selector, blocks[3], 300, W16_LMEM_ZEROINIT), 0);
    host_expect_u32("unless it is told to move",
                    w16_local_realloc(&global, selector, blocks[3], 300, W16_LMEM_MOVEABLE),
                    blocks[3]);
    host_expect("its bytes moved", place(selector, blocks[3]) != 0 && is_whole(selector));

    host_expect_u32("no bytes: discarded",
                    w16_local_realloc(&global, selector, blocks[4], 0, W16_LMEM_MOVEABLE),
                    blocks[4]);
    host_expect_u32("with no data", place(selector, blocks[4]), 0);
    host_expect_u32("its flag", w16_local_flags(&vm, selector, blocks[4]), W16_LMEM_DISCARDED);
    host_expect_u32("and taken up again",
                    w16_local_realloc(&global, selector, blocks[4], 10, W16_LMEM_MOVEABLE),
                    blocks[4]);
    host_expect_u32("no longer so", w16_local_flags(&vm, selector, blocks[4]), 0);
    host_expect("whole at the end", is_whole(selector));
}

/* A handle freed twice: the second time it names nothing, and the heap stays as it was. */
static void test_freed_twice(void)
{
    uint16_t selector = segment_of(0x800);
    uint16_t first;
    uint16_t second;

    host_expect("LocalInit", w16_local_init(&vm, selector, 0x10, 0x7FF));
    first = w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 40);
    second = w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 20);
    host_expect_u32("freed", w16_local_free(&vm, selector, first), 0);
    host_expect_u32("no size", w16_local_size(&vm, selector, first), 0);
    host_expect_u32("no address", w16_local_lock(&vm, selector, first), 0);
    host_expect_u32("no flags", w16_local_flags(&vm, selector, first), 0);
    host_expect_u32("not made larger",
                    w16_local_realloc(&global, selector, first, 60, W16_LMEM_MOVEABLE), 0);
    host_expect_u32("freed again", w16_local_free(&vm, selector, first), 0);
    host_expect("whole", is_whole(selector));
    host_expect_u32("the other is there", w16_local_size(&vm, selector, second), 22);
    host_expect("used again once",
                w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 40) == first &&
                    w16_local_alloc(&global, selector, W16_LMEM_MOVEABLE, 40) != first);
}

void test_w16_local(void)
{
    test_dumped();
    test_dgroup();
    test_coalesced();
    test_fixed_realloc();
    test_gathered();
    test_moved_realloc();
    test_grown();
    test_least();
    test_resized();
    test_freed_twice();
}
