/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TSS_H_
#define _TSS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Install the one task-state segment and load the task register
 *
 * PRABI-1 section 5: one TSS for the CPU, used only for the ring 0 stack an
 * entry from ring 3 switches to. Its I/O permission map lies beyond its
 * limit, so a program running with IOPL 0 is refused every port.
 */
void tss_init(void);

/**
 * @brief Name the stack the next entry from ring 3 lands on
 *
 * @param top Initial ESP: the top of the current thread's kernel stack
 */
void tss_set_kernel_stack(uint32_t top);

/**
 * @brief The stack the next entry from ring 3 lands on
 */
uint32_t tss_kernel_stack(void);

#ifdef __cplusplus
}
#endif

#endif /* _TSS_H_ */
