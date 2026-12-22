/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_BLOCK_H_
#define _VM86_BLOCK_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * What the monitor's two runs share, real mode's (ADR-270) and protected
 * mode's (ADR-334): the host's block, and the run a thread is in.
 */

#include <stdbool.h>
#include <stdint.h>

#include "low.h"
#include "run.h"

/* The host's block: GuestRegs, then what ended the run. */
typedef struct
{
    uint32_t eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    uint16_t cs, ss, ds, es, fs, gs;
    uint32_t vector;
    uint32_t error;
    uint32_t address;
} Vm86Block;

_Static_assert(sizeof(Vm86Block) == 64, "the host's block is 64 bytes");

struct Vm86Run
{
    uint32_t block_address;
    /* The deadline of a timed run, on GetTickCount's clock. */
    bool timed;
    uint32_t until;

    /*
     * A protected-mode run, and how deep in calls into the program its code
     * runs: what is deeper, or not in it at all, is none of the run's.
     */
    bool protected_mode;
    uint32_t depth;

    /* The rest is real mode's: the guest's low megabyte, and its interrupt flag, the real one
     * staying on. */
    const Vm86Low *low;
    bool interrupts;
    /* The guest's NT: in the real flags it would make the kernel's own IRET a task return. */
    bool nested;
    /* Whether the host asked to hear the guest turn its interrupts on (VM86_EFLAGS_WINDOW). */
    bool window;
    /* An STI turned them on: the run ends after one more instruction, the real TF set for it. */
    bool shadow;
};

/** @brief Whether a timed run's deadline has come, the tick count read as GetTickCount reads it */
bool vm86_deadline_passed(const Vm86Run *run);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_BLOCK_H_ */
