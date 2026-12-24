/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/**
 * @file vga_memory.h
 * @brief A VGA's four planes, as the processor reads and writes them (ADR-364)
 */

#ifndef _VMHOST_VGA_MEMORY_H_
#define _VMHOST_VGA_MEMORY_H_

#include <stdbool.h>
#include <stdint.h>

#include "vga.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Whether what the processor finds at A000h is the planes, a byte of each at every address */
bool vga_has_planes(const Vga *card);

/** @brief Whether the picture's pixels are at B800h, where a CGA had them, and text otherwise is */
bool vga_has_cga(const Vga *card);

/** @brief What the processor reads at @p at in A000h's segment; the latches keep the planes' bytes */
uint8_t vga_read(Vga *card, const uint8_t *memory, uint32_t at);

/** @brief The processor writes @p value there */
void vga_write(const Vga *card, uint8_t *memory, uint32_t at, uint8_t value);

/**
 * @brief Whether a byte is written into one plane as it comes, and read from
 *        the same one, so that its memory put at A000h serves as well as the card
 */
bool vga_is_plain(const Vga *card, uint32_t *plane_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VGA_MEMORY_H_ */
