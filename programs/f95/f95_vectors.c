/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "f95_vectors.h"

#include <stdint.h>

/* The video BIOS and the other ROMs of a PC, up to the system BIOS's end at 1 MiB. */
#define ROM_FIRST 0xC0000U
#define ROM_END 0x100000U

uint32_t f95_vectors_read(const uint8_t table[F95_VECTORS_SIZE], F95Vector out[F95_VECTORS_COUNT])
{
    static const uint8_t numbers[F95_VECTORS_COUNT] = {0x10, 0x13, 0x15, 0x19, 0x1B};
    uint32_t count = 0;

    for (uint32_t i = 0; i < F95_VECTORS_COUNT; i++) {
        const uint8_t *entry = table + i * (F95_VECTORS_SIZE / F95_VECTORS_COUNT);
        uint32_t offset = entry[1] | ((uint32_t) entry[2] << 8);
        uint32_t segment = entry[3] | ((uint32_t) entry[4] << 8);
        uint32_t linear = (segment << 4) + offset;

        if (entry[0] != numbers[i]) {
            return 0;
        }
        if (linear >= ROM_FIRST && linear < ROM_END) {
            out[count].number = numbers[i];
            out[count].handler = (segment << 16) | offset;
            count++;
        }
    }

    return count;
}
