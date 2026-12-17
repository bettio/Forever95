/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CPU_VME_H_
#define _CPU_VME_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

/* What cpu_vme_off found; cpu_vme.S returns the same numbers. */
typedef enum
{
    CpuVmeUnchecked = 0,
    CpuVmeAbsent = 1,
    CpuVmeWasOff = 2,
    CpuVmeTurnedOff = 3
} cpu_vme_t;

/* Whether the CPU has CPUID and reports VME in leaf 1. */
bool cpu_vme_reported(void);

/*
 * Clears CR4.VME and PVI where the CPU has them (ADR-400), so that INT n,
 * CLI and STI in virtual-8086 mode reach the monitor whoever started us.
 */
cpu_vme_t cpu_vme_off(void);

#ifdef __cplusplus
}
#endif

#endif
