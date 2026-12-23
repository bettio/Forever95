/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENTROPY_H_
#define _ENTROPY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/*
 * The machine's random bytes (ADR-694). What nobody outside it can foresee is
 * the moment its interrupts come: a key, a frame, a disk's answer, and where
 * the processor counts its own cycles, how far each timer tick strays from
 * the last.
 */

/**
 * @brief Find whether the processor counts its cycles, before any interrupt is let in
 */
void entropy_init(void);

/**
 * @brief Note the moment of an interrupt, from its top half
 *
 * @param line Its IRQ line
 */
void entropy_note(uint32_t line);

/**
 * @brief Random bytes, from every moment noted so far
 *
 * @param[out] out size bytes
 */
void entropy_take(uint8_t *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* _ENTROPY_H_ */
