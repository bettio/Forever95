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

/*
 * The ports a component may be given (ADR-193): the first 0x400, one bit
 * each in a map that follows the task state, a bit set for a port refused.
 */
#define TSS_IO_PORTS 0x400U
#define TSS_IO_MAP_BYTES (TSS_IO_PORTS / 8U)

/**
 * @brief Let ring 3 reach the ports @p map clears, for the process @p owner,
 *        or no port at all when @p map is NULL
 *
 * The map is copied only when another owner's is wanted; a PID is never
 * given twice, so an owner's map is never confused with an earlier one.
 */
void tss_set_io_ports(uint32_t owner, const uint8_t *map);

#ifdef __cplusplus
}
#endif

#endif /* _TSS_H_ */
