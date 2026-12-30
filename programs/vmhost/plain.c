/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DOS program's megabyte is one block, and the high memory area lies behind
 * it, as on a PC with its A20 line on. What a program is given past that is a
 * reservation of its own, as under the V86 backend, at one address for the
 * guest and for the host: the linear address that DPMI names is good for both.
 * All of a Windows program's memory is such blocks, for it has no megabyte. The
 * host's own memory is out of the guest's reach, and of every copy's.
 */
#include "plain.h"

#include <stddef.h>
#include <string.h>

#include "win32.h"

/* A segment reaches to 10FFEFh at the most (ADR-348). */
#define LOW_SIZE 0x110000U
/* What a program finds up there that has written nothing: v86.c says why. */
#define HIGH_AREA_BYTE 0xFF
/* What is left to the rest of the machine: there is no swap file to give it more. */
#define LEFT_TO_OTHERS 8U

typedef struct Block Block;

struct Block
{
    Block *next;
    uint32_t linear;
    /* How far it is memory, from its first byte on: reserved, it is none yet. */
    uint32_t size;
};

/* NULL to a Windows program, as is the window below. */
static uint8_t *low;
static Block *blocks;
/* A byte for each of the 4 GB's pages (plain_pages()). */
static uint8_t *table;
/* What is in the card's window; NULL while it is the megabyte's own memory. */
static uint8_t *window;
static uint32_t window_size;

const uint8_t *plain_pages(void)
{
    return table;
}

/* What the table says of a page of the guest's. */
static uint8_t entry_of(uint32_t page)
{
    return page != 0 && table[page - 1U] != EngineTableNone ? EngineTableHere : EngineTableFirst;
}

/* The whole pages from @p linear on to @p size bytes behind it are the guest's now, or are not. */
static void note_pages(uint32_t linear, uint32_t size, bool is_there)
{
    uint32_t page = (linear + (ENGINE_PAGE_SIZE - 1U)) / ENGINE_PAGE_SIZE;
    uint32_t end = (linear + size + (ENGINE_PAGE_SIZE - 1U)) / ENGINE_PAGE_SIZE;

    if (table == NULL) {
        return;
    }
    for (; page < end; page++) {
        table[page] = is_there ? entry_of(page) : EngineTableNone;
    }
    /* The page behind them has another one before it. */
    if (table[end] != EngineTableNone) {
        table[end] = entry_of(end);
    }
}

/* Where the guest's byte at @p linear is, and how many go on from it; NULL where it has none. */
static uint8_t *place_of(uint32_t linear, uint32_t *length_out)
{
    uint32_t in_window = linear - PLAIN_WINDOW;

    if (window != NULL && in_window < PLAIN_WINDOW_SIZE) {
        *length_out = window_size - in_window;
        return in_window < window_size ? &window[in_window] : NULL;
    }
    if (low != NULL && linear < LOW_SIZE) {
        *length_out = (window != NULL && linear < PLAIN_WINDOW ? PLAIN_WINDOW : LOW_SIZE) - linear;
        return &low[linear];
    }
    for (const Block *block = blocks; block != NULL; block = block->next) {
        if (linear - block->linear < block->size) {
            *length_out = block->size - (linear - block->linear);
            return (uint8_t *) (uintptr_t) linear;
        }
    }

    return NULL;
}

engine_page_t plain_page(void *context, uint32_t linear, uint8_t **place_out)
{
    uint32_t length;

    (void) context;
    *place_out = place_of(linear, &length);

    return *place_out != NULL ? EnginePageWrite : EnginePageNone;
}

/* The host's bytes out of the guest's or into them: all, or none where one is not there. */
static bool copy(uint32_t linear, uint8_t *bytes, uint32_t size, bool is_write)
{
    uint32_t length;

    for (uint32_t at = 0; at < size; at += length) {
        if (place_of(linear + at, &length) == NULL) {
            return false;
        }
    }
    for (uint32_t at = 0; at < size; at += length) {
        uint8_t *place = place_of(linear + at, &length);

        length = length < size - at ? length : size - at;
        if (is_write) {
            memcpy(place, &bytes[at], length);
        } else {
            memcpy(&bytes[at], place, length);
        }
    }

    return true;
}

static bool read_guest(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    (void) vm;

    return copy(linear, out, size, false);
}

static bool write_guest(Vm *vm, uint32_t linear, const void *bytes, uint32_t size)
{
    (void) vm;

    return copy(linear, (uint8_t *) (uintptr_t) bytes, size, true);
}

/* The engine reads the VM's own table: there is no other to keep. */
static bool segments_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors)
{
    (void) vm;
    (void) first;
    (void) count;
    (void) descriptors;

    return true;
}

