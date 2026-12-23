/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_MEMORY_H_
#define _FOREVER95_MEMORY_H_

/*
 * Memory as a component needs it, ours beside Microkit's interface
 * (ADR-694): a Microkit component has the regions its description gives it
 * and no others, decided when the system is built.
 */

#include <stdint.h>

/* The memory the machine has, in bytes, for a component to bound itself by. */
uint32_t forever95_memory_of_machine(void);

/*
 * At least size bytes, zeroed, in whole pages and on a 64 KiB boundary; NULL
 * when the machine has not so much left. A caller takes large pieces and
 * divides them itself: each is a mapping of its own.
 */
void *forever95_memory_take(uint32_t size);

/* A piece forever95_memory_take gave, back whole; any other address ends the component. */
void forever95_memory_give(void *memory);

#endif /* _FOREVER95_MEMORY_H_ */
