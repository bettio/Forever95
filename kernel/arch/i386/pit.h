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

/* The PIT's channel 0 is wired to IRQ 0 on every PC. */
#define PIT_IRQ_LINE 0U

/*
 * The scheduler's tick (protected-runtime spec section 11.4). Nothing depends
 * on the exact rate, which Windows 95's quantum is not measured against.
 */
#define PIT_TICK_HZ 100U

/**
 * @brief Make channel 0 raise IRQ 0 PIT_TICK_HZ times a second
 *
 * The line itself stays masked until the PIC is told otherwise.
 */
void pit_init(void);

#ifdef __cplusplus
}
#endif

#endif /* _PIT_H_ */
