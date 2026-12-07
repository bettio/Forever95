/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "global_memory.h"
#include "heap.h"

#include <string.h>

/*
 * A program's arena in miniature: WINDOW_SIZE bytes from WINDOW_BASE, reserved
 * lowest fit in 64 KiB steps, readable and writable only where committed. An
 * access anywhere else is refused and counted, so a heap that ever walks
 * outside what it committed shows up as a count, not as a crash.
 */
#define WINDOW_BASE 0x00410000U
#define WINDOW_SIZE (8U * 1024U * 1024U)
#define WINDOW_PAGES (WINDOW_SIZE / HEAP_PAGE_SIZE)

typedef struct
{
    uint8_t bytes[WINDOW_SIZE];
    bool committed[WINDOW_PAGES];
    uint32_t next_reserve;
    uint32_t refused;
    uint32_t commits;
    uint32_t releases;
} Window;

static Window window;

static bool usable(uint32_t address, uint32_t size)
{
    if (address < WINDOW_BASE || size > WINDOW_SIZE || address - WINDOW_BASE > WINDOW_SIZE - size) {
        return false;
    }
    for (uint32_t at = address; at < address + size; at++) {
        if (!window.committed[(at - WINDOW_BASE) / HEAP_PAGE_SIZE]) {
            return false;
        }
    }

    return true;
}

static bool window_read(void *context, uint32_t address, void *buffer, uint32_t size)
{
    (void) context;

    if (!usable(address, size)) {
        window.refused++;
        return false;
    }
    memcpy(buffer, &window.bytes[address - WINDOW_BASE], size);

    return true;
}

static bool window_write(void *context, uint32_t address, const void *buffer, uint32_t size)
{
    (void) context;

    if (!usable(address, size)) {
        window.refused++;
        return false;
    }
    memcpy(&window.bytes[address - WINDOW_BASE], buffer, size);

    return true;
}

static bool window_commit(void *context, uint32_t address, uint32_t size)
{
    (void) context;

    if ((address % HEAP_PAGE_SIZE) != 0 || (size % HEAP_PAGE_SIZE) != 0 || address < WINDOW_BASE ||
        address - WINDOW_BASE + size > WINDOW_SIZE) {
        window.refused++;
        return false;
    }
    for (uint32_t page = 0; page < size / HEAP_PAGE_SIZE; page++) {
        window.committed[(address - WINDOW_BASE) / HEAP_PAGE_SIZE + page] = true;
    }
    window.commits++;

    return true;
}

static bool window_reserve(void *context, uint32_t size, uint32_t *base_out)
{
    (void) context;

    if (size > WINDOW_BASE + WINDOW_SIZE - window.next_reserve) {
        return false;
    }
    *base_out = window.next_reserve;
    window.next_reserve += size;

    return true;
}

/* Counted only: what a released reservation held is never looked at again. */
static void window_release(void *context, uint32_t base)
{
    (void) context;
    (void) base;

    window.releases++;
}

static const HeapMemory window_memory = {NULL,          window_read,    window_write,
                                         window_commit, window_reserve, window_release};

static Heap heap;

static uint32_t reset(uint32_t reserve)
{
    uint32_t base = 0;

    memset(&window, 0xCD, sizeof(window.bytes));
    memset(window.committed, 0, sizeof(window.committed));
    window.next_reserve = WINDOW_BASE;
    window.refused = 0;
    window.commits = 0;
    window.releases = 0;

    host_expect("created", heap_create(&heap, &window_memory, reserve, 0x1000, &base));

    return base;
}

static uint32_t word_at(uint32_t address)
{
    uint32_t word;

    memcpy(&word, &window.bytes[address - WINDOW_BASE], sizeof(word));

    return word;
}

static void put_word(uint32_t address, uint32_t word)
{
    memcpy(&window.bytes[address - WINDOW_BASE], &word, sizeof(word));
}

