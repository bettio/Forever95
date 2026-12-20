/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PIT_H_
#define _PIT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* The PIT's channel 0 is wired to IRQ 0 on every PC. */
#define PIT_IRQ_LINE 0U

/*
 * The scheduler's tick (protected-runtime spec section 11.4). Nothing depends
 * on the exact rate, which Windows 95's quantum is not measured against.
 */
#define PIT_TICK_HZ 100U

/* The most a stress run may speed the timer up by, the divisor kept well above 1. */
#define PIT_STRESS_MAX 100U

/**
 * @brief Make channel 0 raise IRQ 0 PIT_TICK_HZ times a second
 *
 * The line itself stays masked until the PIC is told otherwise.
 */
void pit_init(void);

/**
 * @brief Make channel 0 raise IRQ 0 a whole number of times faster
 *
 * For stress runs (ADR-354): the scheduler goes on counting time at
 * PIT_TICK_HZ, one tick every @p factor interrupts.
 *
 * @param factor 1 for PIT_TICK_HZ, at most PIT_STRESS_MAX
 */
void pit_set_rate(uint32_t factor);

/**
 * @brief How far channel 0 has counted since its last reload
 *
 * Latched and read with interrupts off by the caller, so that the PIC's
 * request bit can tell a reload not yet counted (scheduler_milliseconds).
 *
 * @param divisor where the divisor it counts down from goes
 * @return counts since the reload, 0 to the divisor less one
 */
uint32_t pit_elapsed(uint32_t *divisor);

/** @brief The divisor channel 0 counts down from, read from no port */
uint32_t pit_divisor(void);

/**
 * @brief How many times pit_elapsed has read channel 0
 *
 * Each read takes ports a virtual machine's monitor answers (ADR-416); a
 * test holds that a measured timestamp counter took the reads over.
 */
uint32_t pit_reads(void);

#ifdef __cplusplus
}
#endif

#endif /* _PIT_H_ */
