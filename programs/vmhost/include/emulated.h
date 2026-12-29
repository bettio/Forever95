/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_EMULATED_H_
#define _VMHOST_EMULATED_H_

/*
 * The third way to run guest code, beside the kernel's V86 monitor and the
 * LDT: an engine (engine.h), with no help from the machine it is on (ADR-953).
 * It takes the place of the running alone. The guest's memory stays with the
 * backend that the VM has already, whose functions it goes on using.
 * Pure: no Windows call, no C runtime.
 */

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One VM's. Its fields are emulated.c's own. */
typedef struct
{
    /* The VM's backend, by which this is found from the VM. */
    CpuBackend backend;
    /* The one that keeps the memory. */
    const CpuBackend *below;
    const Engine *engine;
    EngineProcessor *processor;
    EngineHost host;
    uint32_t (*clock)(void);
    Vm *vm;
    /* A bit for each selector that names a block of entry stubs. */
    uint32_t entry_blocks[CPU_SELECTORS / 32U];
} Emulated;

/**
 * @brief Have @p engine run @p vm's guest from now on
 *
 * The VM is as its host has made it ready, a Windows host's in protected mode.
 *
 * @param own Kept as long as the VM is
 * @param host Where the guest's memory is. What the VM has closed (Vm.closed)
 *             is no memory to the guest, whatever this says
 * @param clock The clock that Vm.until is a time on, in milliseconds
 * @return false, and the VM as it was, when there is no memory for a processor
 */
bool emulated_start(Vm *vm, Emulated *own, const Engine *engine, const EngineHost *host,
                    uint32_t (*clock)(void));

/** @brief Give @p vm back to the backend it had. */
void emulated_end(Vm *vm);

/**
 * @brief Say that @p size bytes of guest memory from @p linear are elsewhere
 * now, or closed, or open again
 *
 * What the VM commits, shrinks and releases is known without it.
 */
void emulated_changed(Vm *vm, uint32_t linear, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_EMULATED_H_ */
