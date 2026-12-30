/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "emulated.h"

#include <stddef.h>

#include "decode16.h"
#include "protected.h"
#include "real.h"
#include "segments.h"

#define OFFSET_MASK 0xFFFFU
#define FLAG_FIXED 0x0002U
#define FLAG_NESTED 0x4000U
/* What real-mode code has of the flags: the arithmetic ones, DF, IF and NT; TF is the host's. */
#define FLAGS_REAL (0x0CD5U | CPU_FLAG_TRAP | CPU_FLAG_INTERRUPT | FLAG_NESTED)
/* A DPMI client's: AC and ID too, and its host sees nothing else of them, as from the kernel. */
#define FLAGS_CLIENT (FLAGS_REAL | 0x00240000U)
/* How many instructions run between two looks at the clock: well under a millisecond's. */
#define SLICE 10000U
#define EVERYWHERE 0xFFFFFFFFU

#define GENERAL_PROTECTION 13U
#define HALT 0xF4U
/*
 * A block of entry stubs, laid out as the native backend's, so that an entry
 * has the same address under both: a HLT, which stops a guest that calls it,
 * and the entry's index behind it.
 */
#define ENTRY_HEAD 8U
#define ENTRY_STRIDE 6U
#define ENTRY_INDEX 1U

static Emulated *emulated_of(const Vm *vm)
{
    return (Emulated *) (uintptr_t) vm->backend;
}

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    const Emulated *own = context;
    const CpuClosed *closed = own->vm->closed;

    if (closed != NULL && linear - closed->linear < closed->size) {
        return EnginePageNone;
    }

    return own->host.page(own->host.context, linear, place_out);
}

static bool deadline_passed(const Vm *vm)
{
    return vm->timed && (int32_t) (emulated_of(vm)->clock() - vm->until) >= 0;
}

/*
 * The guest runs until an instruction faults or its deadline comes; while an
 * STI's shadow is pending the instruction after it runs first. The interrupt
 * flag in @p regs is the guest's, whatever the engine makes of its own.
 */
static cpu_step_t go(Vm *vm, CpuDescriptor *table, GuestRegs *regs, CpuEvent *event)
{
    const Emulated *own = emulated_of(vm);
    uint32_t interrupts = regs->eflags & CPU_FLAG_INTERRUPT;
    engine_end_t end;

    do {
        if (!vm->shadow && deadline_passed(vm)) {
            *event = (CpuEvent) {CPU_STOPPED_DEADLINE, 0, 0};
            return CpuStepStopped;
        }
        end = own->engine->run(own->processor, table, regs, SLICE, event);
        regs->eflags = (regs->eflags & ~(uint32_t) CPU_FLAG_INTERRUPT) | interrupts;
    } while (end == EngineRan);

    return CpuStepFault;
}

static cpu_step_t real_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    bool window = vm->timed && (regs->eflags & CPU_FLAG_WINDOW) != 0;
    cpu_step_t step;

    regs->eip &= OFFSET_MASK;
    regs->esp &= OFFSET_MASK;
    regs->eflags = (regs->eflags & FLAGS_REAL) | FLAG_FIXED;
    do {
        step = go(vm, NULL, regs, event);
    } while (!real_ended(vm, regs, event, window, &step));
    regs->eflags &= ~(uint32_t) CPU_FLAG_TRAP;

    return step;
}

/* A DPMI client's code; what its host does for it, and the window, are protected.c's. */
static cpu_step_t client_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    bool window = (regs->eflags & CPU_FLAG_WINDOW) != 0;
    cpu_step_t step;

    regs->eflags &= FLAGS_CLIENT;
    do {
        protected_begins(vm, regs);
        step = go(vm, vm->segments->entries, regs, event);
        regs->eflags &= FLAGS_CLIENT;
    } while (!protected_ended(vm, regs, event, window, &step));

    return step;
}

static cpu_step_t run_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    return vm->mode == CpuModeReal ? real_step(vm, regs, event) : client_step(vm, regs, event);
}

static bool is_entry_block(const Emulated *own, uint16_t selector)
{
    uint32_t index = CPU_SELECTOR_INDEX(selector);

    return ((own->entry_blocks[index / 32U] >> (index % 32U)) & 1U) != 0;
}

/* The entry whose stub the guest has come to, by a call. */
static bool entry_called(Vm *vm, const GuestRegs *regs, uint16_t *index_out)
{
    return is_entry_block(emulated_of(vm), regs->cs) && regs->eip >= ENTRY_HEAD &&
           (regs->eip - ENTRY_HEAD) % ENTRY_STRIDE == 0 &&
           cpu_read16(vm, regs->cs, regs->eip + ENTRY_INDEX, index_out);
}

/*
 * What ended a run of a Windows program's code: an entry it called, or what
 * ends a DPMI client's, but for what a DPMI host passes over. To touch a
 * control register is a fault of a Windows program's.
 */
static bool task_ended(Vm *vm, GuestRegs *regs, CpuEvent *event, cpu_step_t *step)
{
    Decode16Instruction instruction;
    uint16_t index;

    if (event->vector != GENERAL_PROTECTION) {
        return true;
    }
    if (entry_called(vm, regs, &index)) {
        *step = index == CPU_ENTRY_RETURN ? CpuStepReturned : CpuStepEntry;
        event->vector = index;
        regs->cs = 0;
        regs->eip = 0;
        vm->stack_ss = regs->ss;
        vm->stack_esp = regs->esp;
        return true;
    }
    if (decode_at(vm, regs, &instruction) && instruction.kind == Decode16Control) {
        return true;
    }

    return protected_ended(vm, regs, event, false, step);
}

