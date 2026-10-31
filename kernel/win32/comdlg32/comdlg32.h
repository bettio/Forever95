/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMDLG32_H_
#define _COMDLG32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "comdlg32_registry.h"

/* The COMDLG32 exports that have a body, which the syscall table is built from. */
#define COMDLG32_BODIES(X)                                                                         \
    X(GetOpenFileNameA)                                                                            \
    X(GetSaveFileNameA)                                                                            \
    X(PageSetupDlgA)                                                                               \
    X(FindTextA)                                                                                   \
    X(CommDlgExtendedError)                                                                        \
    X(GetFileTitleA)

BOOL WINAPI cd32_GetOpenFileNameA(void *lpofn);

BOOL WINAPI cd32_GetSaveFileNameA(void *lpofn);

BOOL WINAPI cd32_PageSetupDlgA(void *lppsd);

DWORD WINAPI cd32_FindTextA(void *lpfr);

DWORD WINAPI cd32_CommDlgExtendedError(void);

LONG WINAPI cd32_GetFileTitleA(const char *lpszFile, char *lpszTitle, DWORD cbBuf);

#ifdef __cplusplus
}
#endif

#endif /* _COMDLG32_H_ */
