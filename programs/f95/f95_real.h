/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What F95 asks of DOS, the BIOS, the XMS driver and the VBE BIOS, in real
 * mode. Only F95.COM builds these: the host tests build the pure modules
 * beside them, never these.
 */

#ifndef _F95_REAL_H_
#define _F95_REAL_H_

#include <stdbool.h>
#include <stdint.h>

/* The XMS driver's registers in and out, each in a 32-bit field. */
typedef struct F95XmsRegisters
{
    uint32_t ax;
    uint32_t bx;
    uint32_t dx;
    uint32_t si;
} F95XmsRegisters;

/* start.S */
uint32_t f95_xms_call(F95XmsRegisters *registers);
extern uint32_t f95_xms_entry;
uint32_t f95_exec(const char *program, void *parameters);
void f95_far_read(uint32_t linear, void *out, uint32_t length);
void f95_far_write(uint32_t linear, const void *in, uint32_t length);
__attribute__((noreturn)) void f95_go(const uint8_t *block);
void f95_go_32(void);

/* real.c: DOS */
uint32_t f95_segment(void);
uint32_t f95_dos_version(void);
bool f95_dos_open(const char *path, uint32_t *handle);
bool f95_dos_read(uint32_t handle, void *buffer, uint32_t size, uint32_t *done);
bool f95_dos_seek(uint32_t handle, uint32_t offset, uint32_t whence, uint32_t *position);
void f95_dos_close(uint32_t handle);
bool f95_dos_delete(const char *path);
void f95_dos_write(uint32_t handle, const char *text, uint32_t length);
bool f95_dos_resize(uint32_t paragraphs);
void f95_dos_flush(void);
void f95_dos_commit_caches(void);
uint32_t f95_dos_exit_code(void);

/* real.c: the BIOS and the processor */
bool f95_virtual_8086(void);
bool f95_bios_memory_map(uint32_t *cursor, uint8_t entry[24], uint32_t *size);
bool f95_bios_move(uint8_t table[48], uint32_t words);
bool f95_bios_a20(void);
void f95_port_92_a20(void);
void f95_serial_put(char c);

/* real.c: the XMS driver */
bool f95_xms_find(void);

/* real.c: the VBE BIOS */
bool f95_vbe_controller(uint8_t info[512]);
bool f95_vbe_mode(uint32_t mode, uint8_t info[256]);
bool f95_vbe_set(uint32_t mode);

#endif
