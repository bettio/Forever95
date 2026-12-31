/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What Windows a 16-bit program was made for: its own header says it, not its
 * host's (ADR-829). W16TASKW.EXE has a main window of no size and a form owned
 * by it, as programs of Visual Basic have, and is closed by its form. Windows
 * 95 prints the same lines.
 */

#include "app_support.h"

__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) unsigned long __stdcall GetProcessVersion(unsigned long dwProcessId);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);

#define WM_CLOSE 0x0010U
#define SW_SHOWNORMAL 1U
#define PATIENCE 10000UL
#define POLL_MS 20UL

static void put(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

void mainCRTStartup(void)
{
    unsigned long begun = GetTickCount();
    unsigned long process = 0;
    void *form;

    if (WinExec("W16TASKW.EXE", SW_SHOWNORMAL) < 32U) {
        put("it does not start\r\n");
    }
    while ((form = FindWindowA("W16TaskWin", "form")) == 0 && GetTickCount() - begun < PATIENCE) {
        Sleep(POLL_MS);
    }
    if (FindWindowA("W16TaskWin", "main") != 0) {
        put("its main window is there too\r\n");
    }
    GetWindowThreadProcessId(form, &process);
    put(GetProcessVersion(process) == 0x0003000AUL ? "made for Windows 3.10\r\n"
                                                   : "made for another\r\n");
    PostMessageA(form, WM_CLOSE, 0, 0);
    begun = GetTickCount();
    while (FindWindowA("W16TaskWin", 0) != 0 && GetTickCount() - begun < PATIENCE) {
        Sleep(POLL_MS);
    }
    ExitProcess(0);
}