/*
 * A level of a Windows program's code, as the native backend runs one
 * (pm16.c): until a far call into it comes back, a callout stops it, or one
 * leaves the guest where it cannot go on. The interrupt flag is the VM's.
 */
static cpu_run_t run_task(Vm *vm, GuestRegs *regs)
{
    CpuEvent event;
    cpu_step_t step;

    do {
        regs->eflags =
            (regs->eflags & CPU_RESUME_FLAGS) | (vm->interrupts ? CPU_FLAG_INTERRUPT : 0U);
        do {
            step = go(vm, vm->segments->entries, regs, &event);
        } while (!task_ended(vm, regs, &event, &step));
        vm->interrupts = (regs->eflags & CPU_FLAG_INTERRUPT) != 0;
        if (step == CpuStepReturned) {
            return CpuRunReturned;
        }
    } while (cpu_serve(vm, step, &event, regs) == CpuGoOn && cpu_resume_check(vm, regs));

    return CpuRunStopped;
}

static bool entries_make(Vm *vm, uint16_t first_index, uint32_t count, CpuEntries *out)
{
    static const uint8_t head[ENTRY_HEAD] = {HALT, HALT, HALT, HALT, HALT, HALT, HALT, HALT};
    Emulated *own = emulated_of(vm);
    uint32_t size = ENTRY_HEAD + ENTRY_STRIDE * count;
    uint32_t base;
    uint16_t selector;

    if (count == 0 || count > (OFFSET_MASK - ENTRY_HEAD) / ENTRY_STRIDE ||
        !cpu_memory_take(vm, size, &base) || !cpu_selectors_alloc(vm, 1, &selector)) {
        return false;
    }

    const CpuDescriptor descriptor = cpu_descriptor(base, size - 1U, CpuSegmentCode16);
    bool done = cpu_segments_set(vm, selector, 1, &descriptor) &&
                own->below->write(vm, base, head, sizeof(head));

    for (uint32_t at = 0; done && at < count; at++) {
        uint32_t index = first_index + at;
        const uint8_t stub[ENTRY_STRIDE] = {
            HALT, (uint8_t) (index & 0xFFU), (uint8_t) (index >> 8), HALT, HALT, HALT};

        done = own->below->write(vm, base + ENTRY_HEAD + ENTRY_STRIDE * at, stub, sizeof(stub));
    }
    if (!done) {
        return false;
    }
    own->entry_blocks[CPU_SELECTOR_INDEX(selector) / 32U] |=
        1U << (CPU_SELECTOR_INDEX(selector) % 32U);
    *out = (CpuEntries) {.selector = selector,
                         .first_offset = ENTRY_HEAD,
                         .stride = ENTRY_STRIDE,
                         .first_index = first_index,
                         .count = count};

    return true;
}

static bool memory_commit(Vm *vm, uint32_t linear, uint32_t size)
{
    bool done = emulated_of(vm)->below->memory_commit(vm, linear, size);

    emulated_changed(vm, linear, size);

    return done;
}

/* How large the block was only the backend below knows. */
static void memory_release(Vm *vm, uint32_t linear)
{
    emulated_of(vm)->below->memory_release(vm, linear);
    emulated_changed(vm, 0, EVERYWHERE);
}

static void memory_shrink(Vm *vm, uint32_t linear, uint32_t size)
{
    emulated_of(vm)->below->memory_shrink(vm, linear, size);
    emulated_changed(vm, 0, EVERYWHERE);
}

bool emulated_start(Vm *vm, Emulated *own, const Engine *engine, const EngineHost *host,
                    uint32_t (*clock)(void))
{
    const EngineHost pages = {
        .base = host->base, .page = page, .context = own, .pages = host->pages};
    /* A Windows host's guest has no megabyte, and a level at a time runs of it. */
    bool is_task = vm->mode == CpuModeProtected && !vm->low;

    own->backend = *vm->backend;
    own->backend.step = run_step;
    own->backend.run = is_task ? run_task : NULL;
    own->backend.entries_make = is_task ? entries_make : NULL;
    own->backend.memory_commit = own->backend.memory_commit != NULL ? memory_commit : NULL;
    own->backend.memory_release = own->backend.memory_release != NULL ? memory_release : NULL;
    own->backend.memory_shrink = own->backend.memory_shrink != NULL ? memory_shrink : NULL;
    own->below = vm->backend;
    own->engine = engine;
    own->host = *host;
    own->clock = clock;
    own->vm = vm;
    for (uint32_t at = 0; at < sizeof(own->entry_blocks) / sizeof(own->entry_blocks[0]); at++) {
        own->entry_blocks[at] = 0;
    }
    own->processor = engine->make(&pages);
    if (own->processor == NULL) {
        return false;
    }
    vm->backend = &own->backend;

    return true;
}

void emulated_end(Vm *vm)
{
    Emulated *own = emulated_of(vm);

    own->engine->end(own->processor);
    vm->backend = own->below;
}

void emulated_changed(Vm *vm, uint32_t linear, uint32_t size)
{
    const Emulated *own = emulated_of(vm);

    own->engine->changed(own->processor, linear, size);
}
