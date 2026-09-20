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
typedef int32_t BOOL;
typedef uint8_t BYTE;
typedef uint16_t WORD;

#define TRUE 1
#define FALSE 0

/*
 * The error codes kernel32-api-contract.md gives numbers for, as they are
 * needed. ERROR_ACCESS_DENIED is the contract's gap: a write to the stdin
 * handle is a valid handle in the wrong direction, which the contract leaves
 * unclassified and real Win32 calls access denied (ADR-015).
 */
#define ERROR_SUCCESS 0
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87

/*
 * The selectors are negative numbers passed as a DWORD, which is how a program
 * compiled against the Windows headers spells them.
 */
#define STD_INPUT_HANDLE ((DWORD) (-10))
#define STD_OUTPUT_HANDLE ((DWORD) (-11))
#define STD_ERROR_HANDLE ((DWORD) (-12))

#define INVALID_HANDLE_VALUE ((DWORD) 0xFFFFFFFF)

#define FILE_TYPE_UNKNOWN 0x0000
#define FILE_TYPE_DISK 0x0001
#define FILE_TYPE_CHAR 0x0002
#define FILE_TYPE_PIPE 0x0003

#ifdef __cplusplus
}
#endif

#endif /* _ABI_H_ */
