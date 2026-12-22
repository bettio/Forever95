/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BIOS_DISK_H_
#define _BIOS_DISK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * What a PC's BIOS left in low memory of its first two hard disks: the fixed
 * disk parameter tables that interrupts 41h and 46h point at, where the BIOS
 * keeps the cylinders, heads and sectors it answers INT 13h's function 8
 * with. They stay there: nothing here writes the BIOS's memory.
 */

#define BIOS_DISK_TABLE_SIZE 16U

/**
 * @brief Copy a hard disk's table
 *
 * @param number The disk as the BIOS counts them, from 80h
 * @param[out] table BIOS_DISK_TABLE_SIZE bytes
 * @return false for a disk past the second, or a vector that points at nothing a BIOS has
 */
bool bios_disk_table(uint32_t number, uint8_t *table);

#ifdef __cplusplus
}
#endif

#endif /* _BIOS_DISK_H_ */
