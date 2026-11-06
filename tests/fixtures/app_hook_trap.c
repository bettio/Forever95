/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Asks for a keyboard hook, a type that is not built: the call must never
 * come back as if it had worked, so the program never reaches its exit.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hMod,
                                                       unsigned long dwThreadId);

#define WH_KEYBOARD 2

static long __stdcall keyboard(int code, unsigned int wparam, long lparam)
{
    (void) code;
    (void) wparam;
    (void) lparam;
    return 0;
}

void mainCRTStartup(void)
{
    void *hook = SetWindowsHookExA(WH_KEYBOARD, (void *) keyboard, 0, GetCurrentThreadId());

    ExitProcess(hook != 0 ? 1 : 2);
}
