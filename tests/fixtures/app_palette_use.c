/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The palette-use program: on a screen with no palette, as run V1 measured
 * Windows 95 at 24 bits (Q105CDS paluse and palset), GetSystemPaletteUse
 * answers 0 before and after SetSystemPaletteUse, which answers 0 too, and
 * neither touches the last error. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned int __stdcall GetSystemPaletteUse(void *hdc);
__declspec(dllimport) unsigned int __stdcall SetSystemPaletteUse(void *hdc, unsigned int uUsage);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define SYSPAL_NOSTATIC 2U
#define SENTINEL 0xE0E0E0E0UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned int before;
    unsigned int set;
    unsigned int after;
    unsigned int nothing;
    void *screen;

    CALL(screen = GetDC(0));
    SetLastError(SENTINEL);
    CALL(before = GetSystemPaletteUse(screen));
    CALL(set = SetSystemPaletteUse(screen, SYSPAL_NOSTATIC));
    CALL(after = GetSystemPaletteUse(screen));
    CALL(nothing = GetSystemPaletteUse(0));
    if (before == 0 && set == 0 && after == 0 && nothing == 0) {
        checks |= APP_PALUSE_ANSWERS;
    }
    if (GetLastError() == SENTINEL) {
        checks |= APP_PALUSE_ERROR_KEPT;
    }
    CALL(ReleaseDC(0, screen));
    if (stack_balanced) {
        checks |= APP_PALUSE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
