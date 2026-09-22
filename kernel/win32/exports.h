/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _EXPORTS_H_
#define _EXPORTS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Look up an address for an imported name
 *
 * Matches the resolver the PE loader asks for, so the loader never learns
 * what any of these entry points do. The address is the export's user-mode
 * thunk, which enters the kernel through the syscall gate.
 *
 * @param dll_name NUL-terminated DLL name with its extension, any case
 * @param symbol_name NUL-terminated undecorated symbol name
 * @param[out] address_out Receives the address on success
 * @return true when a system DLL of that name provides the symbol
 */
bool win32_resolve_export(const char *dll_name, const char *symbol_name, uint32_t *address_out);

#ifdef __cplusplus
}
#endif

#endif /* _EXPORTS_H_ */
