/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CPU_SSE_H_
#define _CPU_SSE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

/* Whether the CPU has CPUID and reports SSE and FXSAVE in leaf 1 (ADR-661). */
bool cpu_sse_reported(void);

/* The rest only where cpu_sse_reported says so. */

/* Lets programs use the SSE registers: the system keeps them for each thread. */
void cpu_sse_enable(void);

/*
 * Saves the SSE registers, MXCSR and the x87's state in 512 bytes on a 16-byte
 * boundary, and reinitializes the x87, as FNSAVE does.
 */
void cpu_sse_save(void *state);

void cpu_sse_restore(const void *state);

#ifdef __cplusplus
}
#endif

#endif /* _CPU_SSE_H_ */