static void segments_clear(Vm *vm, uint16_t first, uint32_t count)
{
    (void) vm;
    (void) first;
    (void) count;
}

static bool memory_reserve(Vm *vm, uint32_t size, uint32_t *linear_out)
{
    Block *block = HeapAlloc(GetProcessHeap(), 0, sizeof(*block));
    void *at;

    (void) vm;
    if (block == NULL) {
        return false;
    }
    at = VirtualAlloc(0, size, MEM_RESERVE, PAGE_READWRITE);
    if (at == NULL) {
        HeapFree(GetProcessHeap(), 0, block);
        return false;
    }
    block->linear = (uint32_t) (uintptr_t) at;
    block->size = 0;
    block->next = blocks;
    blocks = block;
    *linear_out = block->linear;

    return true;
}

/*
 * From a block's first byte on, as both hosts commit: a Windows program's block
 * reserves whole 64 KB for its selectors and is memory only as far as it was
 * asked for, so that an access behind that is a page fault.
 */
static bool memory_commit(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;
    for (Block *block = blocks; block != NULL; block = block->next) {
        if (block->linear == linear) {
            if (VirtualAlloc((void *) (uintptr_t) linear, size, MEM_COMMIT, PAGE_READWRITE) ==
                NULL) {
                return false;
            }
            block->size = size > block->size ? size : block->size;
            note_pages(linear, block->size, true);
            return true;
        }
    }

    return false;
}

static void memory_release(Vm *vm, uint32_t linear)
{
    (void) vm;
    for (Block **link = &blocks; *link != NULL; link = &(*link)->next) {
        Block *block = *link;

        if (block->linear == linear) {
            *link = block->next;
            note_pages(linear, block->size, false);
            (void) VirtualFree((void *) (uintptr_t) linear, 0, MEM_RELEASE);
            HeapFree(GetProcessHeap(), 0, block);
            return;
        }
    }
}

/* The block's size falls with it: neither guest nor copy may reach what is no memory any more. */
static void memory_shrink(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;
    for (Block *block = blocks; block != NULL; block = block->next) {
        if (block->linear == linear && size < block->size) {
            note_pages(linear + size, block->size - size, false);
            (void) VirtualFree((void *) (uintptr_t) (linear + size), block->size - size,
                               MEM_DECOMMIT);
            block->size = size;
            return;
        }
    }
}

/* None to the megabyte, as under the V86 backend: a part of it may be a card's (Vm.closed). */
static void *host_at(Vm *vm, uint32_t linear, uint32_t size)
{
    uint32_t length = 0;
    uint8_t *place = linear >= CPU_MEMORY_SIZE ? place_of(linear, &length) : NULL;

    (void) vm;

    return length >= size ? place : NULL;
}

static uint32_t memory_free(Vm *vm)
{
    MEMORYSTATUS status;

    (void) vm;
    GlobalMemoryStatus(&status);

    return status.dwAvailPhys - status.dwAvailPhys / LEFT_TO_OTHERS;
}

bool plain_card(uint8_t *memory, uint32_t size)
{
    static Block card;

    if (card.size != 0) {
        return false;
    }
    card = (Block) {blocks, (uint32_t) (uintptr_t) memory, size};
    blocks = &card;
    note_pages(card.linear, size, true);

    return true;
}

void plain_window(uint8_t *place, uint32_t size)
{
    window = place;
    window_size = size < PLAIN_WINDOW_SIZE ? size : PLAIN_WINDOW_SIZE;
}

static const CpuBackend plain_backend = {.read = read_guest,
                                         .write = write_guest,
                                         .segments_set = segments_set,
                                         .segments_clear = segments_clear,
                                         .memory_reserve = memory_reserve,
                                         .memory_commit = memory_commit,
                                         .memory_release = memory_release,
                                         .host_at = host_at,
                                         .memory_free = memory_free,
                                         .memory_shrink = memory_shrink};

bool plain_start(Vm *vm)
{
    low = VirtualAlloc(0, LOW_SIZE, MEM_COMMIT, PAGE_READWRITE);
    if (low == NULL) {
        return false;
    }
    memset(&low[CPU_MEMORY_SIZE], HIGH_AREA_BYTE, LOW_SIZE - CPU_MEMORY_SIZE);
    /* Without it an engine asks about each page, and is as right. */
    table = VirtualAlloc(0, ENGINE_PAGES, MEM_COMMIT, PAGE_READWRITE);
    plain_start_blocks(vm);
    vm->low = true;

    return true;
}

void plain_start_blocks(Vm *vm)
{
    vm->backend = &plain_backend;
    vm->backend_context = NULL;
}
