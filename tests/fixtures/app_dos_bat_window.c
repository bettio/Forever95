/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A batch file started from Windows, as D2's B02 was (ADR-328): with no
 * console of its own this program starts C:\BAT\ARGS.BAT, which runs
 * through the disk's interpreter, SHOWTAIL standing for COMMAND.COM. Its
 * window is titled by the batch file's name, and having written it stays as
 * "Finished - ARGS" until it is closed, and DOSHOST with it. It reports in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

__declspec(dllimport) int __stdcall FreeConsole(void);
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WAIT_OBJECT_0 0UL
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL

void mainCRTStartup(void);

static void *titled(const char *title)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA("tty", title);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(STEP);
    }

    return 0;
}

static int gone(void *window)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (!IsWindow(window)) {
            return 1;
        }
        Sleep(STEP);
    }

    return 0;
}

void mainCRTStartup(void)
{
    static char line[] = "C:\\BAT\\ARGS.BAT one";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    void *window;

    FreeConsole();
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    checks |= APP_DOS_BAT_STARTED;
    window = titled("Finished - ARGS");
    if (window != 0) {
        checks |= APP_DOS_BAT_TITLED;
        if (PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) && gone(window) &&
            WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0) {
            checks |= APP_DOS_BAT_CLOSED;
        }
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
