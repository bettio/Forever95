/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHELL32_H_
#define _SHELL32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "shell32_registry.h"

/* The SHELL32 exports that have a body, which the syscall table is built from. */
#define SHELL32_BODIES(X) X(ShellAboutA)

LONG WINAPI sh32_ShellAboutA(DWORD hWnd, const char *szApp, const char *szOtherStuff, DWORD hIcon);

#ifdef __cplusplus
}
#endif

#endif /* _SHELL32_H_ */
