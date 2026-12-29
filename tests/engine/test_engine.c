/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What an engine owes its host (engine.h), whatever processor is inside: where
 * guest code may begin and what happens where it may not, a selector that is
 * gone, how many instructions run, pages that are asked for once and again
 * when the host says so, the BIOS's data at 40h, descriptors marked as they are
 * loaded, and in real-mode code each thing that stops a program under our
 * hosts. The instructions themselves are held by test_native.c and
 * test_recorded.c.
 */
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"

#define MEMORY_SIZE 0x00020000U
#define CODE_AT 0x00001000U
#define DATA_AT 0x00008000U
#define STACK_AT 0x00010000U
#define PAGES (MEMORY_SIZE / ENGINE_PAGE_SIZE)
#define MANY 1000U

#define GENERAL_PROTECTION 13U
#define NOT_PRESENT 11U
#define STACK_FAULT 12U
#define PAGE_FAULT 14U
#define DEBUG_EXCEPTION 1U
#define FLAG_NESTED 0x4000U
#define DESCRIPTOR_ACCESSED 0x00000100U

#define CODE16 CPU_SELECTOR(1)
#define CODE32 CPU_SELECTOR(2)
#define DATA CPU_SELECTOR(3)
#define ABSENT CPU_SELECTOR(4)
#define CODE_ABSENT CPU_SELECTOR(5)
#define EMPTY CPU_SELECTOR(6)
#define HIGHEST CPU_SELECTOR(CPU_SELECTORS - 1U)

static uint8_t memory[MEMORY_SIZE];
static engine_page_t rights[PAGES];
static uint32_t asked[PAGES];
static CpuDescriptor table[CPU_SELECTORS];
static const Engine *engine;
static EngineProcessor *processor;
static GuestRegs regs;
static CpuEvent event;

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    uint32_t at = linear / ENGINE_PAGE_SIZE;

    host_expect("the host's own context", context == memory);
    host_expect("a page's first byte", linear % ENGINE_PAGE_SIZE == 0);
    if (at >= PAGES) {
        return EnginePageNone;
    }
    asked[at]++;
    *place_out = &memory[linear];

    return rights[at];
}

static CpuDescriptor descriptor(uint32_t base, uint32_t limit, uint32_t access, bool big)
{
    return (CpuDescriptor) {(base << 16) | (limit & 0xFFFFU),
                            (base >> 16 & 0xFFU) | (access << 8) | (limit & 0xF0000U) |
                                (big ? 0x00400000U : 0) | (base & 0xFF000000U)};
}

/* @p code at the start of either code segment, and at 0100:0000 for real-mode code. */
static void begin(const uint8_t *code, uint32_t size, uint16_t cs)
{
    memset(memory, 0xF4, sizeof(memory));
    memcpy(&memory[CODE_AT], code, size);
    for (uint32_t at = 0; at < PAGES; at++) {
        rights[at] = EnginePageWrite;
        asked[at] = 0;
    }
    engine->changed(processor, 0, MEMORY_SIZE);
    regs = (GuestRegs) {.esp = 0x800U, .eflags = 2, .cs = cs, .ss = DATA, .ds = DATA};
    if (cs == CODE_AT >> 4) {
        regs.ss = STACK_AT >> 4;
        regs.ds = DATA_AT >> 4;
    }
    event = (CpuEvent) {0xFFU, 0xFFU, 0xFFU};
}

static void expect_fault(const char *what, uint32_t vector, uint32_t error, uint32_t address)
{
    host_expect_u32(what, event.vector, vector);
    host_expect_u32(what, event.error, error);
    host_expect_u32(what, event.address, address);
}

static void run_to_fault(bool is_real)
{
    host_expect("a fault", engine->run(processor, is_real ? NULL : table, &regs, MANY, &event) ==
                               EngineFaulted);
}

