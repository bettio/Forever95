/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _REAL_MODE_H_
#define _REAL_MODE_H_

#include <stdint.h>

#include "forever95/bios_run.h"

/*
 * Where calls run in the BIOS's megabyte: a stub and the stack under it, and
 * a scratch area for the blocks a BIOS fills, in conventional memory that
 * nothing else uses once the machine is ours. A machine DOS handed over has
 * its own data there, and would have to name another place.
 */
#define REAL_MODE_STUB 0x7C00U
#define REAL_MODE_SCRATCH 0x8000U
#define REAL_MODE_SCRATCH_SIZE 0x1000U

typedef enum
{
    RealModeDone,
    /* The component has no megabyte, or the run was refused. */
    RealModeNotRun,
    /* A port the component's map refuses: BiosRun.address. */
    RealModePort,
    /* An exception: BiosRun.vector. */
    RealModeFault,
    RealModeTimeOut,
    /* A HLT that was not the stub's. */
    RealModeHalted,
    /* An interrupt whose vector leads into upper memory: RealModeTrace.refused. */
    RealModeUpperMemory,
    /* More events than any call makes. */
    RealModeTooLong
} real_mode_result_t;

/* What a call reflected, for a caller who wants to say so. */
typedef struct
{
    uint32_t interrupts[256];
    uint32_t refused;
} RealModeTrace;

/**
 * @brief Copy bytes out of the BIOS's megabyte, at a linear address
 */
void real_mode_read(uint32_t linear, void *out, uint32_t count);

/**
 * @brief Copy bytes into the BIOS's megabyte, at a linear address
 */
void real_mode_write(uint32_t linear, const void *in, uint32_t count);

/**
 * @brief Call a real-mode interrupt as real-mode code would, with the registers in run
 *
 * Every INT n the code makes on the way is reflected through the real
 * interrupt table; one whose vector leads into the upper memory blocks, where
 * a DOS memory manager put resident programs that are gone once the machine
 * is ours, is not followed (ADR-401). An IN or OUT through DX at QEMU's debug
 * console (402h), where SeaBIOS's video BIOS logs, is done as nothing
 * answered it; any other port the component's map refuses ends the call.
 *
 * @param run The registers going in, ds and es among them; what came back, coming out
 * @param milliseconds How long each run may take
 * @param trace Receives what was reflected, or NULL
 */
real_mode_result_t real_mode_interrupt(uint8_t vector, BiosRun *run, uint32_t milliseconds,
                                       RealModeTrace *trace);

/**
 * @brief Run a few bytes of real-mode code at the stub's place until they end
 *
 * @return The BIOS_EVENT_ that ended them, run holding the registers
 */
uint32_t real_mode_run_code(const uint8_t *code, uint32_t size, BiosRun *run,
                            uint32_t milliseconds);

#endif /* _REAL_MODE_H_ */
