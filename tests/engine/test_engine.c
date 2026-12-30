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
#include <stddef.h>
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
#define INVALID_OPCODE 6U
#define FLAGS_ARITHMETIC 0x08D5U
#define FLAG_PARITY 0x0004U
#define FLAG_AUXILIARY 0x0010U
#define FLAG_ZERO 0x0040U
#define FLAG_OVERFLOW 0x0800U
/* Carry and auxiliary, which AAA and AAS set together. */
#define FLAGS_CARRIED 0x0011U
/* All that BSF and BSR leave clear: carry, auxiliary, sign and overflow. */
#define FLAGS_OF_A_SCAN 0x0891U
#define FLAG_IOPL 0x3000U
#define FLAG_NESTED 0x4000U
#define FLAG_RESUME 0x10000U
#define DESCRIPTOR_ACCESSED 0x00000100U

#define CODE16 CPU_SELECTOR(1)
#define CODE32 CPU_SELECTOR(2)
#define DATA CPU_SELECTOR(3)
#define ABSENT CPU_SELECTOR(4)
#define CODE_ABSENT CPU_SELECTOR(5)
#define EMPTY CPU_SELECTOR(6)
/* No host's table has these: our kernel allows none (ldt_check.c). */
#define GATE CPU_SELECTOR(12)
#define TABLE CPU_SELECTOR(13)
#define SYSTEMS_DATA CPU_SELECTOR(14)
#define CONFORMING CPU_SELECTOR(15)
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
        {"EIP past the end, before SS", CODE16, ABSENT, 0x7000U, GENERAL_PROTECTION, 0},
        {"no SS", CODE16, 0, 0, GENERAL_PROTECTION, 0},
        {"code for SS", CODE16, CODE16, 0, GENERAL_PROTECTION, CODE16 & ~3U},
        {"an SS that is not present", CODE16, ABSENT, 0, STACK_FAULT, ABSENT & ~3U},
        {"a gate for CS", GATE, DATA, 0, GENERAL_PROTECTION, GATE & ~3U},
        {"an SS of privilege 0", CODE16, SYSTEMS_DATA, 0, GENERAL_PROTECTION, SYSTEMS_DATA & ~3U},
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

    begin(code, sizeof(code), CODE16);
    regs.ds = GATE;
    regs.es = SYSTEMS_DATA;
    regs.fs = CONFORMING;
    regs.gs = TABLE;
    run_to_fault(false);
    host_expect("nor is what is no segment, or the system's own",
                regs.ds == 0 && regs.es == 0 && regs.gs == 0);
    host_expect("conforming code is anybody's to read", regs.fs == CONFORMING);
}

/* What a guest finds: an x87 as FNINIT leaves it, and no privilege from its host's flags. */
static void test_start(void)
{
    static const uint8_t control[] = {0xD9, 0x3B}; /* fnstcw [ebx] */
    static const uint8_t cli[] = {0xFA};

    begin(control, sizeof(control), CODE32);
    regs.ebx = 0x10;
    run_to_fault(false);
    host_expect("the x87's control word",
                memory[DATA_AT + 0x10U] == 0x7F && memory[DATA_AT + 0x11U] == 0x03);
    for (int is_real = 0; is_real < 2; is_real++) {
        begin(cli, sizeof(cli), is_real ? CODE_AT >> 4 : CODE32);
        regs.eflags |= FLAG_IOPL | FLAG_RESUME;
        run_to_fault(is_real);
        expect_fault("CLI, whatever IOPL its host says", GENERAL_PROTECTION, 0, 0);
        host_expect_u32("at it", regs.eip, 0);
        host_expect_u32("nor is it said again", regs.eflags & (FLAG_IOPL | FLAG_RESUME), 0);
    }
}

