/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Tiny386's processor (third_party/tiny386) as an engine, and the one file of
 * ours that knows it. It has paging on, so that it asks for each page, and no
 * page tables, no interrupt table and no task state segment.
 */
#include <stddef.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>

#include "engine.h"
#include "i386.h"

/* Which processor a program finds: 4 is a 486, which has no CPUID. */
#define GENERATION 4
#define EVERY_ADDRESS (INT64_C(1) << 32)

/* Protected mode, paging, and an x87 that is there. */
#define CR0_RUNNING 0x80000011U
#define FLAG_FIXED 0x00000002U
#define FLAG_IOPL 0x00003000U
#define FLAG_RESUME 0x00010000U
#define FLAG_VIRTUAL_8086 0x00020000U
#define FLAGS_OF_THE_SYSTEM (FLAG_IOPL | FLAG_RESUME | FLAG_VIRTUAL_8086)

#define GENERAL_PROTECTION 13U
#define PAGE_FAULT 14U
#define PRIVILEGE_3 3U
#define SELECTOR_LOCAL 4U
#define TABLE_LIMIT (CPU_SELECTORS * sizeof(CpuDescriptor) - 1U)
#define DESCRIPTOR_PAGES 0x00800000U

/* Tiny386's numbers of the segment registers. */
enum
{
    IndexEs,
    IndexCs,
    IndexSs,
    IndexDs,
    IndexFs,
    IndexGs
};

/* The segments that he has loaded, by their selectors. */
typedef struct
{
    uint16_t cs;
    uint16_t ss;
    uint16_t ds;
    uint16_t es;
    uint16_t fs;
    uint16_t gs;
} Selectors;

struct EngineProcessor
{
    EngineHost host;
    CPUI386 *cpu;
    CPU_CB *calls;
    /* The system's descriptors, and whether they are the host's (system()). */
    CpuDescriptor *system;
    bool is_flat;
    /* What a flat program stopped with, if one did. */
    bool has_loaded;
    Selectors loaded;
};

/*
 * What a program finds without a table of its own, by numbers that programs
 * for Windows 95 know: 40h is the BIOS's data, as in our kernel (ADR-337). The
 * processor would mark it as accessed, and it is already.
 */
static CpuDescriptor system_table[] = {
    [8] = {0x040002FFU, 0x0000F300U},
};

static int page(void *context, uint32_t linear, uint32_t *at_out)
{
    const EngineProcessor *processor = context;
    uint8_t *place = NULL;
    engine_page_t may = processor->host.page(processor->host.context, linear, &place);

    if (may == EnginePageNone) {
        return 0;
    }
    *at_out = (uint32_t) ((uintptr_t) place - (uintptr_t) processor->host.base);

    return may == EnginePageWrite ? 3 : 1;
}

static EngineProcessor *make(const EngineHost *host)
{
    EngineProcessor *processor = malloc(sizeof(*processor));
    CPUI386_State state = {.flags = FLAG_FIXED, .cr0 = CR0_RUNNING};

#ifdef I386_MEMORY_FROM_0
    /* Compiled for a host that has it nowhere else (cmake/Engine.cmake). */
    if (host->base != NULL) {
        free(processor);
        return NULL;
    }
#endif
    if (processor == NULL) {
        return NULL;
    }
    processor->host = *host;
    processor->cpu = cpui386_new(GENERATION, (char *) host->base, EVERY_ADDRESS, &processor->calls);
    if (processor->cpu == NULL) {
        free(processor);
        return NULL;
    }
    cpui386_enable_fpu(processor->cpu);
    processor->calls->host = processor;
    processor->calls->page = page;
    processor->calls->own_from = host->own_from;
    processor->calls->own_size = host->own_size;
#ifdef I386_PAGE_TABLE
    processor->calls->pages = host->pages;
#endif
    processor->system = system_table;
    processor->is_flat = false;
    processor->has_loaded = false;
    processor->calls->tables[0] = &system_table[0].low;
    processor->calls->table_limits[0] = sizeof(system_table) - 1U;
    cpui386_set_state(processor->cpu, &state);

    return processor;
}

