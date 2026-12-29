/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Win16 host with an engine in the processor's place, for tests (ADR-958),
 * as on_engine.c is it for the DOS host: W16HOST.EXE's own object files, linked
 * a second time, with pm16_start() from here (--wrap, which wants this name).
 * What the first host asks of the kernel for its program, a descriptor table
 * and a stack for its faults, is asked of nobody: the engine reads the VM's own
 * table, and a fault is an answer.
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "emulated.h"
#include "engine.h"
#include "plain.h"
#include "segments.h"
#include "win32.h"

bool __wrap_pm16_start(Vm *vm, CpuSegments *segments);

static uint32_t milliseconds(void)
{
    return GetTickCount();
}

bool __wrap_pm16_start(Vm *vm, CpuSegments *segments)
{
    static Emulated task;
    /* The guest's places are this program's own addresses, of 32 bits. */
    const EngineHost host = {NULL, plain_page, NULL};
    CpuEntries back;

    plain_start_blocks(vm);
    vm->interrupts = true;
    /* A task and no DOS program: emulated_start() goes by the mode. */
    cpu_segments_start(vm, segments);

    return emulated_start(vm, &task, &tiny386_engine, &host, milliseconds) &&
           cpu_entries_make(vm, CPU_ENTRY_RETURN, 1, &back);
}
