/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CPU_TSC_H_
#define _CPU_TSC_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* Whether the CPU has CPUID and reports a timestamp counter in leaf 1. */
bool cpu_tsc_reported(void);

/* The timestamp counter; only where cpu_tsc_reported said there is one (ADR-416). */
uint64_t cpu_tsc_read(void);

#ifdef __cplusplus
}
#endif

#endif
