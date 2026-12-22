/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_PROTECTED_H_
#define _VM86_PROTECTED_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

/**
 * @brief Serve SYSCALL_PROTECTED_RUN: a VM host's protected-mode code, through its
 *        process's own descriptor table, until it faults or its deadline comes (ADR-334)
 *
 * @param block_address The host's 64-byte block: the guest's registers, then what ended the run
 * @param until The deadline on GetTickCount's clock
 * @return VM86_EVENT_FAULT, VM86_EVENT_STOPPED, or VM86_EVENT_NOT_RUN when there was no run
 */
uint32_t vm86_protected_serve(uint32_t block_address, uint32_t until);

/** @brief Whether the running thread is in the code of such a run, not in what a call of the
 * kernel's runs */
bool vm86_protected_running(void);

/** @brief End the running thread's run as the fault @p frame holds */
__attribute__((noreturn)) void vm86_protected_fault(const TrapFrame *frame, uint32_t cr2);

/**
 * @brief Whether the running thread is in such a run whose deadline has come
 *
 * Needs no kernel lock, but interrupts off, as user_frame_returnable().
 */
bool vm86_protected_due(void);

/** @brief End the running thread's run at its deadline, @p frame at the next instruction */
__attribute__((noreturn)) void vm86_protected_stop(const TrapFrame *frame);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_PROTECTED_H_ */
