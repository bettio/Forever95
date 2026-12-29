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

struct EngineProcessor
{
    EngineHost host;
    CPUI386 *cpu;
    CPU_CB *calls;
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
    processor->calls->tables[0] = &system_table[0].low;
    processor->calls->table_limits[0] = sizeof(system_table) - 1U;
    processor->calls->table_limits[1] = TABLE_LIMIT;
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

/* The last offset of the segment that @p selector names, one of the guest's own table. */
static uint32_t segment_end(const CpuDescriptor *table, uint16_t selector)
{
    CpuDescriptor descriptor = table[CPU_SELECTOR_INDEX(selector)];
    uint32_t limit = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000U);

    return (descriptor.high & DESCRIPTOR_PAGES) != 0 ? (limit << 12) | 0xFFFU : limit;
}

/* Whether guest code can begin: CS first, then EIP inside it, then SS, as our kernel looks. */
static bool load_segments(CPUI386 *cpu, const CpuDescriptor *table, const GuestRegs *regs,
                          CpuEvent *event)
{
    if (table != NULL && (regs->cs & PRIVILEGE_3) != PRIVILEGE_3) {
        return refuse(event, GENERAL_PROTECTION, regs->cs & ~PRIVILEGE_3);
    }
    if (!cpui386_load_seg(cpu, IndexCs, regs->cs)) {
        return refuse(event, (uint32_t) cpui386_get_excno(cpu), cpui386_get_excerr(cpu));
    }
    if (table != NULL && regs->eip > segment_end(table, regs->cs)) {
        return refuse(event, GENERAL_PROTECTION, 0);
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
    CPUI386_State state = {
        .gpr = {regs->eax, regs->ecx, regs->edx, regs->ebx, regs->esp, regs->ebp, regs->esi,
                regs->edi},
        .ip = regs->eip,
        .flags = (regs->eflags & ~FLAGS_OF_THE_SYSTEM) | FLAG_FIXED | CPU_FLAG_INTERRUPT |
                 (table == NULL ? FLAG_VIRTUAL_8086 : 0),
    };
    uint32_t address;

    processor->calls->tables[1] = table != NULL ? &table[0].low : NULL;
    cpui386_set_registers(cpu, &state);
    if (!load_segments(cpu, table, regs, event)) {
        return EngineFaulted;
    }
    if (cpui386_exec(cpu, (int) instructions)) {
        give_registers(cpu, regs, &address);
        return EngineRan;
    }
    give_registers(cpu, regs, &address);
    event->vector = (uint32_t) cpui386_get_excno(cpu);
    event->error = has_error_code(event->vector) ? cpui386_get_excerr(cpu) : 0;
    event->address = event->vector == PAGE_FAULT ? address : 0;

    return EngineFaulted;
}

static void changed(EngineProcessor *processor, uint32_t linear, uint32_t size)
{
    cpui386_forget(processor->cpu, linear, size);
}

static void x87_give(EngineProcessor *processor, EngineX87 *state_out)
{
    cpui386_get_fpu(processor->cpu, state_out->bytes);
}

static void x87_take(EngineProcessor *processor, const EngineX87 *state)
{
    cpui386_set_fpu(processor->cpu, state->bytes);
}

const Engine tiny386_engine = {
    .name = "tiny386",
    .make = make,
    .end = end,
    .run = run,
    .changed = changed,
    .x87_give = x87_give,
    .x87_take = x87_take,
};
