/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _IDT_H_
#define _IDT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

/** Vectors the CPU reserves for exceptions. */
#define IDT_CPU_EXCEPTION_VECTORS 32

/** Breakpoint vector, raised by int3. */
#define IDT_VECTOR_BREAKPOINT 3

/**
 * @brief Install handlers for the CPU exception vectors
 */
void idt_init(void);

/**
 * @brief Check that the CPU is using the descriptor table this kernel built
 */
bool idt_is_installed(void);

/**
 * @brief Arrange for the next occurrence of one vector to be treated as a test
 *
 * The exception is reported as a passing check and execution resumes, instead
 * of being reported as a fault and terminating. Only traps whose handler can
 * safely return, such as a breakpoint, may be expected this way.
 *
 * @param vector Vector to expect once
 */
void idt_expect_exception(uint32_t vector);

/**
 * @brief The trap frame the last expected exception arrived with
 *
 * @param frame_out Receives a copy of the frame
 * @return false if the expected exception has not happened
 */
bool idt_expected_frame(TrapFrame *frame_out);

#ifdef __cplusplus
}
#endif

#endif /* _IDT_H_ */
