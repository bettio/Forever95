/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DOS host with an engine in the processor's place, for tests (ADR-955).
 * It is DOSHOST.EXE's own object files, linked a second time: the linker gives
 * whoever asks there for v86_start() the one here (--wrap, which wants these
 * names). So the program that a PC runs has nothing in it for the engine's
 * sake, not a byte.
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "emulated.h"
#include "engine.h"
#include "plain.h"
#include "win32.h"

bool __wrap_v86_start(Vm *vm);

static Emulated emulated;

static uint32_t clock_now(void)
{
    return GetTickCount();
}

bool __wrap_v86_start(Vm *vm)
{
    /* The guest's places are this program's own addresses, of 32 bits. */
    const EngineHost host = {NULL, plain_page, NULL};

    return plain_start(vm) && emulated_start(vm, &emulated, &tiny386_engine, &host, clock_now);
}