static uint32_t alloc(uint32_t size)
{
    uint32_t address = 0;

    host_expect_u32("allocated", heap_alloc(&heap, size, 0, &address), HeapOk);

    return address;
}

static uint32_t size_of(uint32_t address)
{
    uint32_t size = 0;

    host_expect_u32("sized", heap_size(&heap, address, &size), HeapOk);

    return size;
}

/* Q17HEAP's first allocations: the spacing and the sizes Windows 95 gave. */
static void test_layout(void)
{
    uint32_t base = reset(0x110000);
    static const uint32_t sizes[] = {1, 7, 8, 16, 100, 0, 3};
    static const uint32_t gaps[] = {0, 0x10, 0x10, 0x10, 0x14, 0x68, 0x10};
    static const uint32_t usable_sizes[] = {12, 12, 12, 16, 100, 12, 12};
    uint32_t previous = 0;

    host_expect_u32("the heap is named by its base", base, WINDOW_BASE);
    host_expect_u32("one page committed", window.commits, 1);

    for (uint32_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        uint32_t address = alloc(sizes[i]);

        if (i == 0) {
            host_expect_u32("the first body", address, base + HEAP_FIRST_BLOCK_OFFSET + 4);
        } else {
            host_expect_u32("the spacing", address - previous, gaps[i]);
        }
        host_expect_u32("4-byte aligned", address & 3U, 0);
        host_expect_u32("the size", size_of(address), usable_sizes[i]);
        host_expect_u32("the header", word_at(address - 4), HEAP_TAG_USED | (usable_sizes[i] + 4));
        previous = address;
    }
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_reuse_and_merge(void)
{
    reset(0x110000);

    uint32_t a = alloc(64);
    uint32_t b = alloc(64);
    uint32_t c = alloc(64);

    host_expect_u32("b freed", heap_free(&heap, b), HeapOk);
    host_expect_u32("b's header says free", word_at(b - 4) & HEAP_TAG_MASK, HEAP_TAG_FREE);
    host_expect_u32("the same size takes b again", alloc(64), b);
    host_expect_u32("b freed again", heap_free(&heap, b), HeapOk);

    host_expect_u32("a freed", heap_free(&heap, a), HeapOk);
    host_expect_u32("a and b merge for twice the size", alloc(128), a);
    host_expect_u32("the merged block freed", heap_free(&heap, a), HeapOk);
    host_expect_u32("a smaller one takes the front", alloc(16), a);
    host_expect_u32("the rest of the hole comes next", alloc(16), a + 20);

    host_expect_u32("c still there", size_of(c), 64);
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_top(void)
{
    uint32_t base = reset(0x110000);
    uint32_t first = base + HEAP_FIRST_BLOCK_OFFSET + 4;

    uint32_t a = alloc(32);
    uint32_t b = alloc(32);

    host_expect_u32("the last block freed", heap_free(&heap, b), HeapOk);
    host_expect("gone from the heap", !heap_contains(&heap, b));
    host_expect_u32("freed twice", heap_free(&heap, b), HeapInvalidBlock);
    host_expect_u32("a larger block takes its place", alloc(200), b);
    host_expect_u32("a freed", heap_free(&heap, a), HeapOk);

    /* A free block at the top counts as the top when the walk reaches it. */
    host_expect_u32("b freed", heap_free(&heap, b), HeapOk);
    host_expect_u32("everything back from the start", alloc(8), first);
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_refusals(void)
{
    uint32_t base = reset(0x110000);
    uint32_t a = alloc(32);
    uint32_t b = alloc(32);
    uint32_t size;

    host_expect_u32("NULL", heap_free(&heap, 0), HeapInvalidBlock);
    host_expect_u32("outside every segment", heap_free(&heap, 0x00100000), HeapInvalidBlock);
    host_expect_u32("the heap's own base", heap_free(&heap, base), HeapInvalidBlock);
    host_expect_u32("misaligned", heap_size(&heap, a + 1, &size), HeapInvalidBlock);
    host_expect_u32("inside a body", heap_size(&heap, a + 8, &size), HeapInvalidBlock);
    host_expect_u32("past the top", heap_size(&heap, b + 64, &size), HeapInvalidBlock);

    put_word(b - 4, 0);
    host_expect_u32("a zeroed header", heap_free(&heap, b), HeapInvalidBlock);
    put_word(b - 4, HEAP_TAG_USED | 0x100000);
    host_expect_u32("a length past the top", heap_free(&heap, b), HeapInvalidBlock);
    put_word(b - 4, HEAP_TAG_USED | 0x16);
    host_expect_u32("a length not in words", heap_free(&heap, b), HeapInvalidBlock);

    uint32_t out;
    host_expect_u32("too large ever to fit", heap_alloc(&heap, 0x7FFFFFF0, 0, &out), HeapNoMemory);
    host_expect_u32("nothing refused", window.refused, 0);
}

static bool holds(uint32_t address, uint32_t size, uint8_t value)
{
    for (uint32_t i = 0; i < size; i++) {
        if (window.bytes[address - WINDOW_BASE + i] != value) {
            return false;
        }
    }

    return true;
}

static void test_realloc(void)
{
    reset(0x110000);

    uint32_t block = alloc(100);
    uint32_t next = alloc(16);
    uint32_t out = 0;

    memset(&window.bytes[block - WINDOW_BASE], 0x5C, 100);

    host_expect_u32("blocked, in place only",
                    heap_realloc(&heap, block, 200, HEAP_BLOCK_IN_PLACE, &out), HeapNotInPlace);
    host_expect_u32("blocked, allowed to move",
                    heap_realloc(&heap, block, 200, HEAP_BLOCK_ZERO, &out), HeapOk);
    host_expect("moved", out != block);
    host_expect("the body kept", holds(out, 100, 0x5C));
    host_expect("the gain cleared", holds(out + 100, 100, 0));
    host_expect_u32("the old block free", word_at(block - 4) & HEAP_TAG_MASK, HEAP_TAG_FREE);

    uint32_t grown = out;
    host_expect_u32("shrunk", heap_realloc(&heap, grown, 40, 0, &out), HeapOk);
    host_expect_u32("in place", out, grown);
    host_expect_u32("to its new size", size_of(grown), 40);
    host_expect_u32("grown back into what it left",
                    heap_realloc(&heap, grown, 180, HEAP_BLOCK_IN_PLACE, &out), HeapOk);
    host_expect_u32("still in place", out, grown);
    host_expect_u32("at the size asked", size_of(grown), 180);
    host_expect_u32("to nothing", heap_realloc(&heap, grown, 0, 0, &out), HeapOk);
    host_expect_u32("the smallest body", size_of(grown), 12);

    /* The freed block before next and the one freed after it merge. */
    host_expect_u32("next freed", heap_free(&heap, next), HeapOk);
    host_expect_u32("the first hole grows into both", alloc(120), block);

    host_expect_u32("a freed block", heap_realloc(&heap, next, 8, 0, &out), HeapInvalidBlock);
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_segments(void)
{
    uint32_t base = reset(0x110000);
    uint32_t big = alloc(2U * 1024U * 1024U);

    host_expect("outside the first reservation", big >= base + 0x110000);
    host_expect_u32("the exact size", size_of(big), 2U * 1024U * 1024U);
    host_expect("in the heap", heap_contains(&heap, big));
    host_expect_u32("freed", heap_free(&heap, big), HeapOk);

    uint32_t small = alloc(16);
    host_expect("small ones stay in the first", small < base + 0x110000);

    /* Only the pages a block reaches are committed. */
    uint32_t pages = 0;
    for (uint32_t page = 0; page < 0x110000 / HEAP_PAGE_SIZE; page++) {
        pages += window.committed[page] ? 1 : 0;
    }
    host_expect_u32("the first reservation's one page", pages, 1);

    /* The window runs out: the heap says so, and nothing half-made is left. */
    uint32_t out;
    host_expect_u32("no room left", heap_alloc(&heap, 6U * 1024U * 1024U, 0, &out), HeapNoMemory);
    host_expect_u32("smaller still fits", heap_alloc(&heap, 64, 0, &out), HeapOk);
    host_expect_u32("nothing refused", window.refused, 0);
}

/*
 * Q42SYS's bounded heap: HeapCreate(0, 4096, 65536) took three blocks of
 * 16384 bytes and refused the fourth, and a block over the maximum.
 */
static void test_bounded(void)
{
    uint32_t base = reset(0x10000);
    uint32_t out;

    heap.bounded = true;
    for (uint32_t i = 0; i < 3; i++) {
        host_expect_u32("a block within the bound", heap_alloc(&heap, 16384, 0, &out), HeapOk);
        host_expect("inside the one reservation", out > base && out < base + 0x10000);
    }
    host_expect_u32("the fourth refused", heap_alloc(&heap, 16384, 0, &out), HeapNoMemory);
    host_expect_u32("over the maximum refused", heap_alloc(&heap, 70000, 0, &out), HeapNoMemory);
    host_expect_u32("still one segment", heap.segments_len, 1);
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_destroy(void)
{
    reset(0x10000);
    alloc(2U * 1024U * 1024U);
    host_expect_u32("two segments", heap.segments_len, 2);

    heap_destroy(&heap);
    host_expect_u32("both released", window.releases, 2);
    host_expect_u32("none left", heap.segments_len, 0);
}

/*
 * A block that outgrows its segment moves to a new one, of twice what it
 * needs, and the segment it leaves, empty, goes back: grown again within that
 * room, it stays where it is, its bytes with it.
 */
static void test_grown_by_moving(void)
{
    uint32_t address = 0;
    uint32_t moved = 0;
    uint32_t marker = 0x5A5A1234U;
    uint32_t read = 0;

    reset(0x10000);
    host_expect_u32("a block past the first segment", heap_alloc(&heap, 1536U * 1024U, 0, &address),
                    HeapOk);
    host_expect_u32("in a second segment", heap.segments_len, 2);
    host_expect("marked", window_write(NULL, address, &marker, sizeof(marker)));
    host_expect_u32("grown", heap_realloc(&heap, address, 2560U * 1024U, 0, &moved), HeapOk);
    host_expect("by moving", moved != address);
    host_expect_u32("the segment it left given back", window.releases, 1);
    host_expect_u32("still two segments", heap.segments_len, 2);
    host_expect("its bytes with it",
                window_read(NULL, moved, &read, sizeof(read)) && read == marker);
    host_expect_u32("grown again", heap_realloc(&heap, moved, 3584U * 1024U, 0, &address), HeapOk);
    host_expect("in the room its move took", address == moved);
    host_expect_u32("nothing given back", window.releases, 1);
    host_expect_u32("freed", heap_free(&heap, address), HeapOk);
    host_expect_u32("its own segment given back", window.releases, 2);
    host_expect_u32("the first stays", heap.segments_len, 1);
}

/*
 * A block grown a page at a time to 3 MiB, as an OLE stream is written,
 * moves a handful of times, not at every 64 KiB past its first megabyte,
 * and keeps its bytes.
 */
static void test_grown_in_steps(void)
{
    uint32_t address = 0;
    uint32_t moves = 0;
    uint32_t marker = 0x0BADF00DU;
    uint32_t read = 0;
    bool grown = true;

    reset(0x10000);
    host_expect_u32("a page", heap_alloc(&heap, 4096U, 0, &address), HeapOk);
    host_expect("marked", window_write(NULL, address, &marker, sizeof(marker)));
    for (uint32_t size = 8192U; size <= 3U * 1024U * 1024U && grown; size += 4096U) {
        uint32_t next = 0;

        grown = heap_realloc(&heap, address, size, 0, &next) == HeapOk;
        if (grown && next != address) {
            moves++;
            address = next;
        }
    }
    host_expect("grown to 3 MiB", grown);
    host_expect("in a few moves", moves <= 4U);
    host_expect("its bytes with it",
                window_read(NULL, address, &read, sizeof(read)) && read == marker);
    host_expect_u32("never outside what was committed", window.refused, 0);
}

static void test_corruption(void)
{
    reset(0x110000);

    uint32_t a = alloc(32);
    uint32_t b = alloc(32);
    uint32_t out;

    host_expect_u32("a freed", heap_free(&heap, a), HeapOk);

    /* Written past a's end, over b's header: the walk meets it and stops. */
    put_word(b - 4, 0x41414141);
    host_expect_u32("the next allocation sees it", heap_alloc(&heap, 64, 0, &out), HeapCorrupt);

    /* A header that claims less than a block cannot move a walk backwards. */
    put_word(b - 4, HEAP_TAG_FREE);
    host_expect_u32("a zero-length free block", heap_alloc(&heap, 64, 0, &out), HeapCorrupt);
    host_expect_u32("nothing refused", window.refused, 0);
}

/*
 * Q17BAD case 12: past a fresh heap's only block lies its unused space, as one
 * free block, so an overrun of the block destroys a header the next
 * allocation reads.
 */
static void test_tail(void)
{
    uint32_t base = reset(0x110000);
    uint32_t a = alloc(32);
    uint32_t end = a + 32;
    uint32_t out;

    host_expect_u32("the rest of the page is one free block", word_at(end),
                    HEAP_TAG_FREE | (base + HEAP_PAGE_SIZE - end));
    host_expect_u32("a block fits in it", alloc(16), end + HEAP_HEADER_SIZE);
    host_expect_u32("and the rest is free again", word_at(end + 20),
                    HEAP_TAG_FREE | (base + HEAP_PAGE_SIZE - end - 20));

    reset(0x110000);
    a = alloc(32);
    for (uint32_t i = 0; i < 16; i++) {
        put_word(a + 4 * i, 0x41414141U);
    }
    host_expect_u32("the next allocation sees the overrun", heap_alloc(&heap, 32, 0, &out),
                    HeapCorrupt);
    host_expect_u32("nothing refused", window.refused, 0);
}

/* A small deterministic generator, so a failure repeats. */
static uint32_t lcg_state;

static uint32_t next_random(void)
{
    lcg_state = lcg_state * 1103515245U + 12345U;

    return lcg_state >> 8;
}

/*
 * Random operations with random bytes written over the used part of the
 * heap between them. Whatever the heap then answers, it must never reach
 * outside what it committed, and every call must come back.
 */
static void test_fuzz(void)
{
    uint32_t live[64];
    uint32_t live_len = 0;

    uint32_t refused = 0;

    lcg_state = 1;
    for (uint32_t round = 0; round < 40; round++) {
        reset(0x20000);
        live_len = 0;

        for (uint32_t step = 0; step < 400; step++) {
            uint32_t choice = next_random() % 8;
            uint32_t out;

            if (choice < 3 && live_len < 64) {
                if (heap_alloc(&heap, next_random() % 600, next_random() % 2, &out) == HeapOk) {
                    live[live_len++] = out;
                }
            } else if (choice < 5 && live_len > 0) {
                uint32_t pick = next_random() % live_len;

                (void) heap_free(&heap, live[pick]);
                live[pick] = live[--live_len];
            } else if (choice < 6 && live_len > 0) {
                uint32_t pick = next_random() % live_len;

                if (heap_realloc(&heap, live[pick], next_random() % 900, next_random() % 4, &out) ==
                    HeapOk) {
                    live[pick] = out;
                }
            } else if (choice < 7) {
                HeapSegment *segment = &heap.segments[0];

                if (segment->top > segment->first) {
                    uint32_t at = segment->first + next_random() % (segment->top - segment->first);

                    window.bytes[at - WINDOW_BASE] = (uint8_t) next_random();
                }
            } else {
                (void) heap_free(&heap, WINDOW_BASE + next_random() % 0x20000);
            }
        }
        refused += window.refused;
    }
    host_expect_u32("never outside what was committed", refused, 0);
}

void test_heap(void)
{
    test_layout();
    test_reuse_and_merge();
    test_top();
    test_refusals();
    test_realloc();
    test_segments();
    test_bounded();
    test_destroy();
    test_grown_by_moving();
    test_grown_in_steps();
    test_corruption();
    test_tail();
    test_fuzz();
}

static GlobalMemory global;

static void global_reset(void)
{
    memset(&window, 0xCD, sizeof(window.bytes));
    memset(window.committed, 0, sizeof(window.committed));
    window.next_reserve = WINDOW_BASE;
    window.refused = 0;
    window.commits = 0;
    window.releases = 0;

    host_expect("created", global_memory_create(&global, &window_memory, 0x100000));
}

static uint32_t global_new(uint32_t flags, uint32_t size)
{
    uint32_t handle = 0;

    host_expect_u32("allocated", global_alloc(&global, flags, size, &handle), GlobalOk);

    return handle;
}

static uint32_t global_flags_of(uint32_t handle)
{
    uint32_t flags = 0xFFFFFFFF;

    host_expect_u32("flags read", global_flags(&global, handle, &flags), GlobalOk);

    return flags;
}

/* Q17HEAP's fixed block: the handle is the pointer, and locks count nothing. */
static void test_global_fixed(void)
{
    global_reset();

    uint32_t fixed = global_new(0, 128);
    uint32_t pointer = 0;
    uint32_t size = 0;
    uint32_t handle = 0;
    bool locked = true;

    host_expect_u32("a multiple of 4", fixed & 3U, 0);
    host_expect_u32("locked", global_lock(&global, fixed, &pointer), GlobalOk);
    host_expect_u32("to itself", pointer, fixed);
    host_expect_u32("sized", global_size(&global, fixed, &size), GlobalOk);
    host_expect_u32("at the size asked", size, 128);
    host_expect_u32("no lock count", global_flags_of(fixed), 0);
    host_expect_u32("unlocked", global_unlock(&global, fixed, &locked), GlobalOk);
    host_expect("and never locked", !locked);
    host_expect_u32("its handle", global_handle(&global, fixed, &handle), GlobalOk);
    host_expect_u32("is itself", handle, fixed);

    uint32_t after = global_new(0, 16);
    uint32_t grown = 0;

    host_expect_u32("blocked in place", global_realloc(&global, fixed, 4096, 0, &grown),
                    GlobalNotInPlace);
    host_expect_u32("moves when allowed",
                    global_realloc(&global, fixed, 4096, GLOBAL_FLAG_MOVEABLE, &grown), GlobalOk);
    host_expect("somewhere else", grown != fixed);
    host_expect_u32("still fixed", grown & 3U, 0);
    host_expect_u32("the old one is gone", global_free(&global, fixed), GlobalInvalidHandle);
    host_expect_u32("the new one frees", global_free(&global, grown), GlobalOk);
    host_expect_u32("and the other", global_free(&global, after), GlobalOk);

    host_expect_u32("a zero-sized fixed block is the smallest",
                    global_size(&global, global_new(0, 0), &size), GlobalOk);
    host_expect_u32("of 12 bytes", size, 12);
    host_expect_u32("unknown flags", global_alloc(&global, 0x8000, 16, &handle), GlobalBadFlags);
    host_expect_u32("nothing refused", window.refused, 0);
}

/* Q17HEAP's moveable block: a slot address + 2, the block stored at it. */
static void test_global_moveable(void)
{
    global_reset();

    uint32_t moveable = global_new(GLOBAL_FLAG_MOVEABLE, 128);
    uint32_t pointer = 0;
    uint32_t again = 0;
    uint32_t handle = 0;
    uint32_t size = 0;
    bool locked = false;

    host_expect_u32("2 past a multiple of 4", moveable & 3U, 2);
    host_expect_u32("unlocked at first", global_flags_of(moveable), 0);
    host_expect_u32("locked", global_lock(&global, moveable, &pointer), GlobalOk);
    host_expect("to a block", pointer != 0 && pointer != moveable);
    host_expect_u32("whose address is at the handle", word_at(moveable), pointer);
    host_expect_u32("and whose slot is in front of it", word_at(pointer - 4), moveable - 2);
    host_expect_u32("a lock of one", global_flags_of(moveable), 1);
    host_expect_u32("in the byte at handle + 5",
                    window.bytes[moveable + GLOBAL_LOCK_OFFSET - WINDOW_BASE], 1);
    host_expect_u32("locked again", global_lock(&global, moveable, &again), GlobalOk);
    host_expect_u32("to the same block", again, pointer);
    host_expect_u32("a lock of two", global_flags_of(moveable), 2);
    host_expect_u32("the block names its handle", global_handle(&global, pointer, &handle),
                    GlobalOk);
    host_expect_u32("this one", handle, moveable);
    host_expect_u32("sized without its prefix", global_size(&global, moveable, &size), GlobalOk);
    host_expect_u32("at the size asked", size, 128);

    host_expect_u32("unlocked once", global_unlock(&global, moveable, &locked), GlobalOk);
    host_expect("still locked", locked);
    host_expect_u32("unlocked twice", global_unlock(&global, moveable, &locked), GlobalOk);
    host_expect("no longer", !locked);
    host_expect_u32("unlocked when not locked", global_unlock(&global, moveable, &locked),
                    GlobalOk);
    host_expect("still not", !locked);
    host_expect_u32("a count that does not go below 0", global_flags_of(moveable), 0);

    /* Unlocked, it moves and keeps its handle; locked, it stays unless told. */
    memset(&window.bytes[pointer - WINDOW_BASE], 0x3C, 128);
    uint32_t after = global_new(0, 16);
    uint32_t out = 0;

    host_expect_u32("grown", global_realloc(&global, moveable, 4096, GLOBAL_FLAG_ZEROINIT, &out),
                    GlobalOk);
    host_expect_u32("under the same handle", out, moveable);
    host_expect_u32("locked", global_lock(&global, moveable, &pointer), GlobalOk);
    host_expect("the body kept", holds(pointer, 128, 0x3C));
    host_expect("the gain cleared", holds(pointer + 128, 4096 - 128, 0));
    host_expect_u32("the handle follows the block", word_at(moveable), pointer);

    uint32_t blocker = global_new(0, 8192);
    host_expect_u32("locked and blocked", global_realloc(&global, moveable, 16384, 0, &out),
                    GlobalNotInPlace);
    host_expect_u32("free to move with the flag",
                    global_realloc(&global, moveable, 16384, GLOBAL_FLAG_MOVEABLE, &out), GlobalOk);

    host_expect_u32("freed while locked", global_free(&global, moveable), GlobalOk);
    host_expect_u32("freed again", global_free(&global, moveable), GlobalFreedHandle);
    host_expect_u32("locked once freed", global_lock(&global, moveable, &pointer),
                    GlobalFreedHandle);
    host_expect_u32("sized once freed", global_size(&global, moveable, &size), GlobalFreedHandle);
    host_expect_u32("the next moveable block reuses the slot", global_new(GLOBAL_FLAG_MOVEABLE, 64),
                    moveable);

    host_expect_u32("other", global_free(&global, after), GlobalOk);
    host_expect_u32("blocker", global_free(&global, blocker), GlobalOk);
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_global_discarded_and_refusals(void)
{
    global_reset();

    uint32_t empty = global_new(GLOBAL_FLAG_MOVEABLE, 0);
    uint32_t pointer = 0xFFFFFFFF;
    uint32_t size = 0xFFFFFFFF;
    uint32_t handle;
    uint32_t out;

    host_expect_u32("discarded from the start", global_flags_of(empty), GLOBAL_DISCARDED);
    host_expect_u32("locked", global_lock(&global, empty, &pointer), GlobalOk);
    host_expect_u32("to nothing", pointer, 0);
    host_expect_u32("still no lock", global_flags_of(empty), GLOBAL_DISCARDED);
    host_expect_u32("sized", global_size(&global, empty, &size), GlobalOk);
    host_expect_u32("empty", size, 0);
    host_expect_u32("given a block", global_realloc(&global, empty, 32, 0, &out), GlobalOk);
    host_expect_u32("no longer discarded", global_flags_of(empty), 0);
    host_expect_u32("freed", global_free(&global, empty), GlobalOk);

    host_expect_u32("a stack pointer", global_free(&global, 0x00100000), GlobalInvalidHandle);
    host_expect_u32("a bogus handle", global_lock(&global, 0x12345678, &pointer),
                    GlobalInvalidHandle);
    /* Read as a freed moveable handle, as Windows 95 read an edit box's (Q22MEMO handle_local). */
    host_expect_u32("2 past a multiple of 4 but no slot",
                    global_lock(&global, 0x00500002, &pointer), GlobalFreedHandle);
    host_expect_u32("NULL", global_size(&global, 0, &size), GlobalInvalidHandle);
    host_expect_u32("no handle for a stray pointer", global_handle(&global, 0x00100000, &handle),
                    GlobalInvalidHandle);

    /* A slot written over is refused, never followed. */
    uint32_t moveable = global_new(GLOBAL_FLAG_MOVEABLE, 32);
    put_word(moveable, 0x00100000);
    host_expect_u32("a slot pointing away", global_lock(&global, moveable, &pointer),
                    GlobalInvalidHandle);

    /* Or at another slot's block: that block's back pointer names its own slot. */
    uint32_t other = global_new(GLOBAL_FLAG_MOVEABLE, 32);
    put_word(moveable, word_at(other));
    host_expect_u32("a slot pointing at another block", global_lock(&global, moveable, &pointer),
                    GlobalInvalidHandle);
    host_expect_u32("nothing refused", window.refused, 0);
}

static void test_global_many(void)
{
    uint32_t handles[GLOBAL_TABLES * GLOBAL_SLOTS_PER_TABLE];
    uint32_t handle;

    global_reset();
    for (uint32_t i = 0; i < GLOBAL_TABLES * GLOBAL_SLOTS_PER_TABLE; i++) {
        handles[i] = 0;
        if (global_alloc(&global, GLOBAL_FLAG_MOVEABLE, 8, &handles[i]) != GlobalOk) {
            break;
        }
    }
    host_expect("every slot handed out", handles[GLOBAL_TABLES * GLOBAL_SLOTS_PER_TABLE - 1] != 0);
    host_expect_u32("then no more", global_alloc(&global, GLOBAL_FLAG_MOVEABLE, 8, &handle),
                    GlobalNoMemory);
    host_expect_u32("one back", global_free(&global, handles[100]), GlobalOk);
    host_expect_u32("and it is reused", global_new(GLOBAL_FLAG_MOVEABLE, 8), handles[100]);
    host_expect_u32("nothing refused", window.refused, 0);
}

void test_global_memory(void)
{
    test_global_fixed();
    test_global_moveable();
    test_global_discarded_and_refusals();
    test_global_many();
}
