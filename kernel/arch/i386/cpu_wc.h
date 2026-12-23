/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CPU_WC_H_
#define _CPU_WC_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* What CPUID says the CPU is and has, all zero where there is no CPUID or no leaf 1. */
typedef struct
{
    char vendor[12];
    uint32_t signature;
    /* Leaf 1's EDX, then its ECX. */
    uint32_t features;
    uint32_t more_features;
} CpuIdentity;

void cpu_wc_identify(CpuIdentity *out);

/* The rest only on a CPU whose features say that it has what is asked for (ADR-785). */

uint64_t cpu_wc_msr_read(uint32_t msr);

/*
 * Makes write combining what the second entry of the page attribute table
 * says, the one VmPageWriteCombined picks. Before any page is mapped with it.
 */
void cpu_wc_page_type_set(void);

/* Writes a variable range register that is free, its base with the type, its mask with the valid
 * bit. */
void cpu_wc_range_set(uint32_t index, uint64_t base, uint64_t mask);

#ifdef __cplusplus
}
#endif

#endif /* _CPU_WC_H_ */