/* A far jump, in protected mode and in real mode: where it cannot go, it has not gone. */
static void test_far_jumps(void)
{
    uint8_t code[] = {0x66, 0xEA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}; /* jmp far, 32-bit offset */
    static const struct
    {
        const char *what;
        uint16_t to;
        uint32_t vector;
    } jumps[] = {
        {"to data", DATA, GENERAL_PROTECTION},
        {"to code that is not present", CODE_ABSENT, NOT_PRESENT},
        {"to data that is not either", ABSENT, GENERAL_PROTECTION},
    };

    for (size_t at = 0; at < sizeof(jumps) / sizeof(jumps[0]); at++) {
        code[6] = (uint8_t) jumps[at].to;
        begin(code, sizeof(code), CODE16);
        run_to_fault(false);
        expect_fault(jumps[at].what, jumps[at].vector, jumps[at].to & ~3U, 0);
        host_expect("at the jump", regs.eip == 0 && regs.cs == CODE16);
    }
    code[4] = 1;
    code[6] = 0;
    begin(code, sizeof(code), CODE_AT >> 4);
    run_to_fault(true);
    expect_fault("past 64 KB in real mode", GENERAL_PROTECTION, 0, 0);
    host_expect("at the jump", regs.eip == 0 && regs.cs == CODE_AT >> 4);
}

static void test_count(void)
{
    static const uint8_t code[] = {0x40, 0x40, 0x40, 0xEB, 0xFB}; /* three inc ax; jmp back */
    static const uint8_t compared[] = {0x3B, 0xC0, 0x74, 0x10};   /* cmp ax, ax; je 14h */
    static const uint8_t stepping[] = {
        0x9C, 0x80, 0x4C, 0x24, 0x01, 0x01, 0x9D, /* pushf; or byte [esp + 1], 1; popf */
        0x3B, 0xC0, 0x74, 0x10,                   /* cmp eax, eax; je .. */
    };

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

    /* A comparison and its jump are two, though an engine may do them as one. */
    begin(compared, sizeof(compared), CODE16);
    regs.eflags |= CPU_FLAG_TRAP;
    run_to_fault(false);
    expect_fault("a comparison and its trap", DEBUG_EXCEPTION, 0, 0);
    host_expect_u32("before the jump", regs.eip, 2);
    run_to_fault(false);
    expect_fault("the jump and its trap", DEBUG_EXCEPTION, 0, 0);
    host_expect_u32("where it goes", regs.eip, 0x14);

    begin(stepping, sizeof(stepping), CODE32);
    run_to_fault(false);
    expect_fault("a guest that steps by itself", DEBUG_EXCEPTION, 0, 0);
    host_expect_u32("behind the first after its POPF", regs.eip, 9);
}

/* A repeated string instruction under the trap flag: a round at a time, at itself till the last. */
static void test_rounds(void)
{
    static const uint8_t search[] = {0xF2, 0xAE}; /* repne scasb */
    static const uint8_t fill[] = {0xF3, 0xAA};   /* rep stosb */
    static const uint8_t fill_16[] = {0x67, 0xF3, 0xAA};

    begin(search, sizeof(search), CODE32);
    memory[DATA_AT + 1U] = 0x5A;
    regs.es = DATA;
    regs.eax = 0x5A;
    regs.ecx = 3;
    regs.eflags |= CPU_FLAG_TRAP;
    run_to_fault(false);
    expect_fault("a round and its trap", DEBUG_EXCEPTION, 0, 0);
    host_expect("at the search again", regs.eip == 0 && regs.ecx == 2 && regs.edi == 1);
    host_expect("and no flags of its own yet", (regs.eflags & FLAGS_ARITHMETIC) == 0);
    run_to_fault(false);
    expect_fault("the round that finds it", DEBUG_EXCEPTION, 0, 0);
    host_expect("behind the search", regs.eip == 2 && regs.ecx == 1 && regs.edi == 2);
    host_expect("with its flags", (regs.eflags & CPU_FLAG_ZERO) != 0);

    begin(fill, sizeof(fill), CODE32);
    regs.es = DATA;
    regs.ecx = 2;
    regs.eflags |= CPU_FLAG_TRAP;
    run_to_fault(false);
    host_expect("at the store again", regs.eip == 0 && regs.ecx == 1 && regs.edi == 1);
    host_expect("one byte stored", memory[DATA_AT] == 0 && memory[DATA_AT + 1U] == 0xF4);
    run_to_fault(false);
    expect_fault("the last round", DEBUG_EXCEPTION, 0, 0);
    host_expect("behind the store", regs.eip == 2 && regs.ecx == 0 && regs.edi == 2);

    regs.eip = 0;
    run_to_fault(false);
    expect_fault("no round at all, and the trap", DEBUG_EXCEPTION, 0, 0);
    host_expect("behind it at once", regs.eip == 2 && regs.ecx == 0 && regs.edi == 2);

    /* With an address of 16 bits the count is CX's, whatever is above it. */
    begin(fill_16, sizeof(fill_16), CODE32);
    regs.es = DATA;
    regs.ecx = 0x10000U;
    regs.eflags |= CPU_FLAG_TRAP;
    run_to_fault(false);
    expect_fault("no round by CX", DEBUG_EXCEPTION, 0, 0);
    host_expect("behind it too", regs.eip == 3 && regs.ecx == 0x10000U && regs.edi == 0);

    /* A round that faults is not one: the count is as it was. */
    begin(fill, sizeof(fill), CODE32);
    regs.es = 0;
    regs.ecx = 2;
    regs.eflags |= CPU_FLAG_TRAP;
    run_to_fault(false);
    expect_fault("a round that cannot be", GENERAL_PROTECTION, 0, 0);
    host_expect("still at the store", regs.eip == 0 && regs.ecx == 2 && regs.edi == 0);
}

