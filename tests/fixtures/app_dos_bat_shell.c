/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DOS starts through ShellExecuteA (ADR-329). With no console of its own,
 * this program has the shell start a batch file by its full name with
 * parameters, as D2's B03 was started; one by its bare name in the
 * directory given, as the Run box starts what is typed there; and a PIF with
 * parameters of the start's own, as D2's V02 was started with "shellarg".
 * Each answers above 32 and leaves its window, "Finished - " and the batch
 * file's name or the PIF's title, which this program closes. It reports in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                    const char *lpFile, const char *lpParameters,
                                                    const char *lpDirectory, int nShowCmd);

#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define SW_SHOWNORMAL 1
/* ShellExecuteA's answers above this are starts. */
#define SHELL_STARTED 32UL
/* A window, or its end, is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL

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

/* One start: an answer above 32, then a window titled @p title, closed and gone. */
static int started(const char *verb, const char *file, const char *parameters,
                   const char *directory, const char *title)
{
    void *window;

    if ((unsigned long) ShellExecuteA(0, verb, file, parameters, directory, SW_SHOWNORMAL) <=
        SHELL_STARTED) {
        return 0;
    }
    window = titled(title);

    return window != 0 && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) && gone(window);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    FreeConsole();
    if (started(0, "C:\\D2\\BAT\\ARGS.BAT", "B03 two", 0, "Finished - ARGS")) {
        checks |= APP_DOS_SHELL_NAMED;
    }
    if (started("open", "ARGS", "bare", "C:\\D2\\BAT", "Finished - ARGS")) {
        checks |= APP_DOS_SHELL_BARE;
    }
    if (started(0, "C:\\D2\\PIF\\V17.PIF", "shellarg", 0, "Finished - D2 Batch Title")) {
        checks |= APP_DOS_SHELL_PIF;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
