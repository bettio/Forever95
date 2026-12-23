/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A protected-mode VM's descriptor table (ADR-276). The CPU interface owns
 * it: it hands out selectors, holds each descriptor to the kernel's own rule
 * for a program's LDT (ldt_check.c) before the backend takes it, and keeps a
 * copy bit for bit, which is what translates a selector for the layers above.
 * The descriptors it makes carry the accessed bit, so the processor never
 * makes the backend's table drift from the copy, and LAR answers as Windows
 * 95's does (FBh code, F3h data: W1).
 */
#ifndef _VMHOST_SEGMENTS_H_
#define _VMHOST_SEGMENTS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The most descriptors one set takes: the backend's request buffer. */
#define CPU_SEGMENTS_SET_MAX 256U

/**
 * @brief Make @p vm a protected-mode VM over @p segments, which must be
 * zeroed (a static is): every selector free and empty.
 */
void cpu_segments_start(Vm *vm, CpuSegments *segments);

/**
 * @brief Take @p count consecutive selectors, the lowest that are free from
 * index 1, as Windows' tiles of a huge block are 8 apart; false when no run is.
 */
bool cpu_selectors_alloc(Vm *vm, uint32_t count, uint16_t *first_out);

/**
 * @brief Take the @p count selectors from @p first, for one who asks for them
 * by name; false when one is taken or past the table, and none is taken then.
 */
bool cpu_selectors_take(Vm *vm, uint16_t first, uint32_t count);

/** @brief Whether @p selector is one of the table's and was given out. */
bool cpu_selector_taken(const Vm *vm, uint16_t selector);

/** @brief Clear @p count selectors from @p first and give them back. */
void cpu_selectors_free(Vm *vm, uint16_t first, uint32_t count);

/**
 * @brief A present, privilege 3 descriptor of @p kind for @p base to
 * @p base + @p limit, page-granular past 1 MiB.
 */
CpuDescriptor cpu_descriptor(uint32_t base, uint32_t limit, cpu_segment_t kind);

/**
 * @brief Set @p count taken selectors from @p first: all of them or none,
 * each allowed by the kernel's rule, at most CPU_SEGMENTS_SET_MAX.
 */
bool cpu_segments_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors);

/** @brief Clear @p count selectors from @p first; they stay taken. */
void cpu_segments_clear(Vm *vm, uint16_t first, uint32_t count);

/** @brief The descriptor @p selector names now; false for one past the table or without TI. */
bool cpu_segment_get(const Vm *vm, uint16_t selector, CpuDescriptor *out);

/* The flags guest code may set: the arithmetic ones and DF; never TF, IOPL or AC. */
#define CPU_RESUME_FLAGS 0x0CD5U

/**
 * @brief Whether guest code can go on from @p regs: CS loadable code with IP
 * inside it, SS 16-bit writable data with room below SP for the backend's
 * resume, and a DS, ES, FS or GS that is no longer loadable made null, as the
 * kernel nulls one at a return to ring 3 (ADR-267) and Windows' KERNEL a
 * freed selector. The flags are kept to CPU_RESUME_FLAGS.
 */
bool cpu_resume_check(const Vm *vm, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_SEGMENTS_H_ */