/*
 * A comparison sets every flag of arithmetic, so none behind the instruction
 * that follows may hang on what was there before the two, also where the manual
 * leaves a flag open: where a host has a stretch end is no part of a program.
 * Some that it leaves open are clear on every PC of today.
 */
static void test_flags_left_open(void)
{
    static const uint8_t compare[] = {0x3B, 0xC3}; /* cmp eax, ebx */
    static const struct
    {
        const char *name;
        uint8_t code[5];
        uint32_t clear;
    } followers[] = {
        {"SHL by 3", {0xC1, 0xE1, 0x03}, FLAG_AUXILIARY},
        {"SHR by 3", {0xC1, 0xE9, 0x03}, FLAG_AUXILIARY},
        {"SAR by 3", {0xC1, 0xF9, 0x03}, FLAG_AUXILIARY},
        {"SHL by CL", {0xD3, 0xE2}, 0},
        {"SHL of a byte by 16", {0xC0, 0xE1, 0x10}, FLAG_AUXILIARY},
        {"SHR by 1", {0xD1, 0xE9}, FLAG_AUXILIARY},
        {"ROL", {0xC1, 0xC1, 0x03}, 0},
        {"ROR", {0xC1, 0xC9, 0x03}, 0},
        {"RCL", {0xC1, 0xD1, 0x03}, 0},
        {"RCR", {0xC1, 0xD9, 0x03}, 0},
        {"SHLD", {0x0F, 0xA4, 0xC2, 0x05}, FLAG_AUXILIARY},
        {"SHRD", {0x0F, 0xAC, 0xC2, 0x05}, FLAG_AUXILIARY},
        {"SHLD of a word by 20", {0x66, 0x0F, 0xA4, 0xC2, 0x14}, FLAG_AUXILIARY},
        {"BSF", {0x0F, 0xBC, 0xC1}, FLAGS_OF_A_SCAN},
        {"BSR", {0x0F, 0xBD, 0xC1}, FLAGS_OF_A_SCAN},
        {"BSF of nothing", {0x0F, 0xBC, 0xC6}, FLAGS_OF_A_SCAN},
        {"BT", {0x0F, 0xA3, 0xC2}, 0},
        {"BTS", {0x0F, 0xAB, 0xC2}, 0},
        {"DAA", {0x27}, FLAG_OVERFLOW},
        {"DAS", {0x2F}, FLAG_OVERFLOW},
        {"AAA", {0x37}, FLAG_OVERFLOW},
        {"AAS", {0x3F}, FLAG_OVERFLOW},
        {"AAM", {0xD4, 0x0A}, 0},
        {"AAD", {0xD5, 0x0A}, 0},
        {"MUL", {0xF7, 0xE1}, 0},
        {"IMUL", {0xF7, 0xE9}, 0},
        {"IMUL of two", {0x0F, 0xAF, 0xC1}, 0},
        {"IMUL by 7", {0x6B, 0xC1, 0x07}, 0},
        {"DIV", {0xF7, 0xF1}, 0},
        {"IDIV", {0xF7, 0xF9}, 0},
        {"AND", {0x23, 0xC1}, 0},
        {"OR", {0x0B, 0xC1}, 0},
        {"XOR", {0x33, 0xC0}, 0},
        {"TEST", {0x85, 0xC0}, 0},
        {"NEG", {0xF7, 0xD8}, 0},
        {"INC", {0x40}, 0},
        {"DEC", {0x48}, 0},
        {"ADC", {0x13, 0xC1}, 0},
        {"SAHF", {0x9E}, 0},
        {"CMC", {0xF5}, 0},
    };

    for (size_t at = 0; at < sizeof(followers) / sizeof(followers[0]); at++) {
        uint8_t code[sizeof(compare) + sizeof(followers[0].code)];
        uint32_t others = 0;

        memcpy(code, compare, sizeof(compare));
        memcpy(&code[sizeof(compare)], followers[at].code, sizeof(followers[at].code));
        for (uint32_t number = 0; number < 64U; number++) {
            uint32_t flags[2];

            for (uint32_t before = 0; before < 2U; before++) {
                begin(code, sizeof(code), CODE32);
                regs.eax = number * 0x01234567U;
                regs.ebx = number * 0x76543210U;
                regs.ecx = number * 0x00800001U + 1U;
                regs.eflags |= before != 0 ? FLAGS_ARITHMETIC : 0U;
                (void) engine->run(processor, table, &regs, 2, &event);
                flags[before] = regs.eflags & FLAGS_ARITHMETIC;
            }
            others += flags[0] != flags[1] || (flags[0] & followers[at].clear) != 0;
        }
        host_expect_u32(followers[at].name, others, 0);
    }
}

