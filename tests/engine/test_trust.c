/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An engine's ways through a flat program, held to each other. Where the
 * host keeps the program's memory at the program's own addresses
 * (EngineHost.own_size), Tiny386 has a loop of its own for it, which looks
 * nothing up before an access and leaves what it does not know to the whole one.
 * test_native.c holds the whole one to a real processor. Here random programs
 * run on both, each on a memory of its own with the same in it, and have to come
 * out the same: the registers and the flags, the x87, the memory, and the fault
 * that ends them.
 *
 * What the host's processor refuses is a signal here, and handled as W32HOST
 * handles it: the engine is left, hears of the page, and begins again.
 *
 * The table (EngineHost.pages) gives the same loop to a host whose own memory
 * lies between the program's. It is held to the whole loop in the same way, and
 * to more: nothing is ever refused, and it comes back in time.
 */

/* The signals and the memory calls are not in standard C. */
#define _GNU_SOURCE

#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>

#include "cpu.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"

#define PROGRAMS 200000U
#define SEED 0x20261230U
/* No program goes on for longer; one that does is left out. */
#define STEPS_MOST 300U
/* What a host with a table asks for at a time, at the least, and then not to the last one. */
#define STRETCH_LEAST 64U
#define EVERY_STEP 0x7FFFFFFFU
/* Nor on the quick way, where it would run for as long as it likes: seconds. */
#define PROGRAM_SECONDS 3U
#define NO_END 0xFFU

/* All 4 GB of a guest's, and what an access at their end goes over to. */
#define WHOLE_SIZE (((size_t) 1 << 32) + 0x10000U)
/* Sixteen pages of them are there, by what may be done with each. */
#define AREA_AT 0x00400000U
#define AREA_PAGES 16U
#define AREA_SIZE (AREA_PAGES * ENGINE_PAGE_SIZE)
/*
 * Most programs begin here, and not at the page's start, where what is pushed or
 * stored over its end would be; some just before a page that is not there.
 */
#define CODE_AT (AREA_AT + 0x400U)
#define EDGE_AT (AREA_AT + PAGE_CLOSED * ENGINE_PAGE_SIZE)
#define PAGE_READ_ONLY 8U
/* The host's own is between two that nobody has, as W32HOST is. */
#define PAGE_CLOSED 11U
#define PAGE_OWN 12U
#define PAGE_GUARD 13U
#define STACK_AT (AREA_AT + 14U * ENGINE_PAGE_SIZE)
#define STACK_SIZE (2U * ENGINE_PAGE_SIZE)
#define OWN_AT (AREA_AT + PAGE_OWN * ENGINE_PAGE_SIZE)
/* What the host has there. */
#define OWN_BYTE 0x90U

#define BLOCK_AT (AREA_AT + 2U * ENGINE_PAGE_SIZE)
#define BLOCK_SIZE 0x40U
#define HALT 0xF4U
#define INC_EAX 0x40U
#define PROTECTION_FAULT 13U
#define PAGE_FAULT 14U
/* What a host says of when it does not know what has changed. */
#define ALL_MEMORY 0xFFFFFFFFU
#define INSTRUCTION_MOST 15U
/* PUSHA's, or an ENTER's of 31 levels. */
#define PUSHED_MOST 132U
#define PROGRAM_MOST 96U

/* Segments of 16 bits that have no end either, for a few of the programs. */
#define SMALL_CODE 0x0BU
#define SMALL_DATA 0x13U
#define USER_CODE 0x1BU
#define USER_DATA 0x23U
#define THREAD_DATA 0x33U
#define SYSTEM_ENTRIES 9U
#define FLAT_CODE ((CpuDescriptor) {0x0000FFFFU, 0x00CFFB00U})
#define FLAT_DATA ((CpuDescriptor) {0x0000FFFFU, 0x00CFF300U})
#define FLAGS_DRAWN 0x00000CD5U
#define FLAG_FIXED 0x00000002U

/* One of the two, and its memory. */
typedef struct
{
    uint8_t *memory;
    uint32_t asked;
    CpuDescriptor system[SYSTEM_ENTRIES];
    EngineProcessor *processor;
} Way;

static Way whole;
static Way quick;
/* Which way the quick one is, and its table. */
static bool is_by_table;
static uint8_t table[ENGINE_PAGES];
/* Which of the area's pages the program has no more (test_page_goes()). */
static uint32_t page_gone = AREA_PAGES;
static sigjmp_buf outside;
static volatile uint32_t outside_at;
static uint32_t random_state;

static uint32_t next(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;

    return random_state;
}

static uint32_t below(uint32_t end)
{
    return (uint32_t) (((uint64_t) next() * end) >> 32);
}

static engine_page_t page_of(uint32_t linear)
{
    uint32_t number = (linear - AREA_AT) / ENGINE_PAGE_SIZE;

    if (number >= AREA_PAGES || number == PAGE_CLOSED || number == PAGE_OWN ||
        number == PAGE_GUARD || number == page_gone) {
        return EnginePageNone;
    }

    return number == PAGE_READ_ONLY ? EnginePageRead : EnginePageWrite;
}

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    Way *way = context;

    way->asked++;
    *place_out = &way->memory[linear];

    return page_of(linear);
}

static void leave(int number, siginfo_t *information, void *context)
{
    (void) number;
    host_expect("no page is touched that is not in the table", !is_by_table);
    keep_what_was_raised(context);
    outside_at = (uint32_t) ((uint8_t *) information->si_addr - quick.memory);
    siglongjmp(outside, 1);
}

