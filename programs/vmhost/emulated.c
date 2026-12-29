/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "emulated.h"

#include <stddef.h>

#include "real.h"

#define OFFSET_MASK 0xFFFFU
#define FLAG_FIXED 0x0002U
#define FLAG_NESTED 0x4000U
/* What real-mode code has of the flags: the arithmetic ones, DF, IF and NT; TF is the host's. */
#define FLAGS_REAL (0x0CD5U | CPU_FLAG_TRAP | CPU_FLAG_INTERRUPT | FLAG_NESTED)
/* How many instructions run between two looks at the clock: well under a millisecond's. */
#define SLICE 10000U
#define EVERYWHERE 0xFFFFFFFFU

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
static cpu_step_t go(Vm *vm, const CpuDescriptor *table, GuestRegs *regs, CpuEvent *event)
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

static cpu_step_t run_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    return vm->mode == CpuModeReal ? real_step(vm, regs, event) : CpuStepNotRun;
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
    const EngineHost pages = {host->base, page, own};

    own->backend = *vm->backend;
    own->backend.step = run_step;
    own->backend.memory_commit = own->backend.memory_commit != NULL ? memory_commit : NULL;
    own->backend.memory_release = own->backend.memory_release != NULL ? memory_release : NULL;
    own->backend.memory_shrink = own->backend.memory_shrink != NULL ? memory_shrink : NULL;
    own->below = vm->backend;
    own->engine = engine;
    own->host = *host;
    own->clock = clock;
    own->vm = vm;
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