/*
 * Behind a scan and behind AAA and AAS the flags that the manual leaves open
 * are the result's on every PC of today, not those of the comparison before.
 */
static void test_flags_of_a_result(void)
{
    static const struct
    {
        const char *name;
        uint8_t code[5]; /* cmp eax, ebx; then it */
        uint32_t eax;
        uint32_t ebx;
        uint32_t ecx;
        uint32_t flags;
    } cases[] = {
        {"BSF to 3", {0x3B, 0xC3, 0x0F, 0xBC, 0xC1}, 1, 0, 8, FLAG_PARITY},
        {"BSF to 1", {0x3B, 0xC3, 0x0F, 0xBC, 0xC1}, 0, 0, 2, 0},
        {"BSF of nothing", {0x3B, 0xC3, 0x0F, 0xBC, 0xC1}, 1, 0, 0, FLAG_ZERO | FLAG_PARITY},
        {"BSR to 3", {0x3B, 0xC3, 0x0F, 0xBD, 0xC1}, 1, 0, 8, FLAG_PARITY},
        {"BSR to 1", {0x3B, 0xC3, 0x0F, 0xBD, 0xC1}, 0, 0, 2, 0},
        {"BSR of nothing", {0x3B, 0xC3, 0x0F, 0xBD, 0xC1}, 1, 0, 0, FLAG_ZERO | FLAG_PARITY},
        {"AAA of 1", {0x3B, 0xC3, 0x37}, 1, 1, 0, 0},
        {"AAA of 10", {0x3B, 0xC3, 0x37}, 10, 9, 0, FLAGS_CARRIED | FLAG_PARITY | FLAG_ZERO},
        {"AAS of 1", {0x3B, 0xC3, 0x3F}, 1, 1, 0, 0},
        {"AAS of 12", {0x3B, 0xC3, 0x3F}, 12, 11, 0, FLAGS_CARRIED | FLAG_PARITY},
    };

    for (size_t at = 0; at < sizeof(cases) / sizeof(cases[0]); at++) {
        begin(cases[at].code, sizeof(cases[at].code), CODE32);
        regs.eax = cases[at].eax;
        regs.ebx = cases[at].ebx;
        regs.ecx = cases[at].ecx;
        (void) engine->run(processor, table, &regs, 2, &event);
        host_expect_u32(cases[at].name, regs.eflags & FLAGS_ARITHMETIC, cases[at].flags);
    }
}

/* 40, then what comes at the very end of the segment, cut by it or not. */
static void run_at_end(const uint8_t *code, uint32_t size, uint32_t limit)
{
    begin(code, size, CPU_SELECTOR(7));
    table[7] = descriptor(CODE_AT, limit, 0xFB, true);
    run_to_fault(false);
}

/*
 * What an engine may do for several instructions at once has to come out as
 * one after another: bytes read ahead, and a comparison with its jump.
 */
