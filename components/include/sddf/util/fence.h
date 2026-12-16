/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the names below are sDDF's (THREAD_MEMORY_RELEASE, ...),
 * so that sDDF's code builds against them unchanged.
 */

#ifndef _SDDF_UTIL_FENCE_H_
#define _SDDF_UTIL_FENCE_H_

/*
 * sDDF's fences (ADR-383). Components share one 80386 with the kernel, and a
 * CPU's own stores and loads keep their order on x86, so keeping the
 * compiler from moving memory accesses across them is all a fence has to
 * do; it also never emits an instruction a 386 lacks.
 */

#define THREAD_MEMORY_FENCE() __asm__ __volatile__("" : : : "memory")
#define THREAD_MEMORY_RELEASE() __asm__ __volatile__("" : : : "memory")
#define THREAD_MEMORY_ACQUIRE() __asm__ __volatile__("" : : : "memory")

#endif /* _SDDF_UTIL_FENCE_H_ */
