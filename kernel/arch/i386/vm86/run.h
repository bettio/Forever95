/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_RUN_H_
#define _VM86_RUN_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

/** The run a thread is in, kept on the run call's own kernel stack. */
typedef struct Vm86Run Vm86Run;

/**
 * @brief Serve SYSCALL_VM86_RUN and SYSCALL_VM86_RUN_TIMED: real-mode code in
 *        virtual-8086 mode until it needs its host, or, timed, its deadline
 *
 * @param block_address The host's 64-byte block: the guest's registers, then what ended the run
 * @param timed Whether @p until bounds the run, and the block's EFLAGS may ask for the window
 * @param until The deadline on GetTickCount's clock
 * @return The event that ended it, VM86_EVENT_NOT_RUN when there was none
 */
uint32_t vm86_run_serve(uint32_t block_address, bool timed, uint32_t until);

/**
 * @brief Take a fault raised in virtual-8086 mode
 *
 * Returns once it has emulated what keeps the interrupt flag virtual; for
 * anything else the run's call returns instead, with the event.
 */
void vm86_fault(TrapFrame *frame, uint32_t cr2);

/**
 * @brief Take every return to virtual-8086 mode: a timed run past its deadline ends here
 */
void vm86_return(TrapFrame *frame);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_RUN_H_ */
