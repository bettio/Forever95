/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the spelling below is what a PE32 binary compiled against
 * the Windows headers expects to be calling, so it keeps the Windows names
 * and casing (ADR-016). Everything the kernel owns follows the house style.
 */

#ifndef _ABI_H_
#define _ABI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * Win32 entry points take their arguments on the stack and remove them
 * themselves. This is applied per function at the boundary and never enabled
 * globally: -mrtd would silently change every kernel-internal call as well.
 */
#define WINAPI __attribute__((stdcall))

typedef uint32_t DWORD;
typedef uint32_t UINT;

#define ERROR_SUCCESS 0

#ifdef __cplusplus
}
#endif

#endif /* _ABI_H_ */