static void end(EngineProcessor *processor)
{
    cpui386_delete(processor->cpu);
    free(processor);
}

/* Data that cannot be reached any more is as if it had not been named. */
static void load_data(CPUI386 *cpu, int index, uint16_t selector)
{
    if (!cpui386_load_seg(cpu, index, selector)) {
        (void) cpui386_load_seg(cpu, index, 0);
    }
}

static bool refuse(CpuEvent *event, uint32_t vector, uint32_t error)
{
    *event = (CpuEvent) {vector, error, 0};

    return false;
}

/* The last offset of the segment that @p selector names, one that has just been loaded. */
static uint32_t segment_end(const EngineProcessor *processor, const CpuDescriptor *table,
                            uint16_t selector)
{
    const CpuDescriptor *from = (selector & SELECTOR_LOCAL) != 0 ? table : processor->system;
    CpuDescriptor descriptor = from[CPU_SELECTOR_INDEX(selector)];
    uint32_t limit = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000U);

    return (descriptor.high & DESCRIPTOR_PAGES) != 0 ? (limit << 12) | 0xFFFU : limit;
}

/*
 * Whether he has all of them from the last time: nearly always, where a program
 * comes back from a call of its system's, and to load them again would be most of
 * what such a call costs here. A flat program's descriptors stay as they are
 * (system()); one with a table of its own can have changed that.
 */
static bool is_loaded(const EngineProcessor *processor, const CpuDescriptor *table,
                      const GuestRegs *regs)
{
    const Selectors *loaded = &processor->loaded;

    return processor->has_loaded && table == NULL && regs->cs == loaded->cs &&
           regs->ss == loaded->ss && regs->ds == loaded->ds && regs->es == loaded->es &&
           regs->fs == loaded->fs && regs->gs == loaded->gs;
}

/* Whether guest code can begin: CS first, then EIP inside it, then SS, as our kernel looks. */
static bool load_segments(const EngineProcessor *processor, const CpuDescriptor *table,
                          bool is_real, const GuestRegs *regs, CpuEvent *event)
{
    CPUI386 *cpu = processor->cpu;
    bool has_them = is_loaded(processor, table, regs);

    if (!is_real && (regs->cs & PRIVILEGE_3) != PRIVILEGE_3) {
        return refuse(event, GENERAL_PROTECTION, regs->cs & ~PRIVILEGE_3);
    }
    if (!has_them && !cpui386_load_seg(cpu, IndexCs, regs->cs)) {
        return refuse(event, (uint32_t) cpui386_get_excno(cpu), cpui386_get_excerr(cpu));
    }
    if (!is_real && regs->eip > segment_end(processor, table, regs->cs)) {
        return refuse(event, GENERAL_PROTECTION, 0);
    }
    if (has_them) {
        return true;
    }
    if (!cpui386_load_seg(cpu, IndexSs, regs->ss)) {
        return refuse(event, (uint32_t) cpui386_get_excno(cpu), cpui386_get_excerr(cpu));
    }
    load_data(cpu, IndexDs, regs->ds);
    load_data(cpu, IndexEs, regs->es);
    load_data(cpu, IndexFs, regs->fs);
    load_data(cpu, IndexGs, regs->gs);

    return true;
}

