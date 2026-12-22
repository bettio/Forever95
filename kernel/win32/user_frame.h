/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER_FRAME_H_
#define _USER_FRAME_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

/**
 * @brief Go on from the CONTEXT a program names, its segment registers included
 *
 * The gate frame becomes the CONTEXT, so the call returns to wherever the
 * CONTEXT says, with every register it holds (ADR-264). CS and SS are given
 * ring 3, and the flags only those a program may set; whatever else the
 * CONTEXT names that no program may run with is settled by
 * user_frame_returnable() on the way out, as for any frame.
 *
 * @param frame The frame of the call that asked
 * @param context_address Where the CONTEXT is in the program's memory
 */
void user_frame_continue(TrapFrame *frame, uint32_t context_address);

/** The fault a return to ring 3 would raise on its code or stack selector */
typedef struct
{
    uint32_t vector;
    uint32_t error_code;
} UserFrameFault;

/**
 * @brief Make a frame going back to ring 3 one the processor can return with,
 *        if only its data segment registers stand in the way
 *
 * The return loads every segment register of the frame in ring 0, so one the
 * processor refuses would fault in the kernel and stop the machine. A data
 * segment register no program may hold becomes null, as its next use then
 * faults in the program. Needs no kernel lock, but interrupts off: it reads
 * the process's LDT, which changes only in steps with interrupts off, and
 * the decision holds only until something can change it (ADR-353).
 *
 * @param frame The frame about to be returned with
 * @param fault_out Where the fault a refused code or stack selector would raise goes, or
 *                  NULL for a caller with no use for it (thread_enter_user, on whose stack
 *                  calls into the program nest)
 * @return false when the code or stack selector cannot be returned to
 */
bool user_frame_returnable(TrapFrame *frame, UserFrameFault *fault_out);

/**
 * @brief End a frame that cannot be returned to as the fault the return would raise
 *
 * The kernel lock's work: the fault goes through the program's frames as any
 * fault does (ADR-264).
 *
 * @param frame The frame user_frame_returnable() refused
 * @param fault The fault it gave
 */
void user_frame_refuse(TrapFrame *frame, const UserFrameFault *fault);

#ifdef __cplusplus
}
#endif

#endif /* _USER_FRAME_H_ */
