/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS start from Windows and the window it leaves (ADR-328): with no
 * console of its own this program starts the command its standard input's
 * first line gives, waits for a window titled as the second line says, the
 * state's words included, and closes it, the start's process ending with
 * it. gui.dos_bat_window starts C:\BAT\ARGS.BAT, which runs through the
 * disk's interpreter, SHOWTAIL standing for COMMAND.COM, and stays
 * "Finished - ARGS" as D2's B02 stayed; gui.dos_pif_window_start starts a PIF
 * naming the interpreter with a batch file, its window the PIF's title as
 * D2's V17 had it. It reports in its exit status (ADR-029).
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
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define STD_INPUT_HANDLE ((unsigned long) -10)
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

/* The standard input's two lines: the command into @p line, the title after it into @p title. */
static int take_lines(char *line, unsigned long size, char **title_out)
{
    unsigned long got = 0;
    unsigned long at = 0;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), line, size - 1, &got, 0)) {
        return 0;
    }
    line[got] = '\0';
    while (at < got && line[at] != '\r' && line[at] != '\n') {
        at++;
    }
    if (at == got) {
        return 0;
    }
    line[at++] = '\0';
    while (at < got && (line[at] == '\r' || line[at] == '\n')) {
        at++;
    }
    *title_out = &line[at];
    while (at < got && line[at] != '\r' && line[at] != '\n') {
        at++;
    }
    line[at] = '\0';

    return **title_out != '\0';
}

void mainCRTStartup(void)
{
    static char line[512];
    char *title = 0;
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    void *window;

    if (!take_lines(line, sizeof(line), &title)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    FreeConsole();
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    checks |= APP_DOS_BAT_STARTED;
    window = titled(title);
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