static void give_registers(CPUI386 *cpu, GuestRegs *regs, uint32_t *address_out)
{
    CPUI386_State state;

    cpui386_get_state(cpu, &state);
    regs->eax = state.gpr[0];
    regs->ecx = state.gpr[1];
    regs->edx = state.gpr[2];
    regs->ebx = state.gpr[3];
    regs->esp = state.gpr[4];
    regs->ebp = state.gpr[5];
    regs->esi = state.gpr[6];
    regs->edi = state.gpr[7];
    regs->eip = state.ip;
    regs->eflags = state.flags & ~FLAGS_OF_THE_SYSTEM;
    regs->es = (uint16_t) state.seg[IndexEs];
    regs->cs = (uint16_t) state.seg[IndexCs];
    regs->ss = (uint16_t) state.seg[IndexSs];
    regs->ds = (uint16_t) state.seg[IndexDs];
    regs->fs = (uint16_t) state.seg[IndexFs];
    regs->gs = (uint16_t) state.seg[IndexGs];
    *address_out = state.cr2;
}

/* Whether a fault has pushed an error code: double faults, and 10 to 14. */
static bool has_error_code(uint32_t vector)
{
    return vector == 8U || (vector >= 10U && vector <= PAGE_FAULT);
}

static engine_end_t run(EngineProcessor *processor, CpuDescriptor *table, GuestRegs *regs,
                        uint32_t instructions, CpuEvent *event)
{
    CPUI386 *cpu = processor->cpu;
    bool is_real = table == NULL && !processor->is_flat;
    CPUI386_State state = {
        .gpr = {regs->eax, regs->ecx, regs->edx, regs->ebx, regs->esp, regs->ebp, regs->esi,
                regs->edi},
        .ip = regs->eip,
        .flags = (regs->eflags & ~FLAGS_OF_THE_SYSTEM) | FLAG_FIXED | CPU_FLAG_INTERRUPT |
                 (is_real ? FLAG_VIRTUAL_8086 : 0),
    };
    uint32_t address;
    bool is_begun;
    bool has_run;

    processor->calls->tables[1] = table != NULL ? &table[0].low : NULL;
    processor->calls->table_limits[1] = table != NULL ? TABLE_LIMIT : 0;
    cpui386_set_registers(cpu, &state);
    is_begun = load_segments(processor, table, is_real, regs, event);
    processor->has_loaded = false;
    if (!is_begun) {
        return EngineFaulted;
    }
    has_run = cpui386_exec(cpu, (int) instructions);
    give_registers(cpu, regs, &address);
    processor->has_loaded = processor->is_flat && table == NULL;
    processor->loaded = (Selectors) {regs->cs, regs->ss, regs->ds, regs->es, regs->fs, regs->gs};
    if (has_run) {
        return EngineRan;
    }
    event->vector = (uint32_t) cpui386_get_excno(cpu);
    event->error = has_error_code(event->vector) ? cpui386_get_excerr(cpu) : 0;
    event->address = event->vector == PAGE_FAULT ? address : 0;

    return EngineFaulted;
}

static void changed(EngineProcessor *processor, uint32_t linear, uint32_t size)
{
    cpui386_forget(processor->cpu, linear, size);
}

static void take_system(EngineProcessor *processor, CpuDescriptor *table, uint32_t count)
{
    processor->system = table;
    processor->is_flat = true;
    processor->has_loaded = false;
    processor->calls->tables[0] = &table[0].low;
    processor->calls->table_limits[0] = count * (uint32_t) sizeof(*table) - 1U;
}

static void x87_give(EngineProcessor *processor, EngineX87 *state_out)
{
    cpui386_get_fpu(processor->cpu, state_out->bytes);
}

static void x87_take(EngineProcessor *processor, const EngineX87 *state)
{
    cpui386_set_fpu(processor->cpu, state->bytes);
}

/*
 * He keeps the place of the instruction that he is at, and does all that it
 * does in memory before he changes a register or a flag.
 */
static void left(EngineProcessor *processor, GuestRegs *regs)
{
    uint32_t address;

    give_registers(processor->cpu, regs, &address);
}

const Engine tiny386_engine = {
    .name = "tiny386",
    .make = make,
    .end = end,
    .run = run,
    .changed = changed,
    .system = take_system,
    .x87_give = x87_give,
    .x87_take = x87_take,
    .left = left,
};
