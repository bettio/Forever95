/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The hosts for an engine's own files (programs/vmhost/plain.c, on_engine.c and
 * on_engine16.c, and the heap of programs/engine/libc) on this machine, where Linux stands in
 * for the calls of Windows that they make: what a guest and what a copy of the
 * host's may reach, to the byte, and what an engine is told of. This one runs
 * nothing, but keeps what it was told.
 */
#if defined(__linux__)

/* MAP_ANONYMOUS and its kin, beside the standard's own. */
#define _GNU_SOURCE

/* How a program of ours imports a call, which means nothing here. */
#define __declspec(kind)
#define __stdcall
#define __cdecl
#include "../../programs/vmhost/plain.c"

/* In the engine's place. */
#define tiny386_engine recorder
static const Engine recorder;
#include "../../programs/vmhost/on_engine.c"
#include "../../programs/vmhost/on_engine16.c"
#undef tiny386_engine

#define malloc engine_malloc
#define free engine_free
#include "../../programs/engine/libc/heap.c"
#undef malloc
#undef free

#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

#include "engine_test.h"
#include "host_test.h"

/* A guest's addresses have 32 bits, so memory for it is taken down there. */
#define PLACES 0x30000000U
#define PLACES_END 0x40000000U
#define PLACE_PAGE 0x1000U
#define RESERVED_MOST 8U
#define CARD_SIZE 0x40000U
#define HIGH_AREA 0x100000U
#define LOW_END 0x110000U

typedef struct
{
    uint32_t at;
    uint32_t size;
    uint32_t committed;
} Reserved;

static Reserved reserved[RESERVED_MOST];
static uint32_t next_place = PLACES;
static uint32_t heap_blocks;
static bool heap_full;
static bool memory_full;

static Reserved *reserved_at(uint32_t at)
{
    for (uint32_t number = 0; number < RESERVED_MOST; number++) {
        if (reserved[number].size != 0 && at - reserved[number].at < reserved[number].size) {
            return &reserved[number];
        }
    }

    return NULL;
}

