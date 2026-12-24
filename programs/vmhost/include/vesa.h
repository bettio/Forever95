/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VESA's calls under DOSHOST, INT 10h with AH 4Fh: modes of 256 colours and
 * more pixels than a segment holds, over the memory of video.h's card.
 * Portable C over the CPU interface.
 */

#ifndef _VMHOST_VESA_H_
#define _VMHOST_VESA_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "video.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief The code a program calls to move the window without an INT, in the video ROM */
bool vesa_lay(Vm *vm);

/** @brief INT 10h with AH 4Fh, answered in @p regs, one not built too */
void vesa_call(Video *video, Vm *vm, GuestRegs *regs);

/**
 * @brief The card's memory at physical @p address, where the modes' blocks say
 *        that all of it is; NULL for an address that is not in it
 */
uint8_t *vesa_memory(Video *video, uint32_t address);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VESA_H_ */
