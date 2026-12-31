/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An engine held to this machine's own processor in protected mode, 16-bit and
 * 32-bit: single instructions with registers, segments and memory drawn at
 * random, but always the same ones, each followed by a HLT. Both run them, and
 * the registers, the flags that the instruction defines, memory and the fault
 * that ends each run have to agree. What a 386 did (test_recorded.c) covers
 * real mode alone, and so none of the limits, rights and selectors here.
 *
 * Left out: what later processors do otherwise than a 386 or 486 (instructions
 * that came after them, VEX's places, SLDT and its kin, which Linux hides),
 * INT 3, INTO and INT 80h, whose gates Linux opens to a program, its own flat
 * segments, results that Intel leaves undefined, and x87 instructions.
 */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "decode16.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"
#include "native.h"

#define CASES 200000U
#define SEED 0x9E3779B97F4A7C15ULL

/* The guest's memory: code, data and stack, 64 KB each. Two pages cannot be read, one not written.
 */
#define CODE_BASE NATIVE_BASE
#define DATA_BASE (NATIVE_BASE + 0x10000U)
#define STACK_BASE (NATIVE_BASE + 0x20000U)
#define AREA_SIZE 0x10000U
#define DATA_READ_ONLY (DATA_BASE + 0x8000U)
#define DATA_CLOSED (DATA_BASE + 0x9000U)
#define STACK_CLOSED (STACK_BASE + 0x6000U)

#define HALT 0xF4U
#define FLAG_FIXED 0x2U
#define FLAG_RESUME 0x10000U
#define ALIGNMENT_CHECK 17U
#define STACK_FAULT 12U
#define PROTECTION_FAULT 13U
#define PAGE_FAULT 14U
/* What a processor of today says of a page that it was refused code from, and a 486 does not. */
#define PAGE_FAULT_FETCH 0x10U
/* What begins from here on may go past the last of the 4 GB's bytes: no operand is longer. */
#define NEAR_THE_END 0xFFFFFF00U
#define CACHE_LINE 64U

/* A descriptor's type: accessed always, as Linux makes it. */
#define TYPE_READ 0x1U
#define TYPE_WRITE 0x3U
#define TYPE_DOWN_READ 0x5U
#define TYPE_DOWN_WRITE 0x7U
#define TYPE_CODE 0x9U
#define TYPE_CODE_READ 0xBU
#define HIGH_FIXED 0x00107000U
#define HIGH_PRESENT 0x00008000U
#define HIGH_BIG 0x00400000U
#define HIGH_PAGES 0x00800000U

typedef enum
{
    SegmentNone,
    SegmentCode16,
    SegmentCode32,
    SegmentCode16Short,
    SegmentCode32Short,
    SegmentData,
    SegmentDataShort,
    SegmentDataRead,
    SegmentDown16,
    SegmentDown32,
    SegmentDataBig,
    SegmentDataByte,
    SegmentDataAbsent,
    SegmentCodeAbsent,
    SegmentStack16,
    SegmentStack32,
    SegmentStack16Short,
    SegmentStack32Short,
    SegmentStackDown16,
    SegmentStackDown32,
    SegmentDataPages,
    SegmentCodeData,
    SegmentEmpty,
    SegmentDownRead,
    SegmentCodeFlat,
    SegmentDataFlat,
    SEGMENTS
} segment_t;

typedef struct
{
    uint32_t base;
    /* As the descriptor has it: in pages with HIGH_PAGES. */
    uint32_t limit;
    uint32_t type;
    uint32_t high;
} SegmentShape;

static const SegmentShape shapes[SEGMENTS] = {
    [SegmentCode16] = {CODE_BASE, 0xFFFFU, TYPE_CODE_READ, HIGH_PRESENT},
    [SegmentCode32] = {CODE_BASE, 0xFFFFU, TYPE_CODE_READ, HIGH_PRESENT | HIGH_BIG},
    [SegmentCode16Short] = {CODE_BASE, 0x23FFU, TYPE_CODE, HIGH_PRESENT},
    [SegmentCode32Short] = {CODE_BASE, 0x4FFFU, TYPE_CODE, HIGH_PRESENT | HIGH_BIG},
    [SegmentData] = {DATA_BASE, 0xFFFFU, TYPE_WRITE, HIGH_PRESENT},
    [SegmentDataShort] = {DATA_BASE + 0x123U, 0x0FFFU, TYPE_WRITE, HIGH_PRESENT},
    [SegmentDataRead] = {DATA_BASE + 0x2000U, 0x1FFFU, TYPE_READ, HIGH_PRESENT},
    [SegmentDown16] = {DATA_BASE, 0x2FFFU, TYPE_DOWN_WRITE, HIGH_PRESENT},
    [SegmentDown32] = {DATA_BASE + AREA_SIZE, 0xFFFF7U, TYPE_DOWN_WRITE,
                       HIGH_PRESENT | HIGH_BIG | HIGH_PAGES},
    [SegmentDataBig] = {DATA_BASE + 0x4000U, 0x0FFFU, TYPE_WRITE, HIGH_PRESENT | HIGH_BIG},
    [SegmentDataByte] = {DATA_BASE + 0x5000U, 0, TYPE_WRITE, HIGH_PRESENT},
    [SegmentDataAbsent] = {DATA_BASE, 0xFFFFU, TYPE_WRITE, 0},
    [SegmentCodeAbsent] = {CODE_BASE, 0xFFFFU, TYPE_CODE_READ, 0},
    [SegmentStack16] = {STACK_BASE, 0xFFFFU, TYPE_WRITE, HIGH_PRESENT},
    [SegmentStack32] = {STACK_BASE, 0xFFFFU, TYPE_WRITE, HIGH_PRESENT | HIGH_BIG},
    [SegmentStack16Short] = {STACK_BASE + 0x1001U, 0x0FFFU, TYPE_WRITE, HIGH_PRESENT},
    [SegmentStack32Short] = {STACK_BASE + 0x2000U, 0x2FFEU, TYPE_WRITE, HIGH_PRESENT | HIGH_BIG},
    [SegmentStackDown16] = {STACK_BASE, 0x7FFFU, TYPE_DOWN_WRITE, HIGH_PRESENT},
    [SegmentStackDown32] = {STACK_BASE + AREA_SIZE, 0xFFFFBU, TYPE_DOWN_WRITE,
                            HIGH_PRESENT | HIGH_BIG | HIGH_PAGES},
    [SegmentDataPages] = {DATA_BASE + 0x1000U, 2, TYPE_WRITE, HIGH_PRESENT | HIGH_PAGES},
    [SegmentCodeData] = {DATA_BASE, 0x0FFFU, TYPE_CODE_READ, HIGH_PRESENT},
    [SegmentDownRead] = {DATA_BASE, 0x0FFFU, TYPE_DOWN_READ, HIGH_PRESENT},
    [SegmentCodeFlat] = {0, 0xFFFFFU, TYPE_CODE_READ, HIGH_PRESENT | HIGH_BIG | HIGH_PAGES},
    [SegmentDataFlat] = {0, 0xFFFFFU, TYPE_WRITE, HIGH_PRESENT | HIGH_BIG | HIGH_PAGES},
};

static CpuDescriptor table[CPU_SELECTORS];
static uint8_t *native_memory;

/* The engine's side: the same linear addresses over memory of its own, a page's rights with it. */
static uint8_t engine_memory[NATIVE_SIZE];
static engine_page_t engine_pages[NATIVE_SIZE / NATIVE_PAGE];
/* Those that may be written, for the way that a flat program goes (EngineHost.pages). */
static uint8_t engine_table[ENGINE_PAGES];
static const Engine *const engine = &tiny386_engine;
static EngineProcessor *processor;
#define STEPS_MOST 300000U

static engine_page_t engine_page(void *context, uint32_t linear, uint8_t **place_out)
{
    uint32_t at = linear - NATIVE_BASE;

    (void) context;
    if (at >= NATIVE_SIZE) {
        return EnginePageNone;
    }
    *place_out = &engine_memory[at];

    return engine_pages[at / NATIVE_PAGE];
}

/* The same rights on both sides. */
static void set_page(uint32_t linear, engine_page_t page)
{
    native_page(linear, page != EnginePageNone, page == EnginePageWrite);
    engine_pages[(linear - NATIVE_BASE) / NATIVE_PAGE] = page;
}

static void fill_table(void)
{
    for (uint32_t at = 0; at < NATIVE_SIZE; at += NATIVE_PAGE) {
        uint8_t *entry = &engine_table[(NATIVE_BASE + at) / ENGINE_PAGE_SIZE];

        if (engine_pages[at / NATIVE_PAGE] == EnginePageWrite) {
            entry[0] = entry[-1] != EngineTableNone ? EngineTableHere : EngineTableFirst;
        }
    }
}

static void engine_run(GuestRegs *regs, CpuEvent *event)
{
    *event = (CpuEvent) {NATIVE_ENDLESS, 0, 0};
    (void) engine->run(processor, table, regs, STEPS_MOST, event);
}

/* The same numbers each time (xorshift64*). */
static uint64_t random_state;

static uint32_t next(void)
{
    random_state ^= random_state >> 12;
    random_state ^= random_state << 25;
    random_state ^= random_state >> 27;

    return (uint32_t) ((random_state * 0x2545F4914F6CDD1DULL) >> 32);
}

static uint32_t below(uint32_t bound)
{
    return next() % bound;
}

static bool chance(uint32_t percent)
{
    return below(100) < percent;
}

/* A number that is likely to matter: small, near some segment's end, or anything. */
static uint32_t draw_number(void)
{
    static const uint32_t ends[] = {0x0FFF, 0x1FFF, 0x23FF, 0x2FFF, 0x4FFF, 0x7FFF,
                                    0x8FFF, 0x9FFF, 0xBFFF, 0xFFFF, 0,      0xFFFF7FFF};

    switch (below(10)) {
    case 0:
    case 1:
    case 2:
        return below(0x20);
    case 3:
    case 4:
    case 5:
        return ends[below(sizeof(ends) / sizeof(ends[0]))] + below(20) - 14U;
    case 6:
        return 0xFFFFFFFFU - below(0x10);
    case 7:
        return below(0x10000);
    case 8:
        return below(0x1000);
    default:
        return next();
    }
}

/* A selector: of the table's mostly, then one past it, one of the kernel's, or none. */
static uint16_t draw_selector(void)
{
    uint32_t privilege = chance(85) ? 3 : below(4);

    if (chance(8)) {
        return (uint16_t) privilege;
    }
    if (chance(4)) {
        return (uint16_t) (0x10U | privilege);
    }

    return (uint16_t) ((1U + below(SEGMENTS + 2U)) << 3 | 4U | privilege);
}

/* Whether it is one that Linux gives every program, and we do not. */
static bool is_linux_selector(uint16_t selected)
{
    uint32_t index = CPU_SELECTOR_INDEX(selected);

    return (selected & 4U) == 0 && index >= 4 && index < 16;
}

static uint16_t one_of(const uint8_t *segments, uint32_t count)
{
    return CPU_SELECTOR(segments[below(count)]);
}

/* Flags that an instruction leaves undefined, by Intel's manual. */
#define CF 0x001U
#define PF 0x004U
#define AF 0x010U
#define ZF 0x040U
#define SF 0x080U
#define OF 0x800U
#define ALL_STATUS (CF | PF | AF | ZF | SF | OF)

typedef enum
{
    /* No ModRM byte. */
    ShapePlain,
    ShapeModrm,
    /* The same with memory alone, a register's form being another instruction or none. */
    ShapeMemory,
    ShapeString,
    /* A relative jump or call: never to itself. */
    ShapeRelative
} shape_t;

typedef struct
{
    /* 0Fxxh for the two-byte ones. */
    uint16_t first;
    uint16_t last;
    shape_t shape;
    /* The ModRM byte's middle fields that are taken. */
    uint8_t groups;
    uint16_t undefined;
} Row;

static const Row rows[] = {
    {0x00, 0x03, ShapeModrm, 0xFF, 0},
    {0x04, 0x07, ShapePlain, 0, 0},
    {0x08, 0x0B, ShapeModrm, 0xFF, AF},
    {0x0C, 0x0D, ShapePlain, 0, AF},
    {0x0E, 0x0E, ShapePlain, 0, 0},
    {0x10, 0x13, ShapeModrm, 0xFF, 0},
    {0x14, 0x17, ShapePlain, 0, 0},
    {0x18, 0x1B, ShapeModrm, 0xFF, 0},
    {0x1C, 0x1F, ShapePlain, 0, 0},
    {0x20, 0x23, ShapeModrm, 0xFF, AF},
    {0x24, 0x25, ShapePlain, 0, AF},
    {0x27, 0x27, ShapePlain, 0, OF},
    {0x28, 0x2B, ShapeModrm, 0xFF, 0},
    {0x2C, 0x2D, ShapePlain, 0, 0},
    {0x2F, 0x2F, ShapePlain, 0, OF},
    {0x30, 0x33, ShapeModrm, 0xFF, AF},
    {0x34, 0x35, ShapePlain, 0, AF},
    {0x37, 0x37, ShapePlain, 0, OF | SF | ZF | PF},
    {0x38, 0x3B, ShapeModrm, 0xFF, 0},
    {0x3C, 0x3D, ShapePlain, 0, 0},
    {0x3F, 0x3F, ShapePlain, 0, OF | SF | ZF | PF},
    {0x40, 0x61, ShapePlain, 0, 0},
    {0x62, 0x62, ShapeMemory, 0xFF, 0},
    {0x63, 0x63, ShapeModrm, 0xFF, 0},
    {0x68, 0x68, ShapePlain, 0, 0},
    {0x69, 0x69, ShapeModrm, 0xFF, SF | ZF | AF | PF},
    {0x6A, 0x6A, ShapePlain, 0, 0},
    {0x6B, 0x6B, ShapeModrm, 0xFF, SF | ZF | AF | PF},
    {0x6C, 0x6F, ShapeString, 0, 0},
    {0x70, 0x7F, ShapeRelative, 0, 0},
    {0x80, 0x83, ShapeModrm, 0xAD, 0},
    {0x80, 0x83, ShapeModrm, 0x52, AF},
    {0x84, 0x85, ShapeModrm, 0xFF, AF},
    {0x86, 0x8E, ShapeModrm, 0xFF, 0},
    {0x8F, 0x8F, ShapeModrm, 0x01, 0},
    {0x90, 0xA3, ShapePlain, 0, 0},
    {0xA4, 0xA7, ShapeString, 0, 0},
    {0xA8, 0xA9, ShapePlain, 0, AF},
    {0xAA, 0xAF, ShapeString, 0, 0},
    {0xB0, 0xBF, ShapePlain, 0, 0},
    {0xC0, 0xC1, ShapeModrm, 0xFF, 0},
    {0xC2, 0xC3, ShapePlain, 0, 0},
    {0xC4, 0xC5, ShapeMemory, 0xFF, 0},
    {0xC6, 0xC7, ShapeModrm, 0x01, 0},
    {0xC8, 0xCB, ShapePlain, 0, 0},
    {0xCD, 0xCD, ShapePlain, 0, 0},
    {0xCF, 0xCF, ShapePlain, 0, 0},
    {0xD0, 0xD3, ShapeModrm, 0xFF, 0},
    {0xD4, 0xD5, ShapePlain, 0, OF | AF | CF},
    {0xD6, 0xD7, ShapePlain, 0, 0},
    {0xE0, 0xE3, ShapeRelative, 0, 0},
    {0xE4, 0xE7, ShapePlain, 0, 0},
    {0xE8, 0xE9, ShapeRelative, 0, 0},
    {0xEA, 0xEA, ShapePlain, 0, 0},
    {0xEB, 0xEB, ShapeRelative, 0, 0},
    {0xEC, 0xEF, ShapePlain, 0, 0},
    {0xF4, 0xF5, ShapePlain, 0, 0},
    {0xF6, 0xF7, ShapeModrm, 0x03, AF},
    {0xF6, 0xF7, ShapeModrm, 0x0C, 0},
    {0xF6, 0xF7, ShapeModrm, 0x30, SF | ZF | AF | PF},
    {0xF6, 0xF7, ShapeModrm, 0xC0, ALL_STATUS},
    {0xF8, 0xFD, ShapePlain, 0, 0},
    {0xFE, 0xFE, ShapeModrm, 0x03, 0},
    {0xFF, 0xFF, ShapeModrm, 0x7F, 0},
    {0x0F00, 0x0F00, ShapeModrm, 0x3C, 0},
    {0x0F01, 0x0F01, ShapeMemory, 0xCC, 0},
    {0x0F02, 0x0F03, ShapeModrm, 0xFF, 0},
    {0x0F06, 0x0F06, ShapePlain, 0, 0},
    {0x0F08, 0x0F09, ShapePlain, 0, 0},
    {0x0F20, 0x0F20, ShapeModrm, 0x0D, 0},
    {0x0F22, 0x0F22, ShapeModrm, 0x0D, 0},
    {0x0F80, 0x0F8F, ShapeRelative, 0, 0},
    {0x0F90, 0x0F9F, ShapeModrm, 0xFF, 0},
    {0x0FA0, 0x0FA1, ShapePlain, 0, 0},
    {0x0FA3, 0x0FA3, ShapeModrm, 0xFF, OF | SF | AF | PF},
    {0x0FA4, 0x0FA5, ShapeModrm, 0xFF, 0},
    {0x0FA8, 0x0FA9, ShapePlain, 0, 0},
    {0x0FAB, 0x0FAB, ShapeModrm, 0xFF, OF | SF | AF | PF},
    {0x0FAC, 0x0FAD, ShapeModrm, 0xFF, 0},
    {0x0FAF, 0x0FAF, ShapeModrm, 0xFF, SF | ZF | AF | PF},
    {0x0FB0, 0x0FB1, ShapeModrm, 0xFF, 0},
    {0x0FB2, 0x0FB2, ShapeMemory, 0xFF, 0},
    {0x0FB3, 0x0FB3, ShapeModrm, 0xFF, OF | SF | AF | PF},
    {0x0FB4, 0x0FB5, ShapeMemory, 0xFF, 0},
    {0x0FB6, 0x0FB7, ShapeModrm, 0xFF, 0},
    {0x0FBA, 0x0FBA, ShapeModrm, 0xF0, OF | SF | AF | PF},
    {0x0FBB, 0x0FBB, ShapeModrm, 0xFF, OF | SF | AF | PF},
    {0x0FBC, 0x0FBD, ShapeModrm, 0xFF, CF | OF | SF | AF | PF},
    {0x0FBE, 0x0FC1, ShapeModrm, 0xFF, 0},
    {0x0FC8, 0x0FCF, ShapePlain, 0, 0},
};
#define ROWS_LEN (sizeof(rows) / sizeof(rows[0]))

#define CODE_MOST 40U

typedef struct
{
    const Row *row;
    uint16_t opcode;
    uint8_t modrm;
    uint8_t prefixes;
    /* The instruction, then HLTs. */
    uint8_t code[CODE_MOST];
    uint32_t length;
    bool lock;
    bool repeat;
    Decode16Instruction decoded;
    GuestRegs regs;
} Case;

static uint32_t segment_base(uint16_t selected)
{
    uint32_t index = CPU_SELECTOR_INDEX(selected);

    return (selected & 4U) != 0 && index < SEGMENTS ? shapes[index].base : 0;
}

static bool is_big(uint16_t selected)
{
    uint32_t index = CPU_SELECTOR_INDEX(selected);

    return index < SEGMENTS && (shapes[index].high & HIGH_BIG) != 0;
}

/* Where a code segment ends. */
static uint32_t code_end(uint16_t selected)
{
    const SegmentShape *shape = &shapes[CPU_SELECTOR_INDEX(selected)];

    return (shape->high & HIGH_PAGES) != 0 ? shape->limit << 12 | 0xFFFU : shape->limit;
}

static bool is_flat(const GuestRegs *regs)
{
    return CPU_SELECTOR_INDEX(regs->cs) == SegmentCodeFlat;
}

/*
 * A flat program, as one for Windows or behind a DOS extender is: its addresses
 * are whole, and those that it has in registers lead into its data mostly.
 */
static void draw_flat(GuestRegs *regs)
{
    uint32_t *const pointers[] = {&regs->eax, &regs->ebx, &regs->edx,
                                  &regs->esi, &regs->edi, &regs->ebp};

    for (uint32_t at = 0; at < sizeof(pointers) / sizeof(pointers[0]); at++) {
        if (chance(80)) {
            *pointers[at] = DATA_BASE + (*pointers[at] & (AREA_SIZE - 1U));
        }
    }
    regs->cs = CPU_SELECTOR(SegmentCodeFlat);
    regs->ss = CPU_SELECTOR(SegmentDataFlat);
    regs->ds = CPU_SELECTOR(SegmentDataFlat);
    regs->es = CPU_SELECTOR(SegmentDataFlat);
    regs->eip = CODE_BASE + 0x100U + below(AREA_SIZE - 0x200U);
    regs->esp = STACK_BASE + 0xC000U + (below(0x3000) & ~3U);
}

/*
 * Whether it goes nowhere but in its code: data is run by nobody here, for there
 * may be a system call in it.
 */
static bool stays_in_code(const Case *drawn, uint32_t distance)
{
    uint32_t to = drawn->regs.eip + drawn->length + distance - CODE_BASE;
    uint32_t group = drawn->modrm >> 3 & 7U;

    switch (drawn->opcode) {
    case 0x9A:
    case 0xC2:
    case 0xC3:
    case 0xCA:
    case 0xCB:
    case 0xCF:
    case 0xEA:
        return false;
    case 0xFF:
        return group < 2U || group > 5U;
    default:
        return drawn->row->shape != ShapeRelative || to < AREA_SIZE - CODE_MOST;
    }
}

static void draw_registers(GuestRegs *regs)
{
    static const uint8_t codes[] = {SegmentCode16,      SegmentCode32,     SegmentCode16,
                                    SegmentCode32,      SegmentCode16,     SegmentCode32,
                                    SegmentCode16Short, SegmentCode32Short};
    static const uint8_t stacks[] = {SegmentStack16,     SegmentStack32,      SegmentStack16,
                                     SegmentStack32,     SegmentStack16Short, SegmentStack32Short,
                                     SegmentStackDown16, SegmentStackDown32};
    static const uint8_t datas[] = {
        SegmentData,     SegmentData,    SegmentDataShort, SegmentDataRead,  SegmentDown16,
        SegmentDown32,   SegmentDataBig, SegmentDataByte,  SegmentDataPages, SegmentCodeData,
        SegmentDownRead, SegmentStack16, SegmentStack32,   SegmentCode16};
    regs->eax = draw_number();
    regs->ebx = draw_number();
    regs->ecx = chance(60) ? below(40) : draw_number();
    regs->edx = draw_number();
    regs->esi = draw_number();
    regs->edi = draw_number();
    regs->ebp = draw_number();
    regs->eflags = (next() & ALL_STATUS) | (chance(25) ? CPU_FLAG_DIRECTION : 0) | FLAG_FIXED |
                   CPU_FLAG_INTERRUPT;
    regs->cs = one_of(codes, sizeof(codes));
    regs->ss = one_of(stacks, sizeof(stacks));
    regs->ds = chance(7) ? 0 : one_of(datas, sizeof(datas));
    regs->es = chance(7) ? 0 : one_of(datas, sizeof(datas));
    regs->fs = chance(7) ? 0 : one_of(datas, sizeof(datas));
    regs->gs = chance(7) ? 0 : one_of(datas, sizeof(datas));

    uint32_t end = code_end(regs->cs);
    uint32_t stack = chance(70) ? 0xC000U + (below(0x3000) & ~3U) : draw_number();

    regs->eip = chance(6) ? end - below(16) : 0x100U + below(end - 0x200U);
    if (chance(20)) {
        stack = 0x800U + below(0x400);
    }
    if (CPU_SELECTOR_INDEX(regs->ss) == SegmentStackDown32 && chance(80)) {
        stack |= 0xFFFF0000U;
    }
    regs->esp = is_big(regs->ss) ? stack : NATIVE_ESP_HIGH | (stack & 0xFFFFU);
    if (chance(20)) {
        draw_flat(regs);
    }
}

/*
 * Whether nothing of it is where processors go ways of their own: a LOCK that
 * is refused, past the end of the code segment, and a far pointer or a pair of
 * bounds over the end of a 16-bit address, which the manual has fault and some
 * have wrap.
 */
static bool all_there(const Case *drawn)
{
    const Decode16Instruction *decoded = &drawn->decoded;
    uint32_t group = drawn->modrm >> 3 & 7U;
    bool is_pair = (drawn->row->shape == ShapeMemory && drawn->opcode != 0x0F01U) ||
                   (drawn->opcode == 0xFFU && (group == 3 || group == 5));

    if (drawn->lock && drawn->regs.eip + drawn->length - 1U > code_end(drawn->regs.cs)) {
        return false;
    }

    return !is_pair || decoded->address32 || decoded->operand_count == 0 ||
           decoded->operands[0].offset + 8U <= 0x10000U;
}

/* What is in @p drawn->code decoded, and HLTs after it; false for one that must not be run. */
static bool settle(Case *drawn)
{
    Decode16Instruction *decoded = &drawn->decoded;
    const uint8_t *code = drawn->code;
    uint32_t distance = 0;

    if (!decode_instruction(code, DECODE16_INSTRUCTION_MAX, is_big(drawn->regs.cs), &drawn->regs,
                            decoded)) {
        return false;
    }
    drawn->length = decoded->length;
    memset(&drawn->code[drawn->length], HALT, CODE_MOST - drawn->length);
    /* No system call, not even for one who jumps into the instruction. */
    for (uint32_t at = 0; at + 1U < drawn->length; at++) {
        if ((code[at] == 0xCDU && code[at + 1U] == 0x80U) ||
            (code[at] == 0x0FU && (code[at + 1U] == 0x05U || code[at + 1U] == 0x34U))) {
            return false;
        }
    }
    if (drawn->opcode == 0xCDU &&
        (code[drawn->length - 1U] == 3 || code[drawn->length - 1U] == 4)) {
        return false;
    }
    if (drawn->row->shape == ShapeRelative) {
        uint32_t size = drawn->opcode < 0x100U && drawn->opcode != 0xE8U && drawn->opcode != 0xE9U
                            ? 1U
                            : (decoded->operand32 ? 4U : 2U);

        memcpy(&distance, &code[drawn->length - size], size);
        distance = size == 1U   ? (uint32_t) (int8_t) distance
                   : size == 2U ? (uint32_t) (int16_t) distance
                                : distance;
        if (distance > 0xFFFFFFFFU - drawn->length) {
            return false;
        }
    }
    if (is_flat(&drawn->regs) && !stays_in_code(drawn, distance)) {
        return false;
    }
    /*
     * A locked access over two cache lines: the processor stops every other
     * for it, so Linux slows the program down, and says so in its log.
     */
    if (drawn->lock || ((drawn->opcode & ~1U) == 0x86U && drawn->modrm < 0xC0U)) {
        const uint16_t selectors[] = {drawn->regs.es, drawn->regs.cs, drawn->regs.ss,
                                      drawn->regs.ds, drawn->regs.fs, drawn->regs.gs};

        if (drawn->opcode >= 0x0FA3U && drawn->opcode <= 0x0FBBU && drawn->opcode != 0x0FBAU) {
            return false;
        }
        for (uint32_t at = 0; at < decoded->operand_count; at++) {
            const Decode16Operand *operand = &decoded->operands[at];
            uint32_t linear = segment_base(selectors[operand->segment]) + operand->offset;

            if (linear % CACHE_LINE + operand->size > CACHE_LINE) {
                return false;
            }
        }
    }
    if (!all_there(drawn)) {
        return false;
    }
    /* BSWAP of 16 bits, and a double shift of 16 past them: undefined. */
    if (drawn->opcode >= 0x0FC8U && !decoded->operand32) {
        return false;
    }
    if (((drawn->opcode & ~0x9U) == 0x0FA4U) && !decoded->operand32) {
        uint32_t count = (drawn->opcode & 1U) != 0 ? drawn->regs.ecx : code[drawn->length - 1U];

        return (count & 31U) <= 16U;
    }

    return true;
}

static void draw(Case *drawn)
{
    static const uint8_t overrides[] = {0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65};

    do {
        uint32_t at = 0;
        uint32_t values[3] = {draw_number(), draw_number(), draw_number()};
        const Row *row = &rows[below(ROWS_LEN)];

        drawn->row = row;
        drawn->opcode = (uint16_t) (row->first + below(row->last - row->first + 1U));
        draw_registers(&drawn->regs);
        drawn->lock = chance(4);
        drawn->repeat = row->shape == ShapeString && chance(60);
        /* A repeated one is trapped behind each of its rounds. */
        if (chance(3)) {
            drawn->regs.eflags |= CPU_FLAG_TRAP;
        }
        if (chance(25)) {
            drawn->code[at++] = 0x66;
        }
        if (chance(25)) {
            drawn->code[at++] = 0x67;
        }
        if (chance(30)) {
            drawn->code[at++] = overrides[below(sizeof(overrides))];
        }
        if (drawn->lock) {
            drawn->code[at++] = 0xF0;
        }
        if (drawn->repeat) {
            drawn->code[at++] = chance(50) ? 0xF3 : 0xF2;
        }
        drawn->prefixes = (uint8_t) at;
        if (drawn->opcode >= 0x100U) {
            drawn->code[at++] = 0x0F;
        }
        drawn->code[at++] = (uint8_t) drawn->opcode;
        drawn->modrm = (uint8_t) next();
        if (row->shape == ShapeMemory && drawn->modrm >= 0xC0U) {
            drawn->modrm = (uint8_t) (drawn->modrm & 0x7FU);
        }
        if (row->shape == ShapeModrm || row->shape == ShapeMemory) {
            while ((row->groups >> (drawn->modrm >> 3 & 7U) & 1U) == 0) {
                drawn->modrm = (uint8_t) (drawn->modrm + 8U);
                if (row->shape == ShapeMemory && drawn->modrm >= 0xC0U) {
                    drawn->modrm = (uint8_t) (drawn->modrm & 0x3FU);
                }
            }
            drawn->code[at++] = drawn->modrm;
            if (chance(50)) {
                drawn->code[at++] = (uint8_t) next();
            }
        }
        if (drawn->opcode == 0x9AU || drawn->opcode == 0xEAU) {
            values[1] = draw_selector() | ((uint32_t) draw_selector() << 16);
            values[0] = (values[0] & 0xFFFFU) | (chance(50) ? values[1] << 16 : 0);
        }
        memcpy(&drawn->code[at], values, sizeof(values));
    } while (!settle(drawn));
}

/* The flags that the manual says nothing of after this instruction. */
static uint32_t undefined_flags(const Case *drawn)
{
    uint32_t group = drawn->modrm >> 3 & 7U;
    uint32_t bits = (drawn->opcode & 1U) == 0 ? 8U : (drawn->decoded.operand32 ? 32U : 16U);
    uint32_t count = 1;

    switch (drawn->opcode) {
    case 0xC0:
    case 0xC1:
    case 0x0FA4:
    case 0x0FAC:
        count = drawn->code[drawn->length - 1U] & 31U;
        break;
    case 0xD2:
    case 0xD3:
    case 0x0FA5:
    case 0x0FAD:
        count = drawn->regs.ecx & 31U;
        break;
    case 0xD0:
    case 0xD1:
        break;
    default:
        return drawn->row->undefined;
    }
    if (count == 0) {
        return 0;
    }
    if (drawn->opcode >= 0x100U) {
        return AF | (count != 1U ? OF : 0);
    }
    if (group < 4U) {
        return count != 1U ? OF : 0;
    }

    return AF | (count != 1U ? OF : 0) | (group != 7U && count >= bits ? CF : 0);
}

typedef enum
{
    DiffersNot = 0,
    DiffersEvent = 1,
    DiffersRegisters = 2,
    DiffersFlags = 4,
    DiffersMemory = 8
} differs_t;

static bool same_memory(void)
{
    static const uint32_t closed[] = {DATA_CLOSED, STACK_CLOSED, NATIVE_BASE + NATIVE_SIZE};
    uint32_t from = 0;

    for (uint32_t at = 0; at < 3; at++) {
        uint32_t to = closed[at] - NATIVE_BASE;

        if (memcmp(&native_memory[from], &engine_memory[from], to - from) != 0) {
            memcpy(&engine_memory[from], &native_memory[from], to - from);
            for (; at < 3; at++) {
                to = closed[at] - NATIVE_BASE;
                memcpy(&engine_memory[from], &native_memory[from], to - from);
                from = to + NATIVE_PAGE;
            }
            return false;
        }
        from = to + NATIVE_PAGE;
    }

    return true;
}

/* The null selectors 1 to 3 as 0: the way back from an interrupt makes them so, whoever's it is. */
static void settle_nulls(GuestRegs *regs)
{
    regs->ds = regs->ds < 4 ? 0 : regs->ds;
    regs->es = regs->es < 4 ? 0 : regs->es;
    regs->fs = regs->fs < 4 ? 0 : regs->fs;
    regs->gs = regs->gs < 4 ? 0 : regs->gs;
}

static unsigned compare(const Case *drawn, const GuestRegs *native, const CpuEvent *native_event,
                        const GuestRegs *ours, const CpuEvent *event)
{
    uint32_t flags = ALL_STATUS | CPU_FLAG_TRAP | CPU_FLAG_DIRECTION | 0x7000U;
    unsigned differs = DiffersNot;
    GuestRegs left = *native;
    GuestRegs right = *ours;

    if (memcmp(native_event, event, sizeof(*event)) != 0) {
        differs |= DiffersEvent;
    }
    left.eflags = 0;
    right.eflags = 0;
    settle_nulls(&left);
    settle_nulls(&right);
    if (memcmp(&left, &right, sizeof(left)) != 0) {
        differs |= DiffersRegisters;
    }
    if (((native->eflags ^ ours->eflags) & flags & ~undefined_flags(drawn)) != 0) {
        differs |= DiffersFlags;
    }
    if (!same_memory()) {
        differs |= DiffersMemory;
    }

    return differs;
}

/*
 * What this PC says in an engine's words: of a page only what a 486 says of it.
 * And what goes past the last of the 4 GB's bytes has left a flat segment and
 * its pages at once; a processor may refuse it by either, one PC's cores do not
 * always agree, and an engine has the pages.
 */
static void settle_event(const GuestRegs *regs, CpuEvent *native, const CpuEvent *event)
{
    if (native->vector == PAGE_FAULT) {
        native->error &= ~PAGE_FAULT_FETCH;
    }
    if (is_flat(regs) && event->vector == PAGE_FAULT && event->address >= NEAR_THE_END &&
        (native->vector == PROTECTION_FAULT || native->vector == STACK_FAULT) &&
        native->error == 0) {
        *native = *event;
    }
}

/* Whether @p regs lead to what is no code, where a PC of today runs nothing and a 486 does. */
static bool runs_data(const GuestRegs *regs)
{
    return regs->eip <= code_end(regs->cs) &&
           segment_base(regs->cs) + regs->eip - DATA_BASE < NATIVE_SIZE - AREA_SIZE;
}

/*
 * Whether the case is none to compare: it loads, or asks about, a segment of
 * Linux's, or an entry of ours where Linux has one of its own; it goes to run
 * data; Linux has taken an instruction on itself that it read past the
 * segment's end, and may have made a fault of its own of it; or it is a CALL
 * into itself, which may fault with its address already pushed. Nor a repeated
 * one that has written over itself, which is read again behind any interrupt
 * that comes, and by the engine is not; nor a port's of no rounds under the trap
 * flag, which this PC refuses and the engine passes over.
 */
static bool is_nothing_to_compare(const Case *drawn, const GuestRegs *native,
                                  const CpuEvent *native_event, const CpuEvent *event)
{
    const Decode16Operand *operand = &drawn->decoded.operands[0];
    const uint16_t selectors[] = {drawn->regs.es, drawn->regs.cs, drawn->regs.ss,
                                  drawn->regs.ds, drawn->regs.fs, drawn->regs.gs};
    const uint32_t registers[] = {drawn->regs.eax, drawn->regs.ecx, drawn->regs.edx,
                                  drawn->regs.ebx, drawn->regs.esp, drawn->regs.ebp,
                                  drawn->regs.esi, drawn->regs.edi};
    uint16_t asked = 0;
    uint32_t code_at = segment_base(drawn->regs.cs) + drawn->regs.eip - NATIVE_BASE;

    if (drawn->repeat && is_flat(&drawn->regs) &&
        memcmp(&native_memory[code_at], drawn->code, drawn->length) != 0) {
        return true;
    }
    if (drawn->repeat && (drawn->opcode & ~3U) == 0x6CU &&
        (drawn->regs.eflags & CPU_FLAG_TRAP) != 0 &&
        (drawn->decoded.address32 ? drawn->regs.ecx : drawn->regs.ecx & 0xFFFFU) == 0) {
        return true;
    }
    if (is_linux_selector(native->cs) || is_linux_selector(native->ss) ||
        is_linux_selector(native->ds) || is_linux_selector(native->es) ||
        is_linux_selector(native->fs) || is_linux_selector(native->gs) || runs_data(native) ||
        (event->vector == 13U && is_linux_selector((uint16_t) event->error)) ||
        (native_event->vector == 13U && is_linux_selector((uint16_t) native_event->error)) ||
        (native->eip != 0 && native->eip - 1U > code_end(native->cs)) ||
        (native_event->vector == 14U && event->vector == 13U &&
         drawn->regs.eip + drawn->length > code_end(drawn->regs.cs)) ||
        (native->eip - drawn->regs.eip < drawn->length &&
         (native->eip != drawn->regs.eip || native->esp != drawn->regs.esp))) {
        return true;
    }
    if (drawn->opcode != 0x0F00U && drawn->opcode != 0x0F02U && drawn->opcode != 0x0F03U) {
        return false;
    }
    if (drawn->modrm >= 0xC0U) {
        asked = (uint16_t) registers[drawn->modrm & 7U];
    } else {
        uint32_t at = segment_base(selectors[operand->segment]) + operand->offset - NATIVE_BASE;

        if (at < NATIVE_SIZE - 1U) {
            memcpy(&asked, &engine_memory[at], sizeof(asked));
        }
    }

    return is_linux_selector(asked);
}

/*
 * A CALL that faults for where it leads to: some processors have pushed the
 * address to come back to by then, some have not, and a PUSHA that runs into
 * the stack's end some of its registers. Below the stack pointer it is
 * nobody's, so what was there is put back. A POPA has loaded some by then.
 */
#define PUSHED_MOST 32U

static uint8_t *pushed_at(const GuestRegs *regs, uint32_t at)
{
    uint32_t offset = regs->esp - 1U - at;
    uint32_t linear = segment_base(regs->ss) + (is_big(regs->ss) ? offset : offset & 0xFFFFU);

    return linear - STACK_BASE < AREA_SIZE && (linear & ~0xFFFU) != STACK_CLOSED
               ? &native_memory[linear - NATIVE_BASE]
               : NULL;
}

static void pushed_keep(const GuestRegs *regs, uint8_t *kept)
{
    for (uint32_t at = 0; at < PUSHED_MOST; at++) {
        const uint8_t *from = pushed_at(regs, at);

        kept[at] = from != NULL ? *from : 0;
    }
}

static void put_back(const Case *drawn, GuestRegs *native, const uint8_t *kept)
{
    bool is_push = drawn->opcode == 0xE8U || drawn->opcode == 0x9AU || drawn->opcode == 0xFFU ||
                   drawn->opcode == 0x60U;

    if (native->eip != drawn->regs.eip) {
        return;
    }
    for (uint32_t at = 0; is_push && at < PUSHED_MOST; at++) {
        uint8_t *to = pushed_at(&drawn->regs, at);

        if (to != NULL) {
            *to = kept[at];
        }
    }
    if (drawn->opcode == 0x61U) {
        *native = drawn->regs;
    }
}

static void fill_memory(void)
{
    memset(native_memory, HALT, AREA_SIZE);
    for (uint32_t at = AREA_SIZE; at < NATIVE_SIZE; at += 4) {
        uint32_t value;

        switch (below(4)) {
        case 0:
            value = draw_selector() | ((uint32_t) draw_selector() << 16);
            break;
        case 1:
            value = below(0x10000) | ((uint32_t) draw_selector() << 16);
            break;
        case 2:
            value = draw_number();
            break;
        default:
            value = next();
            break;
        }
        memcpy(&native_memory[at], &value, sizeof(value));
    }
}

static void print_regs(const char *who, const GuestRegs *regs, const CpuEvent *event)
{
    printf("    %-7s eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x esp %08x\n",
           who, regs->eax, regs->ebx, regs->ecx, regs->edx, regs->esi, regs->edi, regs->ebp,
           regs->esp);
    printf("            cs:eip %02x:%08x flags %05x ss %02x ds %02x es %02x fs %02x gs %02x",
           regs->cs, regs->eip, regs->eflags, regs->ss, regs->ds, regs->es, regs->fs, regs->gs);
    if (event != NULL) {
        printf("; fault %u error %x at %08x", event->vector, event->error, event->address);
    }
    printf("\n");
}

static void report(uint32_t number, const Case *drawn, unsigned differs, const GuestRegs *native,
                   const CpuEvent *native_event, const GuestRegs *ours, const CpuEvent *event)
{
    printf("case %u, opcode %x, differs in%s%s%s%s:", number, drawn->opcode,
           (differs & DiffersEvent) != 0 ? " fault" : "",
           (differs & DiffersRegisters) != 0 ? " registers" : "",
           (differs & DiffersFlags) != 0 ? " flags" : "",
           (differs & DiffersMemory) != 0 ? " memory" : "");
    for (uint32_t at = 0; at < drawn->length; at++) {
        printf(" %02X", drawn->code[at]);
    }
    printf("\n");
    print_regs("before", &drawn->regs, NULL);
    print_regs("native", native, native_event);
    print_regs("engine", ours, event);
}

void test_engine_native(uint32_t examples)
{
    static uint32_t wrong[ROWS_LEN][16];
    uint32_t wrong_count = 0;
    uint32_t left_out = 0;

    native_memory = native_start();
    if (native_memory == NULL) {
        printf("this machine cannot run such code itself: left out\n");
        return;
    }
    random_state = SEED;
    for (uint32_t at = SegmentCode16; at < SEGMENTS; at++) {
        const SegmentShape *shape = &shapes[at];

        if (at != SegmentEmpty) {
            table[at].low = (shape->base << 16) | (shape->limit & 0xFFFFU);
            table[at].high = (shape->base >> 16 & 0xFFU) | (shape->type << 8) | HIGH_FIXED |
                             shape->high | (shape->limit & 0xF0000U) | (shape->base & 0xFF000000U);
            host_expect("a native segment", native_segment(at, table[at]));
        }
    }
    fill_memory();
    memcpy(engine_memory, native_memory, NATIVE_SIZE);
    for (uint32_t at = 0; at < NATIVE_SIZE; at += NATIVE_PAGE) {
        engine_pages[at / NATIVE_PAGE] = EnginePageWrite;
    }
    set_page(DATA_READ_ONLY, EnginePageRead);
    set_page(DATA_CLOSED, EnginePageNone);
    set_page(STACK_CLOSED, EnginePageNone);
    fill_table();
    /* So that a page is behind the base at its own address, as the table has it. */
    processor =
        engine->make(&(EngineHost) {.base = (uint8_t *) ((uintptr_t) engine_memory - NATIVE_BASE),
                                    .page = engine_page,
                                    .pages = engine_table});
    host_expect("a processor", processor != NULL);

    for (uint32_t number = 0; number < CASES; number++) {
        Case drawn;
        CpuEvent native_event;
        CpuEvent event;

        draw(&drawn);

        uint32_t at = segment_base(drawn.regs.cs) + drawn.regs.eip - NATIVE_BASE;
        uint32_t size = at + CODE_MOST > AREA_SIZE ? AREA_SIZE - at : CODE_MOST;
        GuestRegs native = drawn.regs;
        GuestRegs ours = drawn.regs;
        uint8_t kept[PUSHED_MOST];

        memcpy(&native_memory[at], drawn.code, size);
        memcpy(&engine_memory[at], drawn.code, size);
        pushed_keep(&drawn.regs, kept);
        native_run(&native, &native_event);
        put_back(&drawn, &native, kept);
        engine_run(&ours, &event);
        native.eflags &= ~FLAG_RESUME;
        settle_event(&drawn.regs, &native_event, &event);

        unsigned differs = compare(&drawn, &native, &native_event, &ours, &event);

        /* An alignment check is the 486's, which the engine leaves out. */
        if (native_event.vector == ALIGNMENT_CHECK ||
            is_nothing_to_compare(&drawn, &native, &native_event, &event)) {
            left_out++;
            differs = DiffersNot;
            /* Linux writes where it takes the instruction to point: into the code too. */
            memset(native_memory, HALT, AREA_SIZE);
            memset(engine_memory, HALT, AREA_SIZE);
        }
        if (differs != DiffersNot) {
            if (wrong_count < examples) {
                report(number, &drawn, differs, &native, &native_event, &ours, &event);
            }
            wrong[drawn.row - rows][differs]++;
            wrong_count++;
        }
        memset(&native_memory[at], HALT, size);
        memset(&engine_memory[at], HALT, size);
        if (is_flat(&drawn.regs)) {
            /* It can have written into its code, wherever that is. */
            memset(native_memory, HALT, AREA_SIZE);
            memset(engine_memory, HALT, AREA_SIZE);
        }
    }
    native_end();
    engine->end(processor);
    host_expect_u32("cases that come out otherwise than on this processor", wrong_count, 0);
    for (uint32_t row = 0; wrong_count != 0 && row < ROWS_LEN; row++) {
        for (uint32_t differs = 1; differs < 16; differs++) {
            if (wrong[row][differs] != 0) {
                printf("%04X-%04X /%02X: %u differ in%s%s%s%s\n", rows[row].first, rows[row].last,
                       rows[row].groups, wrong[row][differs],
                       (differs & DiffersEvent) != 0 ? " fault" : "",
                       (differs & DiffersRegisters) != 0 ? " registers" : "",
                       (differs & DiffersFlags) != 0 ? " flags" : "",
                       (differs & DiffersMemory) != 0 ? " memory" : "");
            }
        }
    }
    printf("%u cases run, %u of them left out\n", CASES, left_out);
}