static void leave_endless(int number)
{
    (void) number;
    siglongjmp(outside, 2);
}

/* By the pages that may be written, for the table has no word for one that is only to be read. */
static void fill_table(void)
{
    memset(table, EngineTableNone, sizeof(table));
    for (uint32_t number = 0; number < AREA_PAGES; number++) {
        uint32_t linear = AREA_AT + number * ENGINE_PAGE_SIZE;
        uint8_t *entry = &table[linear / ENGINE_PAGE_SIZE];

        if (page_of(linear) == EnginePageWrite) {
            entry[0] = entry[-1] != EngineTableNone ? EngineTableHere : EngineTableFirst;
        }
    }
}

static void make_way(Way *way, bool is_quick)
{
    EngineHost host = {.page = page, .context = way};

    way->memory =
        mmap(NULL, WHOLE_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    host_expect("the guest's 4 GB", way->memory != MAP_FAILED);
    host.base = way->memory;
    if (is_quick && is_by_table) {
        fill_table();
        host.pages = table;
    } else if (is_quick) {
        host.own_from = OWN_AT;
        host.own_size = ENGINE_PAGE_SIZE;
    }
    way->system[1] = (CpuDescriptor) {0x0000FFFFU, 0x008FFB00U};
    way->system[2] = (CpuDescriptor) {0x0000FFFFU, 0x008FF300U};
    way->system[3] = FLAT_CODE;
    way->system[4] = FLAT_DATA;
    way->system[6] =
        (CpuDescriptor) {(BLOCK_AT << 16) | (BLOCK_SIZE - 1U),
                         (BLOCK_AT >> 16 & 0xFFU) | 0x0040F300U | (BLOCK_AT & 0xFF000000U)};
    way->processor = tiny386_engine.make(&host);
    host_expect("a processor", way->processor != NULL);
    tiny386_engine.system(way->processor, way->system, SYSTEM_ENTRIES);
}

static void open_pages(Way *way, bool is_to_fill)
{
    for (uint32_t number = 0; number < AREA_PAGES; number++) {
        uint32_t linear = AREA_AT + number * ENGINE_PAGE_SIZE;
        engine_page_t may = page_of(linear);
        int rights = may == EnginePageNone ? PROT_NONE : PROT_READ;

        /* W32HOST's own image is there, for its processor. */
        if (is_to_fill || may == EnginePageWrite || number == PAGE_OWN) {
            rights = PROT_READ | PROT_WRITE;
        }
        (void) mprotect(&way->memory[linear], ENGINE_PAGE_SIZE, rights);
    }
}

/* A number that a program may well have: into its memory, near a page's end, small, or any. */
static uint32_t draw_number(void)
{
    static const uint32_t edges[] = {0,       1,       0xFFFFFFFFU, 0x7FFFFFFFU, 0x80000000U,
                                     0xFFFFU, 0x8000U, 0xFFU,       0x80U};

    switch (below(8)) {
    case 0:
        return next();
    case 1:
        return edges[below(sizeof(edges) / sizeof(edges[0]))];
    case 2:
        return below(64);
    case 3:
        return AREA_AT + (1U + below(AREA_PAGES)) * ENGINE_PAGE_SIZE - below(12);
    case 4:
        return CODE_AT + below(PROGRAM_MOST);
    default:
        return AREA_AT + (below(AREA_SIZE) & ~3U);
    }
}

static void fill(uint32_t from, uint32_t size)
{
    for (uint32_t at = 0; at < size; at += 4) {
        uint32_t number = draw_number();

        memcpy(&whole.memory[from + at], &number, sizeof(number));
    }
}

static uint32_t put(uint8_t *to, uint32_t number, uint32_t size)
{
    memcpy(to, &number, size);

    return size;
}

/* The operand's byte, and what follows it: a register, or memory by one that may lead there. */
static uint32_t draw_operand(uint8_t *to, uint32_t group)
{
    uint32_t reg = (group < 8 ? group : below(8)) << 3;
    uint32_t base = below(8);
    uint32_t length = 1;

    switch (below(6)) {
    case 0:
    case 1:
        to[0] = (uint8_t) (0xC0U | reg | base);
        return 1;
    case 2:
        /* No register: a place in memory. */
        to[0] = (uint8_t) (reg | 5U);
        return 1U + put(&to[1], draw_number(), 4);
    case 3:
        to[0] = (uint8_t) (reg | base);
        if (base == 4) {
            to[length++] = (uint8_t) next();
        }
        if (base == 5 || (base == 4 && (to[1] & 7U) == 5)) {
            length += put(&to[length], draw_number(), 4);
        }
        return length;
    case 4:
        to[0] = (uint8_t) (0x40U | reg | base);
        if (base == 4) {
            to[length++] = below(2) != 0 ? 0x24 : (uint8_t) next();
        }
        to[length++] = (uint8_t) next();
        return length;
    default:
        to[0] = (uint8_t) (0x80U | reg | base);
        if (base == 4) {
            to[length++] = below(2) != 0 ? 0x24 : (uint8_t) next();
        }
        return length + put(&to[length], below(2) != 0 ? below(256) - 128U : next(), 4);
    }
}

/* What follows an opcode of one byte: an operand, then so many bytes; or an address' size. */
static bool has_operand(uint32_t opcode)
{
    return (opcode < 0x40U && (opcode & 7U) < 4U) || (opcode >= 0x80U && opcode < 0x90U) ||
           opcode == 0x62U || opcode == 0x63U || opcode == 0x69U || opcode == 0x6BU ||
           (opcode >= 0xC0U && opcode < 0xC2U) || (opcode >= 0xC4U && opcode < 0xC8U) ||
           (opcode >= 0xD0U && opcode < 0xD4U) || (opcode >= 0xD8U && opcode < 0xE0U) ||
           opcode == 0xF6U || opcode == 0xF7U || opcode >= 0xFEU;
}

static uint32_t immediate_size(uint32_t opcode, uint32_t word)
{
    if (opcode < 0x40U) {
        return (opcode & 7U) == 4U ? 1 : (opcode & 7U) == 5U ? word : 0;
    }
    switch (opcode) {
    case 0x68:
    case 0x69:
    case 0x81:
    case 0xA9:
    case 0xC7:
    case 0xE8:
    case 0xE9:
        return word;
    case 0xA0:
    case 0xA1:
    case 0xA2:
    case 0xA3:
        return 4;
    case 0xC2:
    case 0xCA:
        return 2;
    case 0xC8:
        return 3;
    case 0x9A:
    case 0xEA:
        return 2U + word;
    case 0x6A:
    case 0x6B:
    case 0x80:
    case 0x82:
    case 0x83:
    case 0xA8:
    case 0xC0:
    case 0xC1:
    case 0xC6:
    case 0xCD:
    case 0xD4:
    case 0xD5:
    case 0xEB:
        return 1;
    default:
        if (opcode >= 0xB0U && opcode < 0xC0U) {
            return opcode < 0xB8U ? 1 : word;
        }
        return (opcode >= 0x70U && opcode < 0x80U) || (opcode >= 0xE0U && opcode < 0xE8U) ? 1 : 0;
    }
}

/* What programs are mostly made of. */
static const uint8_t common[] = {
    0x01, 0x03, 0x09, 0x0B, 0x21, 0x23, 0x29, 0x2B, 0x31, 0x33, 0x39, 0x3B, 0x38, 0x3A,
    0x3C, 0x3D, 0x40, 0x46, 0x48, 0x4F, 0x50, 0x56, 0x58, 0x5E, 0x68, 0x6A, 0x80, 0x81,
    0x83, 0x84, 0x85, 0x88, 0x89, 0x8A, 0x8B, 0x8B, 0x8B, 0x8D, 0xA1, 0xA3, 0xA5, 0xA8,
    0xAB, 0xB8, 0xC1, 0xC3, 0xC6, 0xC7, 0xD1, 0xD3, 0xE8, 0xEB, 0xF6, 0xF7, 0xFF, 0x74,
    0x75, 0x72, 0x73, 0x76, 0x77, 0x78, 0x79, 0x7C, 0x7D, 0x7E, 0x7F,
};

static bool compares(const uint8_t *code, uint32_t opcode)
{
    return (opcode >= 0x38U && opcode < 0x3EU) || opcode == 0x84U || opcode == 0x85U ||
           opcode == 0xA8U || opcode == 0xA9U ||
           (opcode >= 0x80U && opcode < 0x84U && (code[0] >> 3 & 7U) == 7U);
}

/*
 * What the quick way does of what has a prefix: a string's round, or more of
 * them, and the first dwords of the thread's block.
 */
static uint32_t draw_prefixed(uint8_t *to)
{
    static const uint8_t strings[] = {0xA4, 0xA5, 0xA6, 0xA7, 0xAA, 0xAB, 0xAE, 0xAF};
    static const uint8_t accesses[] = {0xA1, 0xA3, 0x8B, 0x89, 0xFF, 0x8F};
    uint32_t access = accesses[below(sizeof(accesses))];
    uint32_t reg = access == 0xFFU ? 6 : access == 0x8FU ? 0 : below(8);
    uint32_t length = 2;

    if (below(2) != 0) {
        to[0] = below(3) != 0 ? 0xF3 : 0xF2;
        to[1] = strings[below(sizeof(strings))];
        return length;
    }
    to[0] = 0x64;
    to[1] = (uint8_t) access;
    if (access != 0xA1U && access != 0xA3U) {
        if (below(4) == 0) {
            return length + draw_operand(&to[length], below(4) != 0 ? reg : 8);
        }
        to[length++] = (uint8_t) (reg << 3 | 5U);
    }

    return length + put(&to[length], below(8) != 0 ? below(BLOCK_SIZE + 4U) : draw_number(), 4);
}

static uint32_t draw_instruction(uint8_t *to, uint32_t code_at)
{
    static const uint8_t prefixes[] = {0x26, 0x2E, 0x36, 0x3E, 0x64, 0x64, 0x64, 0x65,
                                       0x67, 0xF0, 0xF2, 0xF3, 0xF3, 0xF3, 0xF3};
    uint32_t word = 4;
    uint32_t length = 0;
    uint32_t opcode;
    uint32_t operand;
    uint32_t size;

    if (below(24) == 0) {
        return draw_prefixed(to);
    }
    if (below(16) == 0) {
        to[length++] = prefixes[below(sizeof(prefixes))];
    }
    if (below(6) == 0) {
        to[length++] = 0x66;
        word = 2;
    }
    if (below(8) == 0) {
        /* Two bytes: a jump, a bit, a wider load, or anything. */
        opcode = below(2) != 0 ? 0x80U + below(0x50) : below(256);
        to[length++] = 0x0F;
        to[length++] = (uint8_t) opcode;
        if (opcode >= 0x80U && opcode < 0x90U) {
            return length + put(&to[length], below(8) != 0 ? below(24) : next(), word);
        }
        length += draw_operand(&to[length], 8);
        if (opcode == 0xA4U || opcode == 0xACU || opcode == 0xBAU) {
            to[length++] = (uint8_t) next();
        }
        return length;
    }
    opcode = below(4) == 0 ? below(256) : common[below(sizeof(common))];
    to[length++] = (uint8_t) opcode;
    operand = length;
    if (has_operand(opcode)) {
        length += draw_operand(&to[length], 8);
    }
    size = immediate_size(opcode, word);
    if ((opcode == 0xF6U || opcode == 0xF7U) && (to[operand] >> 3 & 7U) < 2U) {
        size = opcode == 0xF6U ? 1 : word;
    }
    if (size == 1 && (opcode & 0xF0U) == 0x70U) {
        to[length++] = (uint8_t) (below(4) != 0 ? below(16) : next());
    } else if (opcode == 0xE8U || opcode == 0xE9U) {
        length += put(&to[length], below(8) != 0 ? below(24) : OWN_AT - code_at, size);
    } else if (size == 4) {
        length += put(&to[length], draw_number(), 4);
    } else {
        for (uint32_t at = 0; at < size; at++) {
            to[length++] = (uint8_t) next();
        }
    }
    if (compares(&to[operand], opcode) && below(4) != 0) {
        to[length++] = (uint8_t) (0x70U + below(16));
        to[length++] = (uint8_t) below(16);
    }

    return length;
}

/* What both ways did with a program. */
typedef struct
{
    uint8_t code[PROGRAM_MOST + INSTRUCTION_MOST];
    GuestRegs before;
    GuestRegs whole_regs;
    GuestRegs quick_regs;
    CpuEvent whole_event;
    CpuEvent quick_event;
} Seen;

static void draw_program(Seen *seen)
{
    GuestRegs *regs = &seen->before;
    uint32_t code_at = below(8) == 0 ? EDGE_AT - 1U - below(48) : CODE_AT;
    uint32_t left = (code_at | (ENGINE_PAGE_SIZE - 1U)) + 1U - code_at;
    uint32_t length = 0;

    while (length < PROGRAM_MOST - 16U && below(24) != 0) {
        length += draw_instruction(&seen->code[length], code_at);
    }
    memset(&seen->code[length], HALT, sizeof(seen->code) - length);
    left = left < sizeof(seen->code) ? left : (uint32_t) sizeof(seen->code);
    memcpy(&whole.memory[code_at], seen->code, left);
    memcpy(&quick.memory[code_at], seen->code, left);
    *regs =
        (GuestRegs) {.eax = draw_number(),
                     .ecx = below(2) != 0 ? below(80) : draw_number(),
                     .edx = draw_number(),
                     .ebx = draw_number(),
                     .esp = below(16) == 0 ? draw_number() : STACK_AT + (below(STACK_SIZE) & ~3U),
                     .ebp = draw_number(),
                     .esi = draw_number(),
                     .edi = draw_number(),
                     .eip = code_at,
                     .eflags = (next() & FLAGS_DRAWN) | FLAG_FIXED | CPU_FLAG_INTERRUPT,
                     .cs = below(64) == 0 ? SMALL_CODE : USER_CODE,
                     .ss = below(64) == 0 ? SMALL_DATA : USER_DATA,
                     .ds = below(64) == 0 ? THREAD_DATA : USER_DATA,
                     .es = below(64) == 0 ? 0 : USER_DATA,
                     .fs = THREAD_DATA};
    /* Few string instructions go downwards. */
    if (below(4) != 0) {
        regs->eflags &= ~0x400U;
    }
    if (below(64) == 0) {
        regs->eflags |= CPU_FLAG_TRAP;
    }
    seen->whole_regs = seen->quick_regs = seen->before;
    seen->whole_event = seen->quick_event = (CpuEvent) {NO_END, 0, 0};
}

static engine_end_t run_quick(GuestRegs *regs, CpuEvent *event)
{
    engine_end_t end;

    (void) alarm(PROGRAM_SECONDS);
    for (;;) {
        int left = sigsetjmp(outside, 0);

        if (left == 0) {
            /* It may rest in between, and a host has it go on. */
            do {
                end = tiny386_engine.run(quick.processor, NULL, regs,
                                         is_by_table ? STRETCH_LEAST : EVERY_STEP, event);
            } while (end == EngineRan);
            break;
        }
        tiny386_engine.left(quick.processor, regs);
        if (left == 2) {
            *event = (CpuEvent) {NO_END, 0, 0};
            end = EngineRan;
            break;
        }
        tiny386_engine.changed(quick.processor, outside_at, 1);
    }
    (void) alarm(0);

    return end;
}

static void print_regs(const char *who, const GuestRegs *regs, const CpuEvent *event)
{
    printf("    %-7s eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x esp %08x\n"
           "            eip %08x flags %05x ds %02x es %02x fs %02x gs %02x",
           who, regs->eax, regs->ebx, regs->ecx, regs->edx, regs->esi, regs->edi, regs->ebp,
           regs->esp, regs->eip, regs->eflags, regs->ds, regs->es, regs->fs, regs->gs);
    if (event != NULL) {
        printf("; fault %u error %x at %08x", event->vector, event->error, event->address);
    }
    printf("\n");
}

static void report(uint32_t number, const Seen *seen, const char *differs)
{
    printf("program %u differs in %s:", number, differs);
    for (uint32_t at = 0; at < PROGRAM_MOST && memcmp(&seen->code[at], "\xF4\xF4\xF4\xF4", 4) != 0;
         at++) {
        printf(" %02X", seen->code[at]);
    }
    printf("\n");
    print_regs("before", &seen->before, NULL);
    print_regs("whole", &seen->whole_regs, &seen->whole_event);
    print_regs("quick", &seen->quick_regs, &seen->quick_event);
    for (uint32_t at = AREA_AT, shown = 0; at < AREA_AT + AREA_SIZE && shown < 8; at++) {
        if ((page_of(at) != EnginePageNone) && whole.memory[at] != quick.memory[at]) {
            printf("    at %08x %02x and %02x\n", at, whole.memory[at], quick.memory[at]);
            shown++;
        }
    }
}

/* The pages that both have, and that the host's own was not written. */
static bool is_memory_same(void)
{
    static uint8_t own[ENGINE_PAGE_SIZE];

    if (own[0] == 0) {
        memset(own, OWN_BYTE, sizeof(own));
    }

    return memcmp(&whole.memory[AREA_AT], &quick.memory[AREA_AT], PAGE_CLOSED * ENGINE_PAGE_SIZE) ==
               0 &&
           memcmp(&whole.memory[STACK_AT], &quick.memory[STACK_AT], STACK_SIZE) == 0 &&
           memcmp(&quick.memory[OWN_AT], own, sizeof(own)) == 0;
}

static void make_same(void)
{
    EngineX87 x87;

    for (uint32_t number = 0; number < AREA_PAGES; number++) {
        uint32_t linear = AREA_AT + number * ENGINE_PAGE_SIZE;

        if (page_of(linear) == EnginePageWrite) {
            memcpy(&quick.memory[linear], &whole.memory[linear], ENGINE_PAGE_SIZE);
        }
    }
    memset(&quick.memory[OWN_AT], OWN_BYTE, ENGINE_PAGE_SIZE);
    /* Both take it: what a processor keeps and what it gives can be two forms of one number. */
    tiny386_engine.x87_give(whole.processor, &x87);
    tiny386_engine.x87_take(whole.processor, &x87);
    tiny386_engine.x87_take(quick.processor, &x87);
}

/*
 * Whether an instruction had stored over itself by the time that it faulted: a
 * string's, or a frame that was pushed over it. Looked at once more, as the quick
 * way does, it is another one, and there is nothing to compare. Asked between the
 * two runs, while the other memory is as this one was before.
 */
static bool is_overwritten(const Seen *seen)
{
    for (uint32_t at = seen->whole_regs.eip; at != seen->whole_regs.eip + INSTRUCTION_MOST; at++) {
        if (page_of(at) != EnginePageNone && whole.memory[at] != quick.memory[at]) {
            return true;
        }
    }

    return false;
}

/*
 * Whether each way names another page of the two that an instruction is refused.
 * The one that asks does it in an order of its own, a far return's upper dword
 * first; the other learns of the page that is touched first.
 */
static bool is_other_page(const Seen *seen)
{
    return seen->whole_event.vector == PAGE_FAULT && seen->quick_event.vector == PAGE_FAULT &&
           seen->whole_event.error == seen->quick_event.error &&
           page_of(seen->whole_event.address) == EnginePageNone &&
           page_of(seen->quick_event.address) == EnginePageNone &&
           memcmp(&seen->whole_regs, &seen->quick_regs, sizeof(seen->whole_regs)) == 0;
}

/* What an instruction pushed before it was refused a page is below the stack: nobody's. */
static void drop_pushed(const Seen *seen)
{
    for (uint32_t at = seen->whole_regs.esp - PUSHED_MOST;
         seen->whole_event.vector == PAGE_FAULT && at != seen->whole_regs.esp; at++) {
        if (page_of(at) == EnginePageWrite) {
            quick.memory[at] = whole.memory[at];
        }
    }
}

/* An x87's state, all of it. */
static bool is_x87_same(void)
{
    EngineX87 one;
    EngineX87 other;

    tiny386_engine.x87_give(whole.processor, &one);
    tiny386_engine.x87_give(quick.processor, &other);

    return memcmp(&one, &other, sizeof(one)) == 0;
}

/* Nothing is asked before an access: of these pages nobody hears. */
static void test_asks_nothing(void)
{
    static const uint8_t code[] = {
        0xA1, 0x00, 0x30, 0x40, 0x00, 0xA3, 0x00, 0x40, 0x40, 0x00, /* one page to the next */
        0x50, 0x58, 0x39, 0xC0, 0x74, 0x01, 0xF4, 0xF4,
    };
    GuestRegs regs = {.esp = STACK_AT + 0x100U,
                      .eip = CODE_AT,
                      .cs = USER_CODE,
                      .ss = USER_DATA,
                      .ds = USER_DATA,
                      .es = USER_DATA};
    CpuEvent event;

    memcpy(&quick.memory[CODE_AT], code, sizeof(code));
    quick.asked = 0;
    (void) run_quick(&regs, &event);
    host_expect_u32("it ends at the last of its instructions", regs.eip,
                    CODE_AT + sizeof(code) - 1U);
    /* That of the HLT, for behind a fault an instruction's own pages are looked at. */
    host_expect_u32("pages asked about", quick.asked, 1);
}

/*
 * One program in both ways: what it leaves otherwise, or NULL. Nothing is to be
 * said of one without an end, and of what cannot be begun again.
 */
static const char *run_both(Seen *seen, bool *is_left_out)
{
    const char *differs = NULL;
    bool is_other_code;

    *is_left_out = tiny386_engine.run(whole.processor, NULL, &seen->whole_regs, STEPS_MOST,
                                      &seen->whole_event) == EngineRan;
    if (*is_left_out) {
        return NULL;
    }
    is_other_code = is_overwritten(seen);
    (void) run_quick(&seen->quick_regs, &seen->quick_event);
    if (!is_by_table) {
        drop_pushed(seen);
    }
    if (memcmp(&seen->whole_event, &seen->quick_event, sizeof(seen->whole_event)) != 0) {
        differs = "the fault";
    } else if (memcmp(&seen->whole_regs, &seen->quick_regs, sizeof(seen->whole_regs)) != 0) {
        differs = "the registers";
    } else if (!is_memory_same()) {
        differs = "memory";
    } else if (!is_x87_same()) {
        differs = "the x87";
    }
    *is_left_out = differs != NULL && (is_other_code || (!is_by_table && is_other_page(seen)));

    return *is_left_out ? NULL : differs;
}

/* What the random programs come to too seldom, each in both ways. */
#define SOME_STACK (STACK_AT + 0x100U)

static const struct
{
    const char *what;
    uint8_t code[9];
    uint32_t ecx;
    uint32_t esi;
    uint32_t edi;
} programs[] = {
    /* pop dword fs:[esp + disp32], with the block's 10h for ESP as it is before; hlt */
    {"a POP into the thread's block by ESP",
     {0x64, 0x8F, 0x84, 0x24, (uint8_t) (0x10U - SOME_STACK), (uint8_t) ((0x10U - SOME_STACK) >> 8),
      (uint8_t) ((0x10U - SOME_STACK) >> 16), (uint8_t) ((0x10U - SOME_STACK) >> 24), HALT},
     0,
     0,
     0},
    /* rep movsd; hlt. What is copied twice, once it is begun again, is moved twice. */
    {"a copy over itself up to a page that is not there",
     {0xF3, 0xA5, HALT},
     0x20,
     EDGE_AT - 0x40U,
     EDGE_AT - 0x44U},
    {"one of bytes", {0xF3, 0xA4, HALT}, 0x80, EDGE_AT - 0x31U, EDGE_AT - 0x33U},
    {"one of words", {0x66, 0xF3, 0xA5, HALT}, 0x80, EDGE_AT - 0x32U, EDGE_AT - 0x34U},
};

static void test_programs(void)
{
    for (size_t number = 0; number < sizeof(programs) / sizeof(programs[0]); number++) {
        static Seen seen;
        const char *differs;
        bool is_left_out;

        memcpy(&whole.memory[CODE_AT], programs[number].code, sizeof(programs[number].code));
        fill(EDGE_AT - ENGINE_PAGE_SIZE, ENGINE_PAGE_SIZE);
        make_same();
        seen.before = (GuestRegs) {.ecx = programs[number].ecx,
                                   .esi = programs[number].esi,
                                   .edi = programs[number].edi,
                                   .esp = SOME_STACK,
                                   .eip = CODE_AT,
                                   .eflags = FLAG_FIXED | CPU_FLAG_INTERRUPT,
                                   .cs = USER_CODE,
                                   .ss = USER_DATA,
                                   .ds = USER_DATA,
                                   .es = USER_DATA,
                                   .fs = THREAD_DATA};
        seen.whole_regs = seen.quick_regs = seen.before;
        differs = run_both(&seen, &is_left_out);
        host_expect(programs[number].what, differs == NULL && !is_left_out);
    }
}

#define READ_ONLY_AT (AREA_AT + PAGE_READ_ONLY * ENGINE_PAGE_SIZE)

/*
 * What a processor stores though nothing changes, and what changes something
 * besides, at [EBX] in a page that is only to be read: by no places, for CL is 0,
 * by an exchange that does not come to be, and by a frame whose end alone is
 * there. A fault, with nothing done.
 */
static const struct
{
    const char *what;
    uint8_t code[4];
} stores[] = {
    {"ROL by nothing", {0xD3, 0x03}},
    {"ROR by nothing", {0xD3, 0x0B}},
    {"RCL by nothing", {0xD3, 0x13}},
    {"RCR by nothing", {0xD3, 0x1B}},
    {"SHL by nothing", {0xD3, 0x23}},
    {"SHR by nothing", {0xD3, 0x2B}},
    {"SAR by nothing", {0xD3, 0x3B}},
    {"SHLD by nothing", {0x0F, 0xA5, 0x13}},
    {"SHRD by nothing", {0x0F, 0xAD, 0x13}},
    {"a CMPXCHG that fails", {0x0F, 0xB1, 0x13}},
    {"an ARPL that would set a flag", {0x63, 0x13}},
    {"a POP", {0x8F, 0x03}},
    {"an ENTER of 100h bytes", {0xC8, 0x00, 0x01, 0x00}},
};

static void test_stores(void)
{
    for (size_t number = 0; number < sizeof(stores) / sizeof(stores[0]); number++) {
        const char *what = stores[number].what;
        bool is_frame = stores[number].code[0] == 0xC8U;
        const GuestRegs before = {.eax = 1,
                                  .edx = 3,
                                  .ebx = READ_ONLY_AT + 0x10U,
                                  /* The next page's start, or a stack as any other. */
                                  .esp = is_frame ? READ_ONLY_AT + ENGINE_PAGE_SIZE + 0x10U
                                                  : STACK_AT + 0x100U,
                                  .eip = CODE_AT,
                                  .eflags = FLAG_FIXED | CPU_FLAG_INTERRUPT,
                                  .cs = USER_CODE,
                                  .ss = USER_DATA,
                                  .ds = USER_DATA,
                                  .es = USER_DATA,
                                  .fs = THREAD_DATA};
        uint32_t address = is_frame ? before.esp - 0x104U : before.ebx;

        for (uint32_t which = 0; which < 2; which++) {
            Way *way = which == 0 ? &whole : &quick;
            GuestRegs regs = before;
            CpuEvent event;

            memset(&way->memory[CODE_AT], HALT, INSTRUCTION_MOST);
            memcpy(&way->memory[CODE_AT], stores[number].code, sizeof(stores[number].code));
            if (which == 0) {
                (void) tiny386_engine.run(way->processor, NULL, &regs, STEPS_MOST, &event);
            } else {
                (void) run_quick(&regs, &event);
            }
            host_expect_u32(what, event.vector, PAGE_FAULT);
            host_expect_u32(what, event.address, address);
            host_expect_u32(what, event.error, 7);
            host_expect(what, memcmp(&regs, &before, sizeof(regs)) == 0);
        }
    }
}

/* A processor that is asked for a stretch comes back from what never ends, of every kind. */
static const struct
{
    const char *what;
    uint8_t code[12];
} endless[] = {
    {"a short jump to itself", {0xEB, 0xFE}},
    {"a near one", {0xE9, 0xFB, 0xFF, 0xFF, 0xFF}},
    {"one through a register", {0xFF, 0xE3}},
    {"a comparison and its jump", {0x39, 0xC0, 0x74, 0xFC}},
    {"the same with a near jump", {0x39, 0xC0, 0x0F, 0x84, 0xF8, 0xFF, 0xFF, 0xFF}},
    {"LOOP", {0x31, 0xC9, 0xE2, 0xFE}},
    {"JECXZ", {0x31, 0xC9, 0xE3, 0xFE}},
    {"a PUSH and a RET", {0x53, 0xC3}},
    {"a CALL that throws its return away", {0xE8, 0x00, 0x00, 0x00, 0x00, 0x58, 0xFF, 0xE3}},
    /* Of these the quick loop does nothing at all, or only the jump. */
    {"what is left each time", {0xF0, 0xFF, 0x02, 0xEB, 0xFB}},
    {"two of those", {0xF0, 0xFF, 0x02, 0xF0, 0xFF, 0x0A, 0xFF, 0xE3}},
    {"one whose jump is left too", {0xF0, 0xFF, 0x02, 0x2E, 0xEB, 0xFA}},
};

static GuestRegs flat_regs(uint32_t eip)
{
    return (GuestRegs) {.ebx = CODE_AT,
                        .edx = BLOCK_AT,
                        .esp = SOME_STACK,
                        .eip = eip,
                        .eflags = FLAG_FIXED,
                        .cs = USER_CODE,
                        .ss = USER_DATA,
                        .ds = USER_DATA,
                        .es = USER_DATA};
}

static void test_endless(void)
{
    for (size_t number = 0; number < sizeof(endless) / sizeof(endless[0]); number++) {
        GuestRegs regs = flat_regs(CODE_AT);
        CpuEvent event;

        memset(&quick.memory[CODE_AT], HALT, INSTRUCTION_MOST);
        memcpy(&quick.memory[CODE_AT], endless[number].code, sizeof(endless[number].code));
        (void) alarm(PROGRAM_SECONDS);
        if (sigsetjmp(outside, 0) == 0) {
            host_expect(endless[number].what,
                        tiny386_engine.run(quick.processor, NULL, &regs, STRETCH_LEAST, &event) ==
                            EngineRan);
            host_expect("somewhere in it", regs.eip - CODE_AT < sizeof(endless[number].code));
        } else {
            host_expect(endless[number].what, false);
        }
        (void) alarm(0);
    }
}

/* Fewer than a stretch are counted one by one, for a host that wants a single one done. */
static void test_few(void)
{
    static const uint32_t few[] = {1, STRETCH_LEAST - 1U};

    memset(&quick.memory[CODE_AT], INC_EAX, STRETCH_LEAST);
    for (size_t number = 0; number < sizeof(few) / sizeof(few[0]); number++) {
        GuestRegs regs = flat_regs(CODE_AT);
        CpuEvent event;

        host_expect("a few run", tiny386_engine.run(quick.processor, NULL, &regs, few[number],
                                                    &event) == EngineRan);
        host_expect_u32("as many as were asked for", regs.eax, few[number]);
    }
}

/* Where nothing is the program's: before its first page, where a jump leads, and at address 0. */
static const struct
{
    const char *what;
    uint32_t at;
    uint8_t code[8];
    uint32_t to;
} edges[] = {
    {"a short jump before the first page", AREA_AT, {0xEB, 0xFC}, AREA_AT - 2U},
    {"a near one", AREA_AT, {0xE9, 0xF9, 0xFF, 0xFF, 0xFF}, AREA_AT - 2U},
    {"a start at address 0", 0, {0}, 0},
};

static void test_edges(void)
{
    for (size_t number = 0; number < sizeof(edges) / sizeof(edges[0]); number++) {
        GuestRegs regs = flat_regs(edges[number].at);
        CpuEvent event;

        if (page_of(edges[number].at) != EnginePageNone) {
            memcpy(&quick.memory[edges[number].at], edges[number].code, sizeof(edges[0].code));
        }
        /* It remembers no code from before. */
        tiny386_engine.changed(quick.processor, 0, ALL_MEMORY);
        (void) run_quick(&regs, &event);
        host_expect_u32(edges[number].what, event.vector, PAGE_FAULT);
        host_expect_u32("its address", event.address, edges[number].to);
        host_expect_u32("and where it stands", regs.eip, edges[number].to);
    }
}

/* The page that goes has pages of the program's on both sides. The code begins before it. */
#define PAGE_GOING 4U
#define GOING_AT (AREA_AT + PAGE_GOING * ENGINE_PAGE_SIZE)
#define BEFORE_IT 4U

/*
 * Code runs on into a page, and then that page is not the program's any more: it
 * ends there. The host says so of that page alone, or of all there is.
 */
static void test_page_goes(void)
{
    static const struct
    {
        const char *what;
        uint32_t linear;
        uint32_t size;
    } said[] = {{"of the page", GOING_AT, 1}, {"of all pages", 0, ALL_MEMORY}};

    memset(&quick.memory[GOING_AT - BEFORE_IT], INC_EAX, BEFORE_IT + 1U);
    memset(&quick.memory[GOING_AT + 1U], HALT, INSTRUCTION_MOST);
    for (size_t way = 0; way < sizeof(said) / sizeof(said[0]); way++) {
        GuestRegs regs = flat_regs(GOING_AT - BEFORE_IT);
        CpuEvent event;

        (void) run_quick(&regs, &event);
        host_expect_u32("it runs on", event.vector, PROTECTION_FAULT);
        host_expect_u32("over the page's start", regs.eax, BEFORE_IT + 1U);

        page_gone = PAGE_GOING;
        fill_table();
        (void) mprotect(&quick.memory[GOING_AT], ENGINE_PAGE_SIZE, PROT_NONE);
        tiny386_engine.changed(quick.processor, said[way].linear, said[way].size);
        regs = flat_regs(GOING_AT - BEFORE_IT);
        (void) run_quick(&regs, &event);
        host_expect_u32(said[way].what, event.vector, PAGE_FAULT);
        host_expect_u32("at its start", event.address, GOING_AT);
        host_expect_u32("and nothing of it has run", regs.eax, BEFORE_IT);

        page_gone = AREA_PAGES;
        fill_table();
        (void) mprotect(&quick.memory[GOING_AT], ENGINE_PAGE_SIZE, PROT_READ | PROT_WRITE);
        tiny386_engine.changed(quick.processor, GOING_AT, 1);
    }
}

static void test_quick_way(uint32_t examples)
{
    struct sigaction action = {.sa_sigaction = leave, .sa_flags = SA_SIGINFO | SA_NODEFER};
    struct sigaction endless = {.sa_handler = leave_endless, .sa_flags = SA_NODEFER};
    struct sigaction before;
    struct sigaction endless_before;
    uint32_t wrong = 0;
    uint32_t left_out = 0;

    random_state = SEED;
    make_way(&whole, false);
    make_way(&quick, true);
    open_pages(&whole, true);
    open_pages(&quick, true);
    fill(AREA_AT, AREA_SIZE);
    memset(&whole.memory[READ_ONLY_AT + 0x10U], 0, sizeof(uint32_t));
    memcpy(&quick.memory[AREA_AT], &whole.memory[AREA_AT], AREA_SIZE);
    open_pages(&whole, false);
    open_pages(&quick, false);
    (void) sigaction(SIGSEGV, &action, &before);
    (void) sigaction(SIGALRM, &endless, &endless_before);
    test_asks_nothing();
    test_stores();
    test_programs();
    if (is_by_table) {
        test_endless();
        test_few();
        test_edges();
        test_page_goes();
    }
    make_same();

    for (uint32_t number = 0; number < PROGRAMS; number++) {
        static Seen seen;
        const char *differs;
        bool is_left_out;

        draw_program(&seen);
        differs = run_both(&seen, &is_left_out);
        left_out += is_left_out;
        if (differs != NULL) {
            if (wrong < examples) {
                report(number, &seen, differs);
            }
            wrong++;
        }
        if (differs != NULL || is_left_out || number % 64U == 0) {
            fill(AREA_AT + (2U + below(6)) * ENGINE_PAGE_SIZE, ENGINE_PAGE_SIZE);
            fill(STACK_AT, STACK_SIZE);
            make_same();
        }
    }
    (void) sigaction(SIGSEGV, &before, NULL);
    (void) sigaction(SIGALRM, &endless_before, NULL);
    host_expect_u32("programs that come out otherwise on the quick way", wrong, 0);
    host_expect("most of them come to an end", left_out < PROGRAMS / 10U);
    printf("%u programs, %u of them left out\n", PROGRAMS, left_out);
    tiny386_engine.end(whole.processor);
    tiny386_engine.end(quick.processor);
    (void) munmap(whole.memory, WHOLE_SIZE);
    (void) munmap(quick.memory, WHOLE_SIZE);
}

void test_engine_trust(uint32_t examples)
{
    is_by_table = false;
    test_quick_way(examples);
}

void test_engine_table(uint32_t examples)
{
    is_by_table = true;
    test_quick_way(examples);
}
