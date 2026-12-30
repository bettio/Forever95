/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A local heap with no room left: first the blocks that may move are moved
 * together, then the segment grows, a program's own and any other, until 64
 * KB. Where each block lies, by how much each heap grows, what is left beside
 * a block, what LocalCompact answers, how small a block can be, what
 * LocalReAlloc makes of one, and what a freed handle is.
 */
#include "kit.h"

const char w16_name[] = "W16LGROW";

#define FIXED 0x40
#define MOVEABLE 0x42
#define MOVEABLE_STILL 0x52
#define START 0x10
#define BLOCKS 7

WORD heap_alloc(WORD segment, WORD flags, WORD size);
WORD heap_realloc(WORD segment, WORD handle, WORD size, WORD flags);
WORD heap_free(WORD segment, WORD handle);
WORD heap_compact(WORD segment, WORD wanted);
WORD heap_lock(WORD segment, WORD handle);
WORD heap_size(WORD segment, WORD handle);

static WORD blocks[BLOCKS];
static HGLOBAL memory;

static WORD word_at(WORD selector, WORD offset)
{
    return *(WORD FAR *) MAKELP(selector, offset);
}

/* A word of the heap's information block, which the segment's word 6 names. */
static WORD info_word(WORD segment, WORD offset)
{
    return word_at(segment, word_at(segment, 6) + offset);
}

#define ITEMS 4
#define LAST 0x0A
#define LEAST 0x26

/* A segment of @p size bytes with a heap up to @p end. */
static WORD fresh(DWORD size, WORD end)
{
    WORD segment;

    memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size);
    segment = (WORD) ((DWORD) GlobalLock(memory) >> 16);
    LocalInit(segment, START, end);

    return segment;
}

static void gone(void)
{
    GlobalUnlock(memory);
    GlobalUnlock(memory);
    GlobalFree(memory);
}

static void ends(void)
{
    static const WORD end[4] = {0x3F9, 0x3FA, 0x401, 0x402};
    int index;

    for (index = 0; index < 4; index++) {
        WORD segment = fresh(0x800, end[index]);

        w16_line("init");
        w16_hex("end", end[index], 3);
        w16_hex("last", info_word(segment, LAST), 4);
        w16_hex("least", info_word(segment, LEAST), 4);
        w16_flush();
        gone();
    }
}

static void left_over(void)
{
    WORD left;

    for (left = 0x0C; left <= 0x14; left += 4) {
        WORD segment = fresh(0x400, 0x3FF);
        WORD free = info_word(segment, LAST) - 0x4C;
        WORD block = heap_alloc(segment, FIXED, free - left - 4);

        w16_line("left");
        w16_hex("bytes", left, 2);
        w16_hex("fixed", heap_size(segment, block) - (free - left - 4), 2);
        gone();
        segment = fresh(0x400, 0x3FF);
        heap_free(segment, heap_alloc(segment, MOVEABLE, 0));
        free = info_word(segment, LAST) - 0xD4;
        block = heap_alloc(segment, MOVEABLE, free - left - 6);
        w16_hex("moveable", heap_size(segment, block) - (free - left - 6), 2);
        w16_flush();
        gone();
    }
}

/* The least a block takes: one byte's room, and what freeing such blocks leaves. */
static void least(void)
{
    WORD segment = fresh(0x800, 0x7FF);
    WORD fixed[3];
    WORD moveable[3];
    int index;

    w16_line("least");
    for (index = 0; index < 3; index++) {
        fixed[index] = heap_alloc(segment, FIXED, 1 + 4 * index);
        moveable[index] = heap_alloc(segment, MOVEABLE, 1 + 3 * index);
        w16_dec("fixed", heap_size(segment, fixed[index]));
        w16_dec("moveable", heap_size(segment, moveable[index]));
    }
    heap_free(segment, fixed[0]);
    heap_free(segment, moveable[1]);
    heap_free(segment, moveable[0]);
    w16_hex("items", info_word(segment, ITEMS), 2);
    heap_free(segment, fixed[1]);
    heap_free(segment, fixed[2]);
    heap_free(segment, moveable[2]);
    w16_hex("then", info_word(segment, ITEMS), 2);
    w16_hex("room", heap_compact(segment, 0), 4);
    w16_flush();
    gone();
}

/* A block of 62 bytes, another beside it, made smaller by a little and by more. */
static void smaller(WORD flags, const char *tag)
{
    static const WORD to[4] = {46, 40, 20, 4};
    int index;

    w16_line(tag);
    for (index = 0; index < 4; index++) {
        WORD segment = fresh(0x800, 0x7FF);
        WORD block = heap_alloc(segment, flags, 62);

        heap_alloc(segment, flags, 10);
        w16_dec("same", heap_realloc(segment, block, to[index], flags) == block);
        w16_dec("size", heap_size(segment, block));
        gone();
    }
    w16_flush();
}

