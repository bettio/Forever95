/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_RANDOM_H_
#define _FOREVER95_RANDOM_H_

/*
 * Random bytes, ours beside Microkit's interface (ADR-694): the kernel makes
 * them from the moments the machine's interrupts come.
 */

#include <stdint.h>

void forever95_random(void *into, uint32_t size);

#endif /* _FOREVER95_RANDOM_H_ */
