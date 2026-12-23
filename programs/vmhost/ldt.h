/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The host process's own descriptor table, which the kernel keeps for it
 * (ADR-265, ADR-333): what the native backends that run protected-mode guest
 * code give the CPU interface as segments_set and segments_clear.
 */

#ifndef _VMHOST_LDT_H_
#define _VMHOST_LDT_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief @p count descriptors from selector @p first, at most CPU_SEGMENTS_SET_MAX: all or none */
bool ldt_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors);

/** @brief @p count descriptors from selector @p first emptied */
void ldt_clear(Vm *vm, uint16_t first, uint32_t count);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_LDT_H_ */