static void resized(void)
{
    WORD segment;
    WORD above;
    WORD block;
    WORD below;

    smaller(MOVEABLE, "smaller");
    smaller(FIXED, "smaller_fixed");

    segment = fresh(0x800, 0x7FF);
    above = heap_alloc(segment, MOVEABLE, 100);
    block = heap_alloc(segment, MOVEABLE, 100);
    below = heap_alloc(segment, MOVEABLE, 100);
    heap_free(segment, above);
    w16_line("larger");
    w16_hex("was", word_at(segment, block), 4);
    w16_dec("same", heap_realloc(segment, block, 150, MOVEABLE) == block);
    w16_hex("at", word_at(segment, block), 4);
    w16_dec("same", heap_realloc(segment, below, 150, MOVEABLE) == below);
    w16_hex("moved", word_at(segment, below), 4);
    heap_lock(segment, below);
    w16_hex("locked", heap_realloc(segment, below, 300, FIXED), 4);
    w16_dec("told", heap_realloc(segment, below, 300, MOVEABLE) == below);
    w16_hex("at", word_at(segment, below), 4);
    w16_flush();
    gone();

    segment = fresh(0x800, 0x7FF);
    block = heap_alloc(segment, FIXED, 16);
    w16_line("larger_fixed");
    w16_dec("same", heap_realloc(segment, block, 40, FIXED) == block);
    w16_dec("size", heap_size(segment, block));
    below = heap_alloc(segment, FIXED, 16);
    w16_hex("stuck", heap_realloc(segment, block, 80, FIXED), 4);
    w16_hex("moves", heap_realloc(segment, block, 80, MOVEABLE), 4);
    w16_hex("nought", heap_realloc(segment, below, 0, FIXED), 4);
    w16_dec("size", heap_size(segment, below));
    w16_flush();
    gone();

    segment = fresh(0x800, 0x7FF);
    block = heap_alloc(segment, MOVEABLE, 100);
    w16_line("nought");
    w16_dec("same", heap_realloc(segment, block, 0, MOVEABLE) == block);
    w16_hex("at", word_at(segment, block), 4);
    w16_dec("size", heap_size(segment, block));
    w16_dec("again", heap_realloc(segment, block, 10, MOVEABLE) == block);
    w16_dec("size", heap_size(segment, block));
    w16_flush();
    gone();
}

/* A handle that was freed names nothing, and freed again it takes nothing with it. */
static void freed(void)
{
    WORD segment = fresh(0x800, 0x7FF);
    WORD first = heap_alloc(segment, MOVEABLE, 40);
    WORD second = heap_alloc(segment, MOVEABLE, 20);

    w16_line("freed");
    w16_hex("free", heap_free(segment, first), 4);
    w16_dec("size", heap_size(segment, first));
    w16_hex("lock", heap_lock(segment, first), 4);
    w16_hex("realloc", heap_realloc(segment, first, 60, MOVEABLE), 4);
    w16_hex("again", heap_free(segment, first), 4);
    w16_dec("other", heap_size(segment, second));
    w16_dec("next", heap_alloc(segment, MOVEABLE, 40) == first);
    w16_dec("new", heap_alloc(segment, MOVEABLE, 40) != second);
    w16_hex("free", heap_free(segment, second), 4);
    w16_hex("items", info_word(segment, ITEMS), 2);
    w16_flush();
    gone();
}

static void where(const char *tag, WORD segment, WORD answer)
{
    static const char *const names[BLOCKS] = {"a", "b", "c", "d", "e", "f", "g"};
    int index;

    w16_line(tag);
    w16_hex("answer", answer, 4);
    w16_hex("size", GlobalSize(memory), 5);
    for (index = 0; index < BLOCKS; index++) {
        if (blocks[index] != 0) {
            w16_hex(names[index], word_at(segment, blocks[index]), 4);
        }
    }
    w16_flush();
}

static WORD six(const WORD *sizes)
{
    WORD segment = fresh(0x800, 0x7FF);
    int index;

    for (index = 0; index < BLOCKS; index++) {
        blocks[index] = index < 6 ? heap_alloc(segment, MOVEABLE, sizes[index]) : 0;
    }

    return segment;
}

static void drop(WORD segment, int index)
{
    WORD was = blocks[index];

    blocks[index] = 0;
    heap_free(segment, was);
}