static void test_segment_end(void)
{
    static const uint8_t cut[] = {0x40, 0xB8, 0x78, 0x56, 0x34, 0x12}; /* inc eax; mov eax, .. */
    static const uint8_t jump[] = {0x40, 0x3B, 0xC0, 0x74, 0x3B};      /* cmp eax, eax; je 40h */
    static const uint8_t around[] = {0x40, 0xEB, 0xFC};                /* jmp to before it */

    run_at_end(cut, sizeof(cut), 5);
    expect_fault("a whole instruction, and then the end", GENERAL_PROTECTION, 0, 0);
    host_expect("has run", regs.eip == 6 && regs.eax == 0x12345678U);
    run_at_end(cut, sizeof(cut), 4);
    expect_fault("one that the end cuts", GENERAL_PROTECTION, 0, 0);
    host_expect("has not", regs.eip == 1 && regs.eax == 1);
    run_at_end(jump, sizeof(jump), 0x40);
    expect_fault("a jump to the last byte, a HLT", GENERAL_PROTECTION, 0, 0);
    host_expect_u32("is made", regs.eip, 0x40);
    run_at_end(jump, sizeof(jump), 0x3F);
    expect_fault("a jump past it", GENERAL_PROTECTION, 0, 0);
    host_expect_u32("faults where it is", regs.eip, 3);
    run_at_end(around, sizeof(around), 0x0F);
    expect_fault("so does one to before the start", GENERAL_PROTECTION, 0, 0);
    host_expect_u32("where it is", regs.eip, 1);
}

/* Fifteen bytes are the most an instruction may have, whatever they are. */
static void test_long_instructions(void)
{
    uint8_t code[17];

    memset(code, 0x3E, sizeof(code)); /* DS: */
    code[14] = 0x40;                  /* inc eax, the fifteenth */
    code[15] = 0xF4;
    begin(code, 16, CODE32);
    run_to_fault(false);
    host_expect("fifteen bytes", regs.eip == 15 && regs.eax == 1);
    code[14] = 0x3E;
    code[15] = 0x40;
    code[16] = 0xF4;
    begin(code, 17, CODE32);
    run_to_fault(false);
    expect_fault("sixteen", GENERAL_PROTECTION, 0, 0);
    host_expect("have not run", regs.eip == 0 && regs.eax == 0);
}

/* A string's 16-bit index goes round inside a segment that goes on. */
static void test_index_wraps(void)
{
    static const uint8_t code[] = {0x67, 0xF3, 0xAA}; /* rep stosb, by CX and DI */
    const uint8_t *data = &memory[DATA_AT + 0x10U];

    /* Not from a page's start, for an engine goes a page at a time. */
    table[8] = descriptor(DATA_AT + 0x10U, 0x17FFFU, 0xF3, true);
    begin(code, sizeof(code), CODE32);
    regs.es = CPU_SELECTOR(8);
    regs.eax = 0x5A;
    regs.ecx = 0xABCD0004U;
    regs.edi = 0x1234FFFEU;
    run_to_fault(false);
    host_expect_u32("behind it", regs.eip, 3);
    host_expect("four bytes, two at each end",
                data[0xFFFE] == 0x5A && data[0xFFFF] == 0x5A && data[0] == 0x5A && data[1] == 0x5A);
    host_expect("and none past the top", data[0x10000] == 0xF4 && data[2] == 0xF4);
    host_expect("the upper halves stay", regs.edi == 0x12340002U && regs.ecx == 0xABCD0000U);
}

/* POPA passes over the ESP it finds, but it has to be there to be passed over. */
static void test_popa(void)
{
    static const uint8_t code[] = {0x61};

    table[8] = descriptor(STACK_AT, 0x7FFFU, 0xF3, true);
    begin(code, sizeof(code), CODE32);
    regs.ss = CPU_SELECTOR(8);
    regs.esp = ENGINE_PAGE_SIZE - 12U;
    rights[STACK_AT / ENGINE_PAGE_SIZE + 1U] = EnginePageNone;
    run_to_fault(false);
    expect_fault("three registers there, and then none", PAGE_FAULT, 4,
                 STACK_AT + ENGINE_PAGE_SIZE);
    host_expect("nothing is popped", regs.esp == ENGINE_PAGE_SIZE - 12U && regs.edi == 0);
}