/* CS, then EIP in it, then SS, each with the fault that loading it raises; nothing has run. */
static void test_beginning(void)
{
    static const uint8_t code[] = {0x40, 0xF4}; /* inc ax; hlt */
    static const struct
    {
        const char *what;
        uint16_t cs;
        uint16_t ss;
        uint32_t eip;
        uint32_t vector;
        uint32_t error;
    } starts[] = {
        {"no CS", 0, DATA, 0, GENERAL_PROTECTION, 0},
        {"a CS of privilege 0", CODE16 & ~3U, DATA, 0, GENERAL_PROTECTION, CODE16 & ~3U},
        {"data for CS", DATA, DATA, 0, GENERAL_PROTECTION, DATA & ~3U},
        {"an empty entry for CS", EMPTY, DATA, 0, GENERAL_PROTECTION, EMPTY & ~3U},
        {"a CS that is not present", CODE_ABSENT, DATA, 0, NOT_PRESENT, CODE_ABSENT & ~3U},
        {"EIP past the end", CODE16, 0, 0x7000U, GENERAL_PROTECTION, 0},
        {"no SS", CODE16, 0, 0, GENERAL_PROTECTION, 0},
        {"code for SS", CODE16, CODE16, 0, GENERAL_PROTECTION, CODE16 & ~3U},
        {"an SS that is not present", CODE16, ABSENT, 0, STACK_FAULT, ABSENT & ~3U},
    };

    for (size_t at = 0; at < sizeof(starts) / sizeof(starts[0]); at++) {
        begin(code, sizeof(code), starts[at].cs);
        regs.ss = starts[at].ss;
        regs.eip = starts[at].eip;
        run_to_fault(false);
        expect_fault(starts[at].what, starts[at].vector, starts[at].error, 0);
        host_expect_u32("where it was to begin", regs.eip, starts[at].eip);
        host_expect_u32("nothing has run", regs.eax, 0);
    }

    begin(code, sizeof(code), CODE16);
    regs.ds = ABSENT;
    regs.es = CODE16;
    regs.fs = EMPTY;
    regs.gs = HIGHEST;
    run_to_fault(false);
    expect_fault("a HLT, once it has begun", GENERAL_PROTECTION, 0, 0);
    host_expect_u32("the instruction before it has run", regs.eax, 1);
    host_expect("data that is not there is null", regs.ds == 0 && regs.fs == 0);
    host_expect("what can be read stays", regs.es == CODE16);
    host_expect("the table's last entry is one of it", regs.gs == HIGHEST);
}

static void test_count(void)
{
    static const uint8_t code[] = {0x40, 0x40, 0x40, 0xEB, 0xFB}; /* three inc ax; jmp back */

    begin(code, sizeof(code), CODE16);
    host_expect("two instructions", engine->run(processor, table, &regs, 2, &event) == EngineRan);
    host_expect("behind the second", regs.eip == 2 && regs.eax == 2);
    host_expect("and on from there", engine->run(processor, table, &regs, 2, &event) == EngineRan);
    host_expect("behind the jump", regs.eip == 0 && regs.eax == 3);
    host_expect("the interrupt flag is on, as a program finds it",
                (regs.eflags & CPU_FLAG_INTERRUPT) != 0);

    begin(code, sizeof(code), CODE16);
    regs.eflags |= CPU_FLAG_TRAP;
    run_to_fault(false);
    expect_fault("one instruction and its trap", DEBUG_EXCEPTION, 0, 0);
    host_expect("behind it", regs.eip == 1 && regs.eax == 1);
}

static void test_pages(void)
{
    static const uint8_t code[] = {
        0xA1, 0x00, 0x00, 0x00, 0x00, /* mov eax, [0] */
        0xA3, 0x00, 0x10, 0x00, 0x00, /* mov [1000h], eax */
        0xF4,
    };
    const uint32_t from = DATA_AT / ENGINE_PAGE_SIZE;

    begin(code, sizeof(code), CODE32);
    memset(&memory[DATA_AT], 0x5A, 4);
    rights[from + 1U] = EnginePageRead;
    run_to_fault(false);
    expect_fault("a page that is only read", PAGE_FAULT, 7, DATA_AT + 0x1000U);
    host_expect_u32("at the store", regs.eip, 5);
    host_expect_u32("the load before it", regs.eax, 0x5A5A5A5AU);

    rights[from + 1U] = EnginePageWrite;
    engine->changed(processor, DATA_AT + 0x1000U, 1);
    run_to_fault(false);
    expect_fault("once it can be written, the HLT", GENERAL_PROTECTION, 0, 0);
    host_expect("what is written is the host's", memory[DATA_AT + 0x1003U] == 0x5A);
    host_expect_u32("a page is asked for once", asked[from], 1);

    regs.eip = 0;
    rights[from] = EnginePageNone;
    run_to_fault(false);
    expect_fault("a page that is gone stays until it is said", GENERAL_PROTECTION, 0, 0);
    regs.eip = 0;
    engine->changed(processor, 0, 0xFFFFFFFFU);
    run_to_fault(false);
    expect_fault("and not after", PAGE_FAULT, 4, DATA_AT);

    regs.eip = 0;
    regs.ds = 0x43;
    rights[0] = EnginePageWrite;
    memcpy(&memory[0x400], "\x78\x56\x34\x12", 4);
    run_to_fault(false);
    host_expect_u32("the BIOS's data at 40h", regs.eax, 0x12345678U);
    expect_fault("which ends before 300h", GENERAL_PROTECTION, 0, 0);
}

