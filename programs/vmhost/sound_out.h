/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built
 * by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * What a DOS program's sound card plays on: the PC's FM chip, which one
 * program at a time holds (private call 0xF0F0, ADR-729). DOSHOST only.
 */

#ifndef _VMHOST_SOUND_OUT_H_
#define _VMHOST_SOUND_OUT_H_

#include <stdbool.h>
#include <stdint.h>

/** @brief Take the FM chip: its voices, 0 when there is none or another program holds it */
uint32_t sound_fm_open(void);

/**
 * @brief Give the FM chip a register's value, waiting where it has much to do
 *
 * @return false when the chip is not this program's, or no longer
 */
bool sound_fm_write(uint16_t number, uint8_t value);

/** @brief Let other programs have the FM chip, which plays what it was given */
void sound_fm_close(void);

#endif /* _VMHOST_SOUND_OUT_H_ */