/* Bytes that mean nothing on a 486, whatever is behind them. */
static void test_no_instructions(void)
{
    static const struct
    {
        const char *what;
        uint8_t code[4];
    } none[] = {
        {"MOV to CS", {0x8E, 0xC8}},
        {"MOV to a seventh segment", {0x8E, 0xF0}},
        {"MOV from a seventh segment", {0x8C, 0xF0}},
        {"MOV of a byte by /1", {0xC6, 0xC8, 0x00}},
        {"MOV of a word by /2", {0xC7, 0xD0, 0x00}},
        {"POP by /1", {0x8F, 0xC8}},
        {"LOCK before NOP", {0xF0, 0x90}},
        {"LOCK before an ADD to a register", {0xF0, 0x01, 0xC0}},
        {"CPUID", {0x0F, 0xA2}},
        {"RDTSC", {0x0F, 0x31}},
        {"CMOV", {0x0F, 0x44, 0xC0}},
    };

    for (size_t at = 0; at < sizeof(none) / sizeof(none[0]); at++) {
        begin(none[at].code, sizeof(none[at].code), CODE32);
        run_to_fault(false);
        expect_fault(none[at].what, INVALID_OPCODE, 0, 0);
        host_expect_u32("where it is", regs.eip, 0);
    }
}

/* A segment that expands down from its very top has nothing in it. */
static void test_down_to_nothing(void)
{
    static const uint8_t code[] = {0x67, 0xA0, 0x00, 0x00}; /* mov al, [0] */

    table[8] = descriptor(DATA_AT, 0xFFFFU, 0xF7, false);
    begin(code, sizeof(code), CODE32);
    regs.ds = CPU_SELECTOR(8);
    run_to_fault(false);
    expect_fault("a byte of it", GENERAL_PROTECTION, 0, 0);
    host_expect_u32("at the load", regs.eip, 0);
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

/* What a program at privilege 3 may never do, each refused before anything of it is done. */
static void test_privileged(void)
{
    static const struct
    {
        const char *what;
        uint8_t code[4];
    } system[] = {
        {"HLT", {0xF4}},
        {"CLTS", {0x0F, 0x06}},
        {"INVD", {0x0F, 0x08}},
        {"WBINVD", {0x0F, 0x09}},
        {"MOV from CR0", {0x0F, 0x20, 0xC0}},
        {"MOV to CR0", {0x0F, 0x22, 0xC0}},
        {"MOV from DR7", {0x0F, 0x21, 0xF8}},
        {"MOV to DR7", {0x0F, 0x23, 0xF8}},
        {"MOV from TR6", {0x0F, 0x24, 0xF0}},
        {"MOV to TR6", {0x0F, 0x26, 0xF0}},
        {"LLDT", {0x0F, 0x00, 0xD0}},
        {"LTR", {0x0F, 0x00, 0xD8}},
        {"LGDT", {0x0F, 0x01, 0x13}},
        {"LIDT", {0x0F, 0x01, 0x1B}},
        {"LMSW", {0x0F, 0x01, 0xF0}},
        {"INVLPG", {0x0F, 0x01, 0x3B}},
    };

    for (size_t at = 0; at < sizeof(system) / sizeof(system[0]); at++) {
        begin(system[at].code, sizeof(system[at].code), CODE32);
        /* A bad address would be a page fault, if it were looked at. */
        regs.ebx = 0x2000;
        rights[(DATA_AT + 0x2000U) / ENGINE_PAGE_SIZE] = EnginePageNone;
        run_to_fault(false);
        expect_fault(system[at].what, GENERAL_PROTECTION, 0, 0);
        host_expect("not done", regs.eip == 0 && regs.eax == 0);
    }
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
    table[12] = descriptor(CODE_AT, 0x6FFFU, 0xEC, false);
    table[13] = descriptor(DATA_AT, 0x7FFFU, 0xE2, false);
    table[14] = descriptor(DATA_AT, 0x7FFFU, 0x93, false);
    table[15] = descriptor(CODE_AT, 0x6FFFU, 0x9F, false);
    table[CPU_SELECTORS - 1U] = table[3];
    processor = engine->make(&(EngineHost) {.base = memory, .page = page, .context = memory});
    host_expect("a processor", processor != NULL);
    test_start();
    test_beginning();
    test_far_jumps();
    test_count();
    test_rounds();
    test_flags_left_open();
    test_flags_of_a_result();
    test_segment_end();
    test_long_instructions();
    test_down_to_nothing();
    test_index_wraps();
    test_popa();
    test_no_instructions();
    test_pages();
    test_privileged();
    test_real_mode();
    test_accessed();
    test_nested_return();
    engine->end(processor);
}
