/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's EDIT under Windows 95's own APPS.INF, with ATTRIB.EXE beside
 * it as that file's line for EDIT.COM asks (D2, W4 and W6; ADR-319,
 * ADR-320). Started with no console, EDIT has a window of its own titled
 * "MS-DOS Editor". File > Exit, typed at the window as Alt+F and X, ends it
 * with 0, and the window goes with it: EDIT leaves its screen blank, and a
 * blank screen keeps no window, so none is ever titled "Finished - MS-DOS
 * Editor". It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSKEYUP 0x0105U
#define VK_MENU 0x12U
#define SCAN_ALT 0x38UL
#define SCAN_F 0x21UL
#define SCAN_X 0x2DUL
/* A key message's second parameter: the scan code, Alt held, and a release's two bits. */
#define PRESS(scan) ((long) (((scan) << 16) | 1UL))
#define RELEASE(scan) ((long) (((scan) << 16) | 0xC0000001UL))
#define ALT_HELD 0x20000000L
#define WAIT_OBJECT_0 0UL
/* A window or a change is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
/* EDIT's first screen, before its keys are typed. */
#define DRAWN 1500UL

#define TITLE "MS-DOS Editor"
#define FINISHED "Finished - MS-DOS Editor"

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

/* File > Exit: Alt+F opens the menu, X is its Exit. */
static void type_exit(void *window)
{
    PostMessageA(window, WM_SYSKEYDOWN, VK_MENU, PRESS(SCAN_ALT) | ALT_HELD);
    PostMessageA(window, WM_SYSKEYDOWN, 'F', PRESS(SCAN_F) | ALT_HELD);
    PostMessageA(window, WM_SYSKEYUP, 'F', RELEASE(SCAN_F) | ALT_HELD);
    PostMessageA(window, WM_KEYUP, VK_MENU, RELEASE(SCAN_ALT));
    PostMessageA(window, WM_KEYDOWN, 'X', PRESS(SCAN_X));
    PostMessageA(window, WM_KEYUP, 'X', RELEASE(SCAN_X));
}

void mainCRTStartup(void)
{
    static char line[] = "C:\\WINDOWS\\COMMAND\\EDIT.COM";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    unsigned long code = 1;
    void *window;
    int ended = 0;
    int lingered = 0;

    FreeConsole();
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    window = titled(TITLE);
    if (window != 0) {
        checks |= APP_DOS_EDIT_KNOWN_TITLED;
        Sleep(DRAWN);
        type_exit(window);
        for (unsigned long tries = 0; tries < TRIES && !ended; tries++) {
            ended = WaitForSingleObject(process.hProcess, STEP) == WAIT_OBJECT_0;
            lingered = lingered || FindWindowA("tty", FINISHED) != 0;
        }
        if (ended && GetExitCodeProcess(process.hProcess, &code) && code == 0) {
            checks |= APP_DOS_EDIT_KNOWN_EXITED;
        }
        if (ended && gone(window) && !lingered && FindWindowA("tty", FINISHED) == 0) {
            checks |= APP_DOS_EDIT_KNOWN_CLOSED;
        }
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
