/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's Paint started from its folder on C: with MFC 3.0's DLLs and
 * our OLE DLLs from C:\WINDOWS\SYSTEM (ADR-251): its frame comes up with an
 * untitled picture, and closing it ends the process with 0. It reports what
 * it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
} MSG;

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define PAINT_CLASS "MSPaintApp"
#define PAINT_TITLE "untitled - Paint"
#define WM_CLOSE 0x0010
#define PM_REMOVE 0x0001
#define WAIT_MS 120000UL
#define SETTLE_MS 2000UL

static void *paint;

/* Its own queue answered while it waits, so that nothing it sends here waits on it. */
static int pump_until(int (*done)(void), unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        if (done != 0 && done()) {
            return 1;
        }
        Sleep(20);
    }

    return 0;
}

static int paint_up(void)
{
    paint = FindWindowA(PAINT_CLASS, 0);

    return paint != 0 && IsWindowVisible(paint);
}

static int same(const char *left, const char *right)
{
    for (; *left != 0 && *left == *right; left++, right++) {
    }

    return *left == *right;
}

void mainCRTStartup(void)
{
    static char command[] = "\"C:\\Program Files\\Accessories\\MSPAINT.EXE\"";
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION started;
    unsigned long checks = 0;
    unsigned long code = 1;
    char title[64];

    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (pump_until(paint_up, WAIT_MS)) {
        checks |= APP_MSPAINT_STARTED;
        pump_until(0, SETTLE_MS);
        if (GetWindowTextA(paint, title, sizeof(title)) > 0 && same(title, PAINT_TITLE)) {
            checks |= APP_MSPAINT_UNTITLED;
        }
        (void) PostMessageA(paint, WM_CLOSE, 0, 0);
    }
    if (WaitForSingleObject(started.hProcess, WAIT_MS) == 0 &&
        GetExitCodeProcess(started.hProcess, &code) && code == 0) {
        checks |= APP_MSPAINT_CLOSED;
    }
    (void) CloseHandle(started.hThread);
    (void) CloseHandle(started.hProcess);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
