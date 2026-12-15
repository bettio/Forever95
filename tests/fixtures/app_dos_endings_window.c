/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program's window when the program ends (D2DRAW on Windows 95; D2,
 * W4; ADR-320). With no console, as a windowed program has none, this program
 * starts C:\APPS\A1\ENDINGS.EXE once for each of its sixteen endings. A
 * screen left with every cell a blank in attribute 07h closes the window at
 * once, wherever the cursor is, whether the program cleared it or never
 * wrote; anything else keeps it, titled "Finished - ENDINGS", until it is
 * closed: text, one character in the last cell or the first, blanks in
 * another attribute, NULs. Either
 * way the program's code reaches its starter. The same program under a name
 * whose APPS.INF entry enables the close leaves no window whatever it left
 * on the screen. It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
/* A window or an end is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL
#define FIRST_CODE 11UL

void mainCRTStartup(void);

typedef struct
{
    char mode;
    int stays;
    unsigned long check;
} Ending;

/*
 * D2's table, in its order, then the first cell, which D2 did not draw: it
 * shares the last cell's check, which needs both.
 */
static const Ending endings[] = {
    {'k', 1, APP_DOS_ENDINGS_WINDOW_LINES},     {'v', 1, APP_DOS_ENDINGS_WINDOW_TELETYPE},
    {'e', 1, APP_DOS_ENDINGS_WINDOW_HANDLE_2},  {'a', 1, APP_DOS_ENDINGS_WINDOW_BLUE},
    {'l', 1, APP_DOS_ENDINGS_WINDOW_ONE_CELL},  {'z', 1, APP_DOS_ENDINGS_WINDOW_NULS},
    {'m', 0, APP_DOS_ENDINGS_WINDOW_MODE_SET},  {'s', 0, APP_DOS_ENDINGS_WINDOW_SCROLLED},
    {'b', 0, APP_DOS_ENDINGS_WINDOW_BLANKED_LOW}, {'h', 0, APP_DOS_ENDINGS_WINDOW_BLANKED},
    {'x', 0, APP_DOS_ENDINGS_WINDOW_CURSOR},    {'n', 0, APP_DOS_ENDINGS_WINDOW_NOTHING},
    {'g', 1, APP_DOS_ENDINGS_WINDOW_BRIGHT},    {'j', 1, APP_DOS_ENDINGS_WINDOW_BLACK},
    {'q', 1, APP_DOS_ENDINGS_WINDOW_REVERSE},   {'f', 1, APP_DOS_ENDINGS_WINDOW_ONE_CELL},
};

static char ending_line[] = "C:\\APPS\\A1\\ENDINGS.EXE /M:? /X:?? /O:C:\\APPS\\E.TXT";
static char asked_line[] = "C:\\APPS\\A1\\CLOSES.EXE /M:k /X:?? /O:C:\\APPS\\E.TXT";

/* @p line's /M: and /X: given @p mode and @p code's two digits. */
static void fill_in(char *line, char mode, unsigned long code)
{
    for (unsigned long at = 0; line[at + 3] != '\0'; at++) {
        if (line[at] == '/' && line[at + 1] == 'M') {
            line[at + 3] = mode;
        }
        if (line[at] == '/' && line[at + 1] == 'X') {
            line[at + 3] = (char) ('0' + code / 10);
            line[at + 4] = (char) ('0' + code % 10);
        }
    }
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

/*
 * @p line run to its end with @p code. Where it @p stays, its window is
 * titled @p finished with the program alive, until this program closes it;
 * where not, the program ends by itself and no window was ever titled so.
 */
static int ends(char *line, const char *finished, int stays, unsigned long wanted)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *window = 0;
    int stayed = 0;
    int ended = 0;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    for (unsigned long tries = 0; tries < TRIES && !stayed && !ended; tries++) {
        window = FindWindowA("tty", finished);
        stayed = window != 0 && IsWindowVisible(window);
        ended = !stayed && WaitForSingleObject(process.hProcess, STEP) == WAIT_OBJECT_0;
    }
    right = stays ? stayed : ended;
    if (stayed) {
        right = right && GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE;
        right = PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) && right;
        right = WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 && right;
        right = gone(window) && right;
    }
    right = right && GetExitCodeProcess(process.hProcess, &code) && code == wanted;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

void mainCRTStartup(void)
{
    unsigned long count = sizeof(endings) / sizeof(endings[0]);
    unsigned long checks = 0;
    unsigned long failed = 0;

    FreeConsole();
    for (unsigned long i = 0; i < count; i++) {
        fill_in(ending_line, endings[i].mode, FIRST_CODE + i);
        if (ends(ending_line, "Finished - ENDINGS", endings[i].stays, FIRST_CODE + i)) {
            checks |= endings[i].check;
        } else {
            failed |= endings[i].check;
        }
    }
    fill_in(asked_line, 'k', FIRST_CODE + count);
    if (ends(asked_line, "Finished - Closes When It Ends", 0, FIRST_CODE + count)) {
        checks |= APP_DOS_ENDINGS_WINDOW_ASKED;
    }
    ExitProcess(APP_CHECKS_STATUS(checks & ~failed));
}