static void moved(void)
{
    static const WORD some[6] = {0x100, 0x80, 0x40, 0x90, 0xF0, 0x60};
    static const WORD others[6] = {0x100, 0x80, 0x120, 0x20, 0x50, 0xA0};
    static const WORD same[6] = {0x100, 0x100, 0x100, 0x100, 0x100, 0x100};
    WORD segment = six(some);

    where("slid", segment, 0);
    drop(segment, 3);
    where("slid", segment, heap_compact(segment, 0));
    drop(segment, 0);
    heap_lock(segment, blocks[1]);
    where("filled", segment, heap_compact(segment, 0));
    gone();

    segment = six(others);
    drop(segment, 0);
    heap_lock(segment, blocks[1]);
    where("filled2", segment, heap_compact(segment, 0));
    gone();

    segment = six(same);
    drop(segment, 0);
    drop(segment, 2);
    drop(segment, 4);
    blocks[6] = heap_alloc(segment, MOVEABLE, 0x180);
    where("taken", segment, 0);
    gone();

    segment = six(same);
    drop(segment, 0);
    drop(segment, 2);
    drop(segment, 4);
    blocks[6] = heap_alloc(segment, MOVEABLE_STILL, 0x180);
    where("still", segment, 0);
    gone();

    segment = six(same);
    drop(segment, 1);
    drop(segment, 3);
    blocks[6] = heap_alloc(segment, MOVEABLE, 0x400);
    where("grown", segment, 0);
    gone();
}

/* Blocks of @p size bytes until there is no room: how many, and the first times the segment grows. */
static void fill(const char *tag, WORD segment, HGLOBAL block, WORD flags, WORD size)
{
    DWORD was = GlobalSize(block);
    int count = 0;
    int grown = 0;

    while (heap_alloc(segment, flags, size) != 0) {
        DWORD now = GlobalSize(block);

        count++;
        if (now != was) {
            was = now;
            if (++grown <= 4) {
                w16_line(tag);
                w16_dec("blocks", count);
                w16_hex("size", now, 5);
                w16_hex("last", info_word(segment, LAST), 4);
                w16_hex("items", info_word(segment, ITEMS), 4);
                w16_flush();
            }
        }
    }
    w16_line(tag);
    w16_dec("all", count);
    w16_dec("times", grown);
    w16_hex("size", GlobalSize(block), 5);
    w16_hex("room", heap_compact(segment, 0), 4);
    w16_flush();
}

static void big(void)
{
    WORD segment = fresh(0x100, 0xFF);
    WORD block = heap_alloc(segment, MOVEABLE, 0x10);

    w16_line("big");
    w16_dec("same", heap_realloc(segment, block, 0x3000, MOVEABLE) == block);
    w16_hex("size", GlobalSize(memory), 5);
    w16_hex("too", heap_realloc(segment, block, 0xFF00, MOVEABLE), 4);
    w16_hex("size", GlobalSize(memory), 5);
    w16_dec("all", heap_alloc(segment, MOVEABLE, 0xC000) != 0);
    w16_hex("size", GlobalSize(memory), 5);
    w16_flush();
    gone();

    segment = fresh(0x100, 0xFF);
    block = heap_alloc(segment, FIXED, 0x10);
    w16_line("fixed_block");
    w16_hex("stays", heap_realloc(segment, block, 0x100, FIXED), 4);
    w16_hex("size", GlobalSize(memory), 5);
    w16_hex("moves", heap_realloc(segment, block, 0x100, MOVEABLE), 4);
    w16_hex("size", GlobalSize(memory), 5);
    w16_flush();
    gone();
}

/* By how much a segment grows for a block that is a little larger each time. */
static void grains(void)
{
    WORD more;

    for (more = 0; more <= 40; more += 8) {
        WORD segment = fresh(0x400, 0x3FF);

        heap_alloc(segment, FIXED, 0x500 + more);
        w16_line("grain");
        w16_hex("more", more, 2);
        w16_hex("size", GlobalSize(memory), 5);
        w16_hex("last", info_word(segment, LAST), 4);
        w16_flush();
        gone();
    }
}

int w16_main(void)
{
    WORD segment;

    ends();
    grains();
    left_over();
    least();
    resized();
    freed();
    moved();
    segment = fresh(0x820, 0x81F);
    fill("moveable", segment, memory, MOVEABLE, 0x33);
    gone();
    segment = fresh(0x400, 0x3FF);
    fill("fixed", segment, memory, FIXED, 0x100);
    gone();
    big();
    w16_line("own");
    w16_dec("got", LocalAlloc(LMEM_MOVEABLE, 0x6000) != 0);
    w16_dec("grown", GlobalSize((HGLOBAL) LOWORD(GlobalHandle(w16_ds()))) > 0x6000);
    w16_dec("none", LocalAlloc(LMEM_MOVEABLE, 0xF000) != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