void *VirtualAlloc(void *address, DWORD size, DWORD type, DWORD protection)
{
    uint32_t at = (uint32_t) (uintptr_t) address;
    uint32_t bytes = ((uint32_t) size + PLACE_PAGE - 1U) & ~(PLACE_PAGE - 1U);
    Reserved *place = NULL;

    (void) protection;
    if (memory_full) {
        return NULL;
    }
    if (address == NULL) {
        for (uint32_t number = 0; number < RESERVED_MOST && place == NULL; number++) {
            place = reserved[number].size == 0 ? &reserved[number] : NULL;
        }
        at = next_place;
        next_place += bytes + PLACE_PAGE;
        if (place == NULL || next_place > PLACES_END ||
            mmap((void *) (uintptr_t) at, bytes, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) {
            return NULL;
        }
        *place = (Reserved) {at, bytes, 0};
    }
    if ((type & MEM_COMMIT) != 0) {
        place = reserved_at(at);
        place->committed = at - place->at + bytes;
    }

    return (void *) (uintptr_t) at;
}

BOOL VirtualFree(void *address, DWORD size, DWORD type)
{
    uint32_t at = (uint32_t) (uintptr_t) address;
    Reserved *place = reserved_at(at);

    if (place == NULL) {
        return FALSE;
    }
    if (type == MEM_RELEASE) {
        (void) munmap(address, place->size);
        place->size = 0;
        return size == 0;
    }
    /* From here to its end, which is all that is ever asked. */
    host_expect_u32("given back to its end", at + (uint32_t) size, place->at + place->size);
    place->committed = at - place->at;

    return TRUE;
}

HANDLE GetProcessHeap(void)
{
    return NULL;
}

void *HeapAlloc(HANDLE heap, DWORD flags, DWORD size)
{
    (void) heap;
    (void) flags;
    heap_blocks += heap_full ? 0U : 1U;

    return heap_full ? NULL : malloc(size);
}

BOOL HeapFree(HANDLE heap, DWORD flags, void *block)
{
    (void) heap;
    (void) flags;
    heap_blocks--;
    free(block);

    return TRUE;
}

void GlobalMemoryStatus(MEMORYSTATUS *status)
{
    status->dwAvailPhys = 8000;
}

DWORD GetTickCount(void)
{
    return 77;
}

typedef struct
{
    uint32_t at;
    uint32_t size;
} Told;

/* What the engine has been told of since it was last looked at. */
static Told told[4];
static uint32_t told_count;
/* A DOS program's guest has memory at 0, a Windows program's none. */
static bool has_megabyte = true;

static EngineProcessor *recorder_make(const EngineHost *host)
{
    uint8_t *place = NULL;

    host_expect("addresses are the host's own", host->base == NULL);
    host_expect("a DOS program's pages in a table", host->pages == plain_pages());
    host_expect("a page through the backend",
                host->page(host->context, 0, &place) ==
                        (has_megabyte ? EnginePageWrite : EnginePageNone) &&
                    (place != NULL) == has_megabyte);

    return (EngineProcessor *) told;
}

static void recorder_end(EngineProcessor *processor)
{
    (void) processor;
}

static engine_end_t recorder_run(EngineProcessor *processor, CpuDescriptor *table, GuestRegs *regs,
                                 uint32_t instructions, CpuEvent *event)
{
    (void) processor;
    (void) table;
    (void) regs;
    (void) instructions;
    (void) event;

    return EngineRan;
}

static void recorder_changed(EngineProcessor *processor, uint32_t linear, uint32_t size)
{
    host_expect("the processor that was made", processor == (EngineProcessor *) told);
    if (told_count < sizeof(told) / sizeof(told[0])) {
        told[told_count] = (Told) {linear, size};
    }
    told_count++;
}

static const Engine recorder = {.name = "recorder",
                                .make = recorder_make,
                                .end = recorder_end,
                                .run = recorder_run,
                                .changed = recorder_changed};

static Vm vm;

static uint8_t *page_at(uint32_t linear)
{
    uint8_t *place = NULL;
    engine_page_t rights = plain_page(NULL, linear, &place);

    host_expect("a page is there to be written, or not at all",
                rights == (place != NULL ? EnginePageWrite : EnginePageNone));

    return place;
}

/*
 * What the table for an engine says of the page at @p linear, which has to be so:
 * of the guest's own, past its megabyte, and of the one before it.
 */
static uint32_t entry_at(uint32_t linear)
{
    uint8_t entry = plain_pages()[linear / PLACE_PAGE];
    bool is_there = page_at(linear) == (uint8_t *) (uintptr_t) linear;
    bool is_first = page_at(linear - PLACE_PAGE) != (uint8_t *) (uintptr_t) (linear - PLACE_PAGE);

    host_expect("the table says what is there", entry == (!is_there  ? EngineTableNone
                                                          : is_first ? EngineTableFirst
                                                                     : EngineTableHere));

    return entry;
}

/* Whether @p size bytes from @p linear on are written and read; if not, none is touched. */
static bool copies(uint32_t linear, uint32_t size)
{
    uint8_t bytes[64];
    uint8_t back[64] = {0};
    uint8_t before[64] = {0};
    bool first = vm.backend->read(&vm, linear, before, 1);
    bool more = vm.backend->read(&vm, linear + size, &before[1], 1);

    for (uint32_t at = 0; at < size; at++) {
        bytes[at] = (uint8_t) (0xA1U + at);
    }
    if (!vm.backend->write(&vm, linear, bytes, size)) {
        host_expect("nor is it read", !vm.backend->read(&vm, linear, back, size));
        host_expect("nothing of it is given", back[0] == 0);
        if (first) {
            (void) vm.backend->read(&vm, linear, back, 1);
            host_expect_u32("nothing of it is written", back[0], before[0]);
        }
        return false;
    }
    host_expect("it is read", vm.backend->read(&vm, linear, back, size));
    host_expect("as it was written", memcmp(back, bytes, size) == 0);
    host_expect_u32("and no more than that", back[size], 0);
    if (more) {
        (void) vm.backend->read(&vm, linear + size, back, 1);
        host_expect_u32("nothing is written behind it", back[0], before[1]);
    }

    return true;
}

static void test_megabyte(void)
{
    uint8_t *low_at;
    uint8_t found[2];

    host_expect("a megabyte", plain_start(&vm));
    host_expect("in real mode's place", vm.low && vm.backend != NULL);
    low_at = page_at(0);
    for (uint32_t linear = 0; linear < LOW_END; linear += PLACE_PAGE) {
        host_expect("in one piece", page_at(linear) == low_at + linear);
    }
    host_expect("and no further", page_at(LOW_END) == NULL);
    host_expect("nor at the host's own", page_at((uint32_t) (uintptr_t) low_at) == NULL);
    host_expect("a table for an engine", plain_pages() != NULL);
    for (uint32_t linear = PLACE_PAGE; linear < LOW_END + PLACE_PAGE; linear += PLACE_PAGE) {
        host_expect_u32("none of it at the guest's address", entry_at(linear), EngineTableNone);
    }
    (void) vm.backend->read(&vm, HIGH_AREA - 1U, found, 2);
    host_expect("empty, and FFh behind it", found[0] == 0 && found[1] == 0xFF);
    (void) vm.backend->read(&vm, LOW_END - 1U, found, 1);
    host_expect_u32("to its end", found[0], 0xFF);

    host_expect("over the megabyte's end", copies(HIGH_AREA - 8U, 16));
    host_expect("up to the last byte", copies(LOW_END - 16U, 16));
    host_expect("not a byte further", !copies(LOW_END - 16U, 17));
    host_expect("nothing at all beyond", !copies(LOW_END, 1));
    host_expect("no pointer into it", vm.backend->host_at(&vm, 0x1000, 1) == NULL);
    host_expect("nor behind it", vm.backend->host_at(&vm, HIGH_AREA - 1U, 1) == NULL);
    host_expect("a table that the engine reads itself", vm.backend->segments_set(&vm, 1, 1, NULL));
    vm.backend->segments_clear(&vm, 1, 1);
    host_expect_u32("an eighth is left to others", vm.backend->memory_free(&vm), 7000);
}

static void test_window(void)
{
    uint8_t *low_at = page_at(0);
    uint8_t *card = VirtualAlloc(NULL, CARD_SIZE, MEM_COMMIT, PAGE_READWRITE);
    uint8_t found = 0;

    host_expect("a card's memory", card != NULL);
    host_expect("its own bytes there first", copies(PLAIN_WINDOW - 8U, 16));
    memset(card, 0x3C, CARD_SIZE);
    /* All that is left of the card, of which 64 KB go in. */
    plain_window(&card[0x10000], CARD_SIZE - 0x10000U);
    host_expect("before the window",
                page_at(PLAIN_WINDOW - PLACE_PAGE) == low_at + PLAIN_WINDOW - PLACE_PAGE);
    host_expect("its first page", page_at(PLAIN_WINDOW) == &card[0x10000]);
    host_expect("its last", page_at(PLAIN_WINDOW + 0xF000U) == &card[0x1F000]);
    host_expect("behind it", page_at(PLAIN_WINDOW + PLAIN_WINDOW_SIZE) ==
                                 low_at + PLAIN_WINDOW + PLAIN_WINDOW_SIZE);
    host_expect("into it", copies(PLAIN_WINDOW - 8U, 16));
    host_expect("half before", low_at[PLAIN_WINDOW - 1U] == 0xA8 && card[0x10000] == 0xA9);
    host_expect("out of it", copies(PLAIN_WINDOW + PLAIN_WINDOW_SIZE - 8U, 16));
    host_expect("half behind", card[0x1FFFF] == 0xA8 && card[0x20000] == 0x3C &&
                                   low_at[PLAIN_WINDOW + PLAIN_WINDOW_SIZE] == 0xA9);

    /* Near the card's end some of the 64 KB are nowhere. */
    plain_window(&card[CARD_SIZE - 0x4000U], 0x4000);
    host_expect("the last there", page_at(PLAIN_WINDOW + 0x3000U) == &card[CARD_SIZE - 0x1000U]);
    host_expect("the first that is not", page_at(PLAIN_WINDOW + 0x4000U) == NULL);
    host_expect("nor the last", page_at(PLAIN_WINDOW + 0xF000U) == NULL);
    host_expect("behind the window again", page_at(PLAIN_WINDOW + PLAIN_WINDOW_SIZE) != NULL);
    host_expect("up to the card's end", copies(PLAIN_WINDOW + 0x3FF0U, 16));
    host_expect("not over it", !copies(PLAIN_WINDOW + 0x3FF0U, 17));

    plain_window(NULL, 0);
    host_expect("the megabyte's own page", page_at(PLAIN_WINDOW) == low_at + PLAIN_WINDOW);
    (void) vm.backend->read(&vm, PLAIN_WINDOW, &found, 1);
    host_expect_u32("with what it had", found, 0xA9);
}

/* The table as blocks come, grow, shrink and go, one of them right behind another. */
static void test_table(void)
{
    const CpuBackend *backend = vm.backend;
    uint32_t first = 0;
    uint32_t second = 0;

    host_expect("two blocks", backend->memory_reserve(&vm, 0x3000, &first) &&
                                  backend->memory_reserve(&vm, 0x4000, &second));
    host_expect_u32("reserved, nothing yet", entry_at(first), EngineTableNone);
    host_expect("one page of it", backend->memory_commit(&vm, first, 1));
    host_expect_u32("the first of them", entry_at(first), EngineTableFirst);
    host_expect_u32("and no more", entry_at(first + 0x1000U), EngineTableNone);
    host_expect("all of it", backend->memory_commit(&vm, first, 0x3000));
    host_expect_u32("its first page still", entry_at(first), EngineTableFirst);
    host_expect_u32("the next one", entry_at(first + 0x1000U), EngineTableHere);
    host_expect_u32("the last one", entry_at(first + 0x2000U), EngineTableHere);
    host_expect_u32("none behind it", entry_at(first + 0x3000U), EngineTableNone);

    /* The place of the page between them is a block's too, as a kernel may give it. */
    host_expect_u32("a page between them", second - first, 0x4000);
    host_expect("the other one", backend->memory_commit(&vm, second, 0x4000));
    host_expect_u32("begins anew", entry_at(second), EngineTableFirst);
    note_pages(first + 0x3000U, PLACE_PAGE, true);
    host_expect_u32("joined to the first", plain_pages()[(first + 0x3000U) / PLACE_PAGE],
                    EngineTableHere);
    host_expect_u32("and the second to that", plain_pages()[second / PLACE_PAGE], EngineTableHere);
    note_pages(first + 0x3000U, PLACE_PAGE, false);
    host_expect_u32("alone again", entry_at(second), EngineTableFirst);

    backend->memory_shrink(&vm, second, 0x1000);
    host_expect_u32("what is left", entry_at(second), EngineTableFirst);
    host_expect_u32("what is given back", entry_at(second + 0x1000U), EngineTableNone);
    host_expect_u32("to its end", entry_at(second + 0x3000U), EngineTableNone);
    backend->memory_release(&vm, first);
    host_expect_u32("gone", entry_at(first), EngineTableNone);
    host_expect_u32("all of it", entry_at(first + 0x2000U), EngineTableNone);
    host_expect_u32("the other one stays", entry_at(second), EngineTableFirst);
    backend->memory_release(&vm, second);
    host_expect_u32("and goes", entry_at(second), EngineTableNone);
}

static void test_blocks(void)
{
    const CpuBackend *backend = vm.backend;
    uint32_t heap_before = heap_blocks;
    uint32_t first = 0;
    uint32_t second = 0;

    host_expect("a block", backend->memory_reserve(&vm, 0x3000, &first));
    host_expect_u32("reserved alone", reserved_at(first)->committed, 0);
    host_expect("which is no memory", page_at(first) == NULL && !copies(first, 1));
    host_expect("made memory", backend->memory_commit(&vm, first, 0x3000));
    host_expect_u32("all of it", reserved_at(first)->committed, 0x3000);
    host_expect("another", backend->memory_reserve(&vm, 0x4000, &second) &&
                               backend->memory_commit(&vm, second, 0x4000));
    host_expect("at the host's address", page_at(first) == (uint8_t *) (uintptr_t) first);
    host_expect("the first one's last page", page_at(first + 0x2000U) != NULL);
    host_expect("none behind it", page_at(first + 0x3000U) == NULL);
    host_expect("none before it", page_at(first - PLACE_PAGE) == NULL);
    host_expect("the second one's", page_at(second + 0x3000U) != NULL);
    host_expect("its last bytes", copies(first + 0x2FF0U, 16));
    host_expect("not one more", !copies(first + 0x2FF0U, 17));
    host_expect("a pointer to all", backend->host_at(&vm, first, 0x3000) != NULL);
    host_expect("none to more", backend->host_at(&vm, first, 0x3001) == NULL);
    host_expect("none to more from inside", backend->host_at(&vm, first + 1U, 0x3000) == NULL);
    host_expect("none to nothing", backend->host_at(&vm, first + 0x3000U, 1) == NULL);

    backend->memory_shrink(&vm, second, 0x5000);
    host_expect("a block does not grow so", page_at(second + 0x4000U) == NULL);
    backend->memory_shrink(&vm, second, 0x1000);
    host_expect("what is left of it", page_at(second) != NULL);
    host_expect("what is not", page_at(second + 0x1000U) == NULL);
    host_expect_u32("given back", reserved_at(second)->committed, 0x1000);
    host_expect("the first is as it was", page_at(first + 0x2000U) != NULL);

    backend->memory_release(&vm, first);
    host_expect("released", page_at(first) == NULL && reserved_at(first) == NULL);
    host_expect("the second is still there", page_at(second) != NULL);
    backend->memory_release(&vm, second);
    host_expect("released too", page_at(second) == NULL && reserved_at(second) == NULL);
    host_expect_u32("and what was kept of them", heap_blocks, heap_before);

    heap_full = true;
    host_expect("no block without the heap", !backend->memory_reserve(&vm, 0x1000, &first));
    heap_full = false;
    memory_full = true;
    host_expect("none without room", !backend->memory_reserve(&vm, 0x1000, &first));
    host_expect_u32("and nothing kept", heap_blocks, heap_before);
    memory_full = false;
    host_expect("one again", backend->memory_reserve(&vm, 0x1000, &first));
    memory_full = true;
    host_expect("no memory for it", !backend->memory_commit(&vm, first, 0x1000));
    host_expect("nor a megabyte", !plain_start(&vm));
    memory_full = false;
    backend->memory_release(&vm, first);
}

/* Whether the window's 64 KB, and they alone, were told of since the last look. */
static bool told_of_window(void)
{
    bool so = told_count == 1 && told[0].at == PLAIN_WINDOW && told[0].size == PLAIN_WINDOW_SIZE;

    told_count = 0;

    return so;
}

/* A card's memory as the video layer moves the window over it, and as a block. */
static void test_card(void)
{
    static const CpuClosed closed = {.linear = PLAIN_WINDOW, .size = PLAIN_WINDOW_SIZE};
    DosViewBlock *shared =
        VirtualAlloc(NULL, DOS_VIEW_MEMORY + CARD_SIZE, MEM_COMMIT, PAGE_READWRITE);
    uint8_t *card = (uint8_t *) shared + DOS_VIEW_MEMORY;
    uint32_t card_at = (uint32_t) (uintptr_t) card;
    Viewer viewer = {.block = NULL};
    uint32_t block = 0;

    host_expect("a guest on an engine", __wrap_v86_start(&vm));
    host_expect_u32("by this PC's clock", emulated.clock(), 77);
    host_expect("a block before the card's", vm.backend->memory_reserve(&vm, PLACE_PAGE, &block) &&
                                                 vm.backend->memory_commit(&vm, block, PLACE_PAGE));
    told_count = 0;
    host_expect("no card's memory yet", !__wrap_viewer_window(&viewer, 0) && told_count == 0);
    host_expect("the guest's own", __wrap_viewer_window(&viewer, VIDEO_WINDOW_OWN));
    host_expect("which is told", told_of_window());
    host_expect("nor the card's as a block", page_at(card_at) == NULL);

    viewer.block = shared;
    shared->memory = CARD_SIZE;
    host_expect("the card's first part", __wrap_viewer_window(&viewer, 0));
    host_expect("in the window", page_at(PLAIN_WINDOW) == card);
    host_expect("its memory whole", page_at(card_at) == card);
    host_expect_u32("in the table too", entry_at(card_at), EngineTableFirst);
    host_expect_u32("all of it", entry_at(card_at + CARD_SIZE - PLACE_PAGE), EngineTableHere);
    host_expect("to its end", page_at(card_at + CARD_SIZE - PLACE_PAGE) != NULL &&
                                  page_at(card_at + CARD_SIZE) == NULL);
    host_expect("the block is still there", page_at(block) != NULL);
    host_expect("both are told", told_count == 2 && told[0].at == card_at &&
                                     told[0].size == CARD_SIZE && told[1].at == PLAIN_WINDOW);
    told_count = 0;
    host_expect("another part", __wrap_viewer_window(&viewer, 0x10000));
    host_expect("in its place", page_at(PLAIN_WINDOW + 0x1000U) == &card[0x11000]);
    host_expect("the window alone is told", told_of_window());

    /* No place in the card, and nothing is changed. */
    host_expect("a part behind its end", !__wrap_viewer_window(&viewer, CARD_SIZE));
    host_expect("the window where it was",
                page_at(PLAIN_WINDOW) == &card[0x10000] && told_count == 0);
    host_expect("the last part", __wrap_viewer_window(&viewer, CARD_SIZE - 0x4000U));
    host_expect("with nothing behind it",
                page_at(PLAIN_WINDOW + 0x3000U) != NULL && page_at(PLAIN_WINDOW + 0x4000U) == NULL);
    told_count = 0;

    /* Closed as the video layer closes it, then opened for one instruction without its word. */
    host_expect("closed", __wrap_viewer_window(&viewer, VIDEO_WINDOW_CLOSED) && told_of_window());
    vm.closed = &closed;
    host_expect("opened", __wrap_viewer_window(&viewer, 0) && told_of_window());
    host_expect("the guest finds it open", vm.closed == NULL);
    host_expect("closed again", __wrap_viewer_window(&viewer, VIDEO_WINDOW_CLOSED));
    host_expect("the guest finds it so", vm.closed == &closed);

    vm.backend->memory_release(&vm, block);
    host_expect("the card's stays without the block",
                page_at(block) == NULL && page_at(card_at) == card);
}

/* A Windows program's guest, in a process of its own as it were. */
static void test_task(void)
{
    static CpuSegments segments;
    const CpuBackend *backend;
    uint32_t block = 0;
    uint8_t stub = 0;

    low = NULL;
    blocks = NULL;
    table = NULL;
    vm = (Vm) {.mode = CpuModeReal};
    has_megabyte = false;
    host_expect("a task on an engine", __wrap_pm16_start(&vm, &segments));
    backend = vm.backend;
    host_expect("in protected mode, a level at a time",
                vm.mode == CpuModeProtected && !vm.low && backend->run != NULL);
    host_expect("with its interrupts on", vm.interrupts);
    host_expect("over the table it was given", vm.segments == &segments);
    host_expect_u32("by this PC's clock", ((const Emulated *) backend)->clock(), 77);
    host_expect("a place that calls into it come back to",
                cpu_read(&vm, vm.return_cs, vm.return_ip, &stub, 1) && stub == 0xF4);
    host_expect("no megabyte", page_at(0) == NULL && page_at(LOW_END - PLACE_PAGE) == NULL);
    host_expect("nor a table, which nothing of 16 bits is looked up in", plain_pages() == NULL);
    host_expect("nor anything to copy there", !copies(0x1000, 16));

    /* Two selectors' worth of addresses, and as much memory as was asked for. */
    host_expect("a block", backend->memory_reserve(&vm, 0x20000, &block));
    host_expect("which is no memory yet", page_at(block) == NULL);
    told_count = 0;
    host_expect("made memory", backend->memory_commit(&vm, block, 0x2000));
    host_expect("which the engine is told",
                told_count == 1 && told[0].at == block && told[0].size == 0x2000);
    host_expect("up to its end", page_at(block + 0x1000U) != NULL && copies(block + 0x1FF0U, 16));
    host_expect("and no further", page_at(block + 0x2000U) == NULL);
    host_expect("not a byte", !copies(block + 0x1FF0U, 17));
    host_expect("a pointer to all of it", backend->host_at(&vm, block, 0x2000) != NULL);
    host_expect("none to more", backend->host_at(&vm, block, 0x2001) == NULL);
    host_expect("grown where it is", backend->memory_commit(&vm, block, 0x5000) &&
                                         page_at(block + 0x4000U) != NULL &&
                                         page_at(block + 0x5000U) == NULL);
    host_expect("what it has it keeps",
                backend->memory_commit(&vm, block, 0x1000) && page_at(block + 0x4000U) != NULL);
    host_expect("from its first byte on alone",
                !backend->memory_commit(&vm, block + 0x5000U, 0x1000) &&
                    page_at(block + 0x5000U) == NULL);
    backend->memory_release(&vm, block);
    host_expect("and gone", page_at(block) == NULL && reserved_at(block) == NULL);
}

/* The engine's own memory comes from the program's heap, and goes back there. */
static void test_engine_heap(void)
{
    uint32_t before = heap_blocks;
    uint8_t *bytes = engine_malloc(100);

    host_expect("a block of the heap", bytes != NULL && heap_blocks == before + 1U);
    engine_free(NULL);
    host_expect("nothing is no block", heap_blocks == before + 1U);
    engine_free(bytes);
    host_expect("given back", heap_blocks == before);
}

void test_engine_plain(void)
{
    void *probe = mmap((void *) (uintptr_t) PLACES, PLACES_END - PLACES, PROT_NONE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);

    if (probe != (void *) (uintptr_t) PLACES) {
        printf("this machine has no room at a guest's addresses: left out\n");
        return;
    }
    test_megabyte();
    test_window();
    test_table();
    test_blocks();
    test_card();
    test_task();
    test_engine_heap();
}

#else

#include <stdio.h>

#include "engine_test.h"

void test_engine_plain(void)
{
    printf("this machine has no memory to give as Linux does: left out\n");
}

#endif
