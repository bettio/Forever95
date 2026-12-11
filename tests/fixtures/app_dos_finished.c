/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program's own window, as Windows 95 keeps it (W1 §8, Q101DCON,
 * Q102RED; ADR-273). With no console, as a windowed program has none, this
 * program starts C:\DOS\HELLO.COM plainly, with CREATE_NEW_CONSOLE, with
 * DETACHED_PROCESS, hidden, and through ShellExecuteA as the Run box does,
 * and C:\DOS\HELLO.EXE plainly. Each time a window titled "Finished - HELLO"
 * stays once HELLO has ended, its program alive, its exit code 259, until the
 * window is closed; then the program ends with HELLO's code, 7 or 8, and the
 * window goes. C:\DOS\NOOUT.COM, which draws nothing, ends by itself with its
 * 5 and leaves no window, as D1's NOOUT programs did (D1WIN; ADR-307). It
 * reports in its exit status (ADR-029).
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
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                    const char *lpFile, const char *lpParameters,
                                                    const char *lpDirectory, int nShowCmd);

#define CREATE_NEW_CONSOLE 0x00000010UL
#define DETACHED_PROCESS 0x00000008UL
#define STARTF_USESHOWWINDOW 0x00000001UL
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
#define WAIT_TIMEOUT 0x102UL
#define HELLO_CODE 7UL
#define MZ_CODE 8UL
#define NOOUT_CODE 5UL
#define FINISHED_TITLE "Finished - HELLO"
/* How long HELLO may take to finish, or its window to go: 10 s, in steps of 50 ms. */
#define TRIES 200UL
#define STEP 50UL
#define LINGER_WAIT 500UL
#define END_WAIT 10000UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The finished window, once HELLO has ended in it; visible or not, as asked. */
static void *finished_window(int visible)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", FINISHED_TITLE));
        if (window != 0 && (IsWindowVisible(window) != 0) == visible) {
            return window;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

static int gone(void *window)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (!IsWindow(window)) {
            return 1;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

/* Closed at its user's word, as its close box does. */
static int closed(void *window)
{
    int ok;

    CALL(ok = PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0));

    return ok && gone(window);
}

static char hello_com[] = "C:\\DOS\\HELLO.COM";
static char hello_exe[] = "C:\\DOS\\HELLO.EXE";
static char no_output[] = "C:\\DOS\\NOOUT.COM";

/* NOOUT.COM ended by itself with its own code, and no window left titled for it. */
static int ends_unseen(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *window;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(right = CreateProcessA(0, no_output, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!right) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0;
    CALL(right = right && GetExitCodeProcess(process.hProcess, &code) && code == NOOUT_CODE);
    CALL(window = FindWindowA("tty", "Finished - NOOUT"));
    right = right && window == 0;
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return right;
}

/* @p line started with @p flags, shown as @p show: its window finished, then closed, then @p expected. */
static int finishes(char *line, unsigned long flags, int show, unsigned long expected)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *window;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = (unsigned short) show;
    CALL(right = CreateProcessA(0, line, 0, 0, 0, flags, 0, 0, &startup, &process));
    if (!right) {
        return 0;
    }
    window = finished_window(show != SW_HIDE);
    CALL(right = window != 0 && GetExitCodeProcess(process.hProcess, &code) &&
                 code == STILL_ACTIVE);
    right = right && WaitForSingleObject(process.hProcess, LINGER_WAIT) == WAIT_TIMEOUT;
    right = right && closed(window) &&
            WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0;
    CALL(right = right && GetExitCodeProcess(process.hProcess, &code) && code == expected);
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *started;
    void *window;

    CALL(FreeConsole());
    if (finishes(hello_com, 0, SW_SHOWNORMAL, HELLO_CODE)) {
        checks |= APP_DOS_FINISHED_PLAIN;
    }
    if (finishes(hello_com, CREATE_NEW_CONSOLE, SW_SHOWNORMAL, HELLO_CODE)) {
        checks |= APP_DOS_FINISHED_NEW_CONSOLE;
    }
    if (finishes(hello_com, DETACHED_PROCESS, SW_SHOWNORMAL, HELLO_CODE)) {
        checks |= APP_DOS_FINISHED_DETACHED;
    }
    if (finishes(hello_com, 0, SW_HIDE, HELLO_CODE)) {
        checks |= APP_DOS_FINISHED_HIDDEN;
    }
    if (finishes(hello_exe, 0, SW_SHOWNORMAL, MZ_CODE)) {
        checks |= APP_DOS_FINISHED_MZ;
    }
    if (ends_unseen()) {
        checks |= APP_DOS_FINISHED_UNSEEN;
    }
    CALL(started = ShellExecuteA(0, "open", "C:\\DOS\\HELLO.COM", 0, 0, SW_SHOWNORMAL));
    window = (unsigned long) started > 32 ? finished_window(1) : 0;
    if (window != 0 && closed(window)) {
        checks |= APP_DOS_FINISHED_SHELL;
    }
    if (stack_balanced) {
        checks |= APP_DOS_FINISHED_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
