/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_PROTECTED_H_
#define _VMHOST_PROTECTED_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

/**
 * @brief Called before each run of protected-mode guest code
 *
 * @param regs What the run starts from: with the trap flag set where it is to
 *        be one instruction alone
 */
void protected_begins(Vm *vm, GuestRegs *regs);

/**
 * @brief What ended a run of protected-mode guest code, as the layers above
 * know it (ADR-336)
 *
 * The backend hands every fault over as the processor raised it. The guest's
 * interrupt flag is @p regs' own, which the backend keeps from the processor's.
 *
 * @param event The fault, or the stop's reason; the step's own event on return
 * @param window Whether CPU_FLAG_WINDOW was asked of the step
 * @param step CpuStepFault or CpuStepStopped; what it was on return
 * @return false when the guest just goes on from @p regs: what stopped it was
 *         the host's to do, and is done
 */
bool protected_ended(Vm *vm, GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PROTECTED_H_ */
