/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM_HOST_H_
#define _VM_HOST_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "address_space.h"
#include "classify.h"
#include "phys.h"

/** The programs DOS and 16-bit Windows programs are started in (ADR-269). */
#define VM_HOST_DOS_NAME "DOSHOST.EXE"
#define VM_HOST_WIN16_NAME "W16HOST.EXE"

/**
 * @brief The host a program of this kind runs in, or NULL for one no host runs
 *
 * 16-bit Windows programs need a window system, so only a GUI kernel runs them.
 */
const char *vm_host_name(pe_file_kind_t kind);

/** The program a VM host was started for, in the host's own arena. */
typedef struct VmHostProgram
{
    /* PeFileOther for a process that hosts none. */
    pe_file_kind_t kind;
    uint32_t address;
    uint32_t size;
} VmHostProgram;

/**
 * @brief Copy a program's whole file into a host's arena, read-only
 *
 * The host reads its program there: the file itself is not held, as Windows
 * 95 holds no DOS program's (W2 Q102RUNF).
 *
 * @param space The host's space, loaded while it is built
 * @return false when the arena has no room for it
 */
bool vm_host_give_program(AddressSpace *space, PhysRange bytes, pe_file_kind_t kind,
                          VmHostProgram *out);

/**
 * @brief Serve SYSCALL_FOREIGN_PROGRAM: the program, written at @p block_address
 *
 * @return 1 when the process hosts one and the block was written, else 0
 */
uint32_t vm_host_serve_program(const VmHostProgram *program, uint32_t block_address);

/**
 * @brief Serve SYSCALL_BOOT_MODULE: a boot module's file, by name, for a VM host
 *
 * @param program The caller's program, of kind PeFileOther for a process that hosts none
 * @param block_address The caller's block: the name, a buffer and the buffer's size
 * @return The module's size, its bytes in the buffer when the buffer holds them all;
 *         0 for no such module, one of no bytes, a caller hosting no program, or a
 *         block, name or buffer the caller cannot hand over
 */
uint32_t vm_host_serve_module(const VmHostProgram *program, uint32_t block_address);

#ifdef __cplusplus
}
#endif

#endif /* _VM_HOST_H_ */
