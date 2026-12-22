/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "bios_disk.h"

#include <stddef.h>

#include "libk.h"
#include "physmap.h"

#define FIRST_HARD_DISK 0x80U
#define VECTOR_FIRST_DISK 0x41U
#define VECTOR_SECOND_DISK 0x46U
#define VECTORS_END 0x400U
#define REAL_MODE_END 0x100000U

bool bios_disk_table(uint32_t number, uint8_t *table)
{
    uint16_t pointer[2];

    if (number != FIRST_HARD_DISK && number != FIRST_HARD_DISK + 1U) {
        return false;
    }

    uint32_t vector = number == FIRST_HARD_DISK ? VECTOR_FIRST_DISK : VECTOR_SECOND_DISK;

    memcpy(pointer, phys_to_virt(vector * sizeof(pointer)), sizeof(pointer));

    uint32_t address = ((uint32_t) pointer[1] << 4) + pointer[0];

    if (address < VECTORS_END || address > REAL_MODE_END - BIOS_DISK_TABLE_SIZE) {
        return false;
    }
    memcpy(table, phys_to_virt(address), BIOS_DISK_TABLE_SIZE);

    return true;
}
