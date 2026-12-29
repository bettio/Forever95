/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_REAL_H_
#define _VMHOST_REAL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "cpu.h"

/**
 * @brief What ended a run of real-mode guest code in virtual-8086 mode, as
 * the layers above know it (ADR-952)
 *
 * It is for an engine, which hands every fault over as a processor raises it.
 * On a PC the kernel's monitor has done the same before the host hears of it.
 * The guest's interrupt flag is @p regs' own, which the backend keeps from the
 * engine's.
 *
 * @param event The fault, or the stop's reason; the step's own event on return
 * @param window Whether the step is to stop once the guest turns its interrupts on
 * @param step CpuStepFault or CpuStepStopped; what it was on return
 * @return false when the guest just goes on from @p regs: what stopped it was
 *         the host's to do, and is done
 */
bool real_ended(Vm *vm, GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_REAL_H_ */
