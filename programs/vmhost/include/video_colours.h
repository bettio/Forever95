/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 10h 10h under DOSHOST: the card's colours, those of the attribute
 * controller that text and 16-colour modes go through, and the DAC's 256.
 * Portable C over the CPU interface.
 */

#ifndef _VMHOST_VIDEO_COLOURS_H_
#define _VMHOST_VIDEO_COLOURS_H_

#include <stdbool.h>

#include "cpu.h"
#include "vga.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief INT 10h with AH 10h, answered in @p regs
 *
 * @return false for a service not built, which the caller says
 */
bool video_colours_call(Vga *card, Vm *vm, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_COLOURS_H_ */
