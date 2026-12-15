/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The window of a DOS program Windows 95 knows by its file's name (D2, W5
 * and W6; ADR-319). With no console, as a windowed program has none, this
 * program starts copies of KNOWN.EXE under names the disk's APPS.INF lists.
 * A known program's window carries the title APPS.INF gives it while the
 * program runs, and "Finished - " and that title once it has ended; the same
 * name without the other file its entry asks for is titled by its name, as
 * any program is. A program that sets the application's title has it after
 * the window's own, " - " between them, as D1TITLE's window was titled
 * "D1TITLE - D1 TITLE SET", and having drawn nothing its window goes when it
 * ends; one that empties its title again leaves the window's own alone, as
 * a program's window is titled at its start, when its title is empty
 * (PROVISIONAL: Windows 95 was not measured emptying it again). It reports
 * in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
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
/*
 * A window is looked for every 20 ms for 20 s: each program waits 55 BIOS
 * ticks, three seconds, with each title it gives its window, so every title
 * is there to be read many times over.
 */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *titled(const char *title)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", title));
        if (window != 0 && IsWindowVisible(window)) {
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

/*
 * @p line's window is titled @p running while the program runs, then
 * @p then if given. With @p finished, the same window carries that title
 * once the program has ended, its process alive until the window is closed;
 * without, the program drew nothing and the window goes with it. Either way
 * it ends with 0.
 */
static int shows(char *line, const char *running, const char *then, const char *finished)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 1;
    void *window;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(right = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!right) {
        return 0;
    }
    window = titled(running);
    right = window != 0;
    if (right && then != 0) {
        right = titled(then) == window;
    }
    if (right && finished != 0) {
        int ok;

        right = titled(finished) == window;
        CALL(right = right && GetExitCodeProcess(process.hProcess, &code) &&
                     code == STILL_ACTIVE);
        CALL(ok = PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0));
        right = right && ok;
    }
    right = WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 && right;
    right = right && gone(window);
    CALL(right = right && GetExitCodeProcess(process.hProcess, &code) && code == 0);
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return right;
}

static char known[] = "C:\\APPS\\A1\\TITLED.EXE /W:55";
static char alone[] = "C:\\APPS\\A2\\NEEDS.EXE /W:55";
static char known_set[] = "C:\\APPS\\A1\\TITLED.EXE /T:SET /W:55 /O:C:\\APPS\\T1.TXT";
static char alone_set[] = "C:\\APPS\\A2\\NEEDS.EXE /T:SET /W:55 /O:C:\\APPS\\T2.TXT";
static char known_emptied[] = "C:\\APPS\\A1\\TITLED.EXE /T:SET /W:55 /E:55 /O:C:\\APPS\\T3.TXT";

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(FreeConsole());
    CALL(SetCurrentDirectoryA("C:\\APPS"));
    if (shows(known, "A Known Program", 0, "Finished - A Known Program")) {
        checks |= APP_DOS_KNOWN_WINDOW_TITLED;
    }
    if (shows(alone, "NEEDS", 0, "Finished - NEEDS")) {
        checks |= APP_DOS_KNOWN_WINDOW_ALONE;
    }
    if (shows(known_set, "A Known Program - SET", 0, 0)) {
        checks |= APP_DOS_KNOWN_WINDOW_RETITLED;
    }
    if (shows(alone_set, "NEEDS - SET", 0, 0)) {
        checks |= APP_DOS_KNOWN_WINDOW_NAME_RETITLED;
    }
    if (shows(known_emptied, "A Known Program - SET", "A Known Program", 0)) {
        checks |= APP_DOS_KNOWN_WINDOW_EMPTIED;
    }
    if (stack_balanced) {
        checks |= APP_DOS_KNOWN_WINDOW_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