/* What is the host's to do stops real-mode code with the fault that the processor raises. */
static void test_real_mode(void)
{
    static const struct
    {
        const char *what;
        uint8_t code[3];
        uint32_t vector;
        uint32_t error;
    } stops[] = {
        {"INT 21h", {0xCD, 0x21}, GENERAL_PROTECTION, 0},
        {"INT 3", {0xCC}, GENERAL_PROTECTION, 0x1A},
        {"HLT", {0xF4}, GENERAL_PROTECTION, 0},
        {"CLI", {0xFA}, GENERAL_PROTECTION, 0},
        {"STI", {0xFB}, GENERAL_PROTECTION, 0},
        {"PUSHF", {0x9C}, GENERAL_PROTECTION, 0},
        {"POPF", {0x9D}, GENERAL_PROTECTION, 0},
        {"IRET", {0xCF}, GENERAL_PROTECTION, 0},
        {"IN", {0xE4, 0x60}, GENERAL_PROTECTION, 0},
        {"OUT", {0xEE}, GENERAL_PROTECTION, 0},
        {"a divide by 0", {0xF7, 0xF1}, 0, 0},
        {"an invalid opcode", {0x0F, 0x0B}, 6, 0},
        {"SLDT", {0x0F, 0x00, 0xC0}, 6, 0},
        {"MOV from CR0", {0x0F, 0x20, 0xC0}, GENERAL_PROTECTION, 0},
        {"a word at FFFFh", {0x8B, 0x07}, GENERAL_PROTECTION, 0},
        {"the same on the stack", {0x36, 0x8B, 0x07}, STACK_FAULT, 0},
    };
    static const uint8_t reach[] = {0xB8, 0x00, 0x20, 0x8E, 0xD8, 0xA1, 0x10, 0x00};

    for (size_t at = 0; at < sizeof(stops) / sizeof(stops[0]); at++) {
        begin(stops[at].code, sizeof(stops[at].code), CODE_AT >> 4);
        regs.ebx = 0xFFFFU;
        run_to_fault(true);
        expect_fault(stops[at].what, stops[at].vector, stops[at].error, 0);
        host_expect_u32("at it", regs.eip, 0);
    }

    /* mov ax, 2000h; mov ds, ax; mov ax, [10h]: past the memory that there is. */
    begin(reach, sizeof(reach), CODE_AT >> 4);
    run_to_fault(true);
    expect_fault("a paragraph with nothing there", PAGE_FAULT, 4, 0x20010U);
}

static bool is_marked(uint32_t index)
{
    return (table[index].high & DESCRIPTOR_ACCESSED) != 0;
}

/* A descriptor is marked in the host's own table as the guest loads it, and not before. */
static void test_accessed(void)
{
    static const uint8_t code[] = {
        0xB8, 0x3F, 0x00, 0x00, 0x00, /* mov eax, the selector of entry 7 */
        0x0F, 0x02, 0xC8,             /* lar ecx, eax */
        0x40,                         /* inc eax, a selector to one more */
        0x83, 0xC0, 0x07,             /* add eax, 7: entry 8's */
        0x8E, 0xC0,                   /* mov es, eax */
        0x0F, 0x02, 0xD0,             /* lar edx, eax */
        0x04, 0x08,                   /* add al, 8: entry 9's, which is not present */
        0x8E, 0xE0,                   /* mov fs, eax */
    };

    table[7] = descriptor(DATA_AT, 0x7FFFU, 0xF2, false);
    table[8] = descriptor(DATA_AT, 0x7FFFU, 0xF2, false);
    table[9] = descriptor(DATA_AT, 0x7FFFU, 0x72, false);
    table[10] = descriptor(CODE_AT, 0x6FFFU, 0xFA, true);
    table[11] = descriptor(DATA_AT, 0x7FFFU, 0xF2, false);
    begin(code, sizeof(code), CPU_SELECTOR(10));
    regs.gs = CPU_SELECTOR(11);
    run_to_fault(false);
    expect_fault("the one that is not present", NOT_PRESENT, CPU_SELECTOR(9) & ~3U, 0);
    host_expect_u32("LAR of one that nobody loaded", regs.ecx, 0xF200U);
    host_expect_u32("LAR of one that the guest has", regs.edx, 0xF300U);
    host_expect("only asked about", !is_marked(7));
    host_expect("loaded", is_marked(8));
    host_expect("refused", !is_marked(9));
    host_expect("loaded as the run began, to run and to read", is_marked(10) && is_marked(11));
}

static void test_nested_return(void)
{
    static const uint8_t code[] = {0xCF};

    begin(code, sizeof(code), CODE16);
    regs.eflags |= FLAG_NESTED;
    run_to_fault(false);
    expect_fault("an IRET with no task to go back to", 10, 0, 0);
}

void test_engine_interface(void)
{
    engine = &tiny386_engine;
    table[1] = descriptor(CODE_AT, 0x6FFFU, 0xFB, false);
    table[2] = descriptor(CODE_AT, 0x6FFFU, 0xFB, true);
    table[3] = descriptor(DATA_AT, 0x7FFFU, 0xF3, false);
    table[4] = descriptor(DATA_AT, 0x7FFFU, 0x73, false);
    table[5] = descriptor(CODE_AT, 0x6FFFU, 0x7B, false);
    table[CPU_SELECTORS - 1U] = table[3];
    processor = engine->make(&(EngineHost) {memory, page, memory});
    host_expect("a processor", processor != NULL);
    test_beginning();
    test_count();
    test_pages();
    test_real_mode();
    test_accessed();
    test_nested_return();
    engine->end(processor);
}
