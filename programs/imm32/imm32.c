/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * IMM32.DLL, ours: the calls a program makes to turn an input method off or
 * to ask whether there is one, at Windows 95's ordinals. There is none here,
 * and each answers 0 and leaves the last error alone, as Windows 95 does with
 * none (Q124USR).
 */

#include "win32.h"

typedef DWORD HIMC;

/*
 * Read by nobody. It is the one address in here, without which the linker
 * would leave out the table by which the DLL loads elsewhere (ADR-024).
 */
static volatile HINSTANCE own_instance;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) reason;
    (void) reserved;
    own_instance = instance;

    return TRUE;
}

HIMC WINAPI ImmAssociateContext(HWND hWnd, HIMC hIMC)
{
    (void) hWnd;
    (void) hIMC;

    return 0;
}

HIMC WINAPI ImmGetContext(HWND hWnd)
{
    (void) hWnd;

    return 0;
}

HWND WINAPI ImmGetDefaultIMEWnd(HWND hWnd)
{
    (void) hWnd;

    return 0;
}

BOOL WINAPI ImmGetOpenStatus(HIMC hIMC)
{
    (void) hIMC;

    return 0;
}

BOOL WINAPI ImmNotifyIME(HIMC hIMC, DWORD dwAction, DWORD dwIndex, DWORD dwValue)
{
    (void) hIMC;
    (void) dwAction;
    (void) dwIndex;
    (void) dwValue;

    return 0;
}

BOOL WINAPI ImmReleaseContext(HWND hWnd, HIMC hIMC)
{
    (void) hWnd;
    (void) hIMC;

    return 0;
}

BOOL WINAPI ImmSetOpenStatus(HIMC hIMC, BOOL fOpen)
{
    (void) hIMC;
    (void) fOpen;

    return 0;
}
