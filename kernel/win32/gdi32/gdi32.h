/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GDI32_H_
#define _GDI32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "gdi32_registry.h"

/*
 * The GDI32 exports that have a body, which the syscall table is built from;
 * one with none is refused at the gate like an unknown ID (user32.h).
 */
#define GDI32_BODIES(X) X(TextOutA)

BOOL WINAPI g32_TextOutA(DWORD hdc, LONG nXStart, LONG nYStart, const char *lpString,
                         LONG cchString);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_H_ */
