/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SEH_FAULT_H_
#define _SEH_FAULT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

/**
 * @brief Hand a fault taken in ring 3 to the program's own frames
 *
 * The fault becomes an EXCEPTION_RECORD and a CONTEXT below the stack it was
 * taken on, as Windows 95 builds them, or below the flat stack the thread
 * block names when that stack is not flat, and the frame goes on in
 * KERNEL32's code that offers them to the chain (ADR-265, ADR-268).
 *
 * @param frame The frame of the fault, sent on when the fault is delivered
 * @param code The exception's code
 * @param cr2 The address a page fault names
 * @param record_address Where the record went in the program's memory
 * @return Whether the fault was delivered: false for a stack that cannot
 *         take the record, or for one that is not flat when the thread block
 *         names no flat stack (ADR-268)
 */
bool seh_fault_deliver(TrapFrame *frame, uint32_t code, uint32_t cr2, uint32_t *record_address);

#ifdef __cplusplus
}
#endif

#endif /* _SEH_FAULT_H_ */
