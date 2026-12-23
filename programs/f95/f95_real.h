/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What F95 asks of the BIOS, the XMS driver and the VBE BIOS in real mode,
 * beside what it asks of DOS through the runtime (programs/dos16). Only
 * F95.COM builds these: the host tests build the pure modules beside them,
 * never these.
 */

#ifndef _F95_REAL_H_
#define _F95_REAL_H_

#include <stdbool.h>
#include <stdint.h>

#include "dos16.h"
#include "f95_vectors.h"

/* The XMS driver's registers in and out, each in a 32-bit field. */
typedef struct F95XmsRegisters
{
    uint32_t ax;
    uint32_t bx;
    uint32_t dx;
    uint32_t si;
} F95XmsRegisters;

/* go.S */
uint32_t f95_xms_call(F95XmsRegisters *registers);
extern uint32_t f95_xms_entry;
__attribute__((noreturn)) void f95_go(const uint8_t *block);
void f95_go_32(void);
void f95_vcpi_32(void);
bool f95_vcpi_interface(uint16_t table, uint16_t descriptors, uint16_t *table_end);
void f95_vcpi_switch(uint32_t structure, uint32_t block);

/* real.c: the BIOS */
bool f95_bios_memory_map(uint32_t *cursor, uint8_t entry[24], uint32_t *size);
bool f95_bios_move(uint8_t table[48], uint32_t words);
bool f95_bios_a20(void);
void f95_port_92_a20(void);
void f95_io_delay(void);
bool f95_8042_a20(bool standard);
uint32_t f95_bios_ticks(void);
bool f95_a20_on(void);
uint32_t f95_bios_conventional_kb(void);
bool f95_bios_e801(uint32_t *below_16m_kb, uint32_t *above_16m_blocks);
bool f95_bios_extended_kb(uint32_t *kb);
F95Vector f95_vector(uint32_t number);
void f95_vector_put(F95Vector vector);

/* real.c: the XMS driver */
bool f95_xms_find(void);

/* real.c: the VBE BIOS */
bool f95_vbe_controller(uint8_t info[512]);
bool f95_vbe_mode(uint32_t mode, uint8_t info[256]);
bool f95_vbe_set(uint32_t mode);

#endif
