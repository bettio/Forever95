/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SYSTEM_DLLS_H_
#define _SYSTEM_DLLS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "sysdll_image.h"
#include "vm.h"

/*
 * The system DLLs every program sees without loading them: KERNEL32 always,
 * and USER32 and GDI32 in a kernel built with the GUI. Each is built at boot
 * into frames mapped user read-only in the one table every process directory
 * shares for the system-DLL arena, and is never unmapped (ADR-057, ADR-072).
 *
 * A system DLL's module handle is its base, as on Windows 95. It cannot be
 * loaded or freed, and a program that imports from it maps nothing.
 */

/**
 * @brief How many system DLLs this kernel has
 */
uint32_t system_dll_count(void);

/**
 * @brief The system DLL at a position, from 0 to one less than the count
 */
const SysDllImage *system_dll(uint32_t index);

/**
 * @brief The system DLL a canonical module name names, or NULL
 *
 * @param canonical An upper-case name with its extension, as modules_canonical_name gives
 */
const SysDllImage *system_dll_named(const char *canonical);

/**
 * @brief The system DLL whose module handle this is, or NULL
 */
const SysDllImage *system_dll_at(uint32_t handle);

/**
 * @brief The address a name exported by a system DLL resolves to
 *
 * @return false when the DLL does not export the name
 */
bool system_dll_export(const SysDllImage *dll, const char *symbol_name, uint32_t *address_out);

/**
 * @brief The address Windows 95's ordinal resolves to in a system DLL that has them
 *
 * @return false when the DLL's ordinals are not Windows 95's or none of its
 * functions has this one
 */
bool system_dll_export_ordinal(const SysDllImage *dll, uint32_t ordinal, uint32_t *address_out);

/**
 * @brief The size of a system DLL's image once installed, 0 before
 */
uint32_t system_dll_size(uint32_t index);

/**
 * @brief Build every system DLL into frames and map it into the kernel's directory
 *
 * Called once at boot, before the first process space is created.
 *
 * @param kernel The kernel's address space
 * @return false if frames or table entries ran out, or an image did not fit
 */
bool system_dlls_install(VmSpace *kernel);

#ifdef __cplusplus
}
#endif

#endif /* _SYSTEM_DLLS_H_ */
