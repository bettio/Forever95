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

#include <stdint.h>

#include "trap_frame.h"

/**
 * @brief Go on from the CONTEXT a program names, its segment registers included
 *
 * The gate frame becomes the CONTEXT, so the call returns to wherever the
 * CONTEXT says, with every register it holds (ADR-264). CS and SS are given
 * ring 3, and the flags only those a program may set; whatever else the
 * CONTEXT names that no program may run with is settled by
 * user_frame_check() on the way out, as for any frame.
 *
 * @param frame The frame of the call that asked
 * @param context_address Where the CONTEXT is in the program's memory
 */
void user_frame_continue(TrapFrame *frame, uint32_t context_address);

/**
 * @brief Make a frame going back to ring 3 one the processor can return with
 *
 * The return loads every segment register of the frame in ring 0, so one the
 * processor refuses would fault in the kernel and stop the machine. A data
 * segment register no program may hold becomes null, as its next use then
 * faults in the program; a code or stack selector that cannot be returned
 * to ends the program as the fault it is.
 *
 * @param frame The frame about to be returned with
 */
void user_frame_check(TrapFrame *frame);

#ifdef __cplusplus
}
#endif

#endif /* _USER_FRAME_H_ */
