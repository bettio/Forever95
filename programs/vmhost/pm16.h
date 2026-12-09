/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The VM host's native protected-mode backend (ADR-276): 16-bit code runs on
 * the processor itself, on the process's LDT, which the kernel keeps (0xF026,
 * 0xF027). Guest code calls the host through entry stubs that jump to one
 * 32-bit relay; the host calls guest code in levels, each with an SEH frame
 * that takes the faults guest code raises (ADR-265), delivered on the flat
 * stack the thread block's field names (ADR-268). i386 only: an emulator
 * would be another backend behind the same interface.
 */
#ifndef _VMHOST_PM16_H_
#define _VMHOST_PM16_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Make @p vm a protected-mode VM run by the processor, over
 * @p segments (zeroed, as a static is); false where the kernel keeps no LDT
 * or names no flat stack field.
 */
bool pm16_start(Vm *vm, CpuSegments *segments);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PM16_H_ */
