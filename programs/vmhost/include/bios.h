/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's data area and its plain services under DOSHOST: INT 11h, 12h
 * and 15h. Portable C over the CPU interface; DOSHOST only.
 */

#ifndef _VMHOST_BIOS_H_
#define _VMHOST_BIOS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief The data area at 40:00, the ROM's configuration table and its last
 *        bytes, and the video ROM's signature, as D1BIOS read Windows 95's
 *
 * @return false when the guest's memory could not be written
 */
bool bios_start(Vm *vm);

/**
 * @brief INT 11h, 12h or 15h, answered in @p regs
 *
 * @return false for any other vector, which is not the BIOS's here
 */
bool bios_call(Vm *vm, uint8_t vector, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_BIOS_H_ */
