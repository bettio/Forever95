/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_V86_H_
#define _VMHOST_V86_H_

/*
 * The CPU interface's native backend on an x86 kernel: real-mode code run
 * in virtual-8086 mode by the kernel's monitor (ADR-270), in the process's
 * own low megabyte (ADR-271), through the private calls 0xF02A and 0xF02B;
 * a DPMI client's protected-mode code on the process's descriptor table,
 * through 0xF033 (ADR-337). Memory past the megabyte is the process's own, a
 * reservation a block (ADR-335).
 */

#include <stdbool.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Make @p vm run in this process's low megabyte, which it asks for
 *
 * @return Whether the kernel gave it
 */
bool v86_start(Vm *vm);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_V86_H_ */
