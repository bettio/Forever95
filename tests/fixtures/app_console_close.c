/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A console's window closed while its program runs (ADR-272). With no
 * console of its own, as a windowed program has none, the program starts
 * two console programs, each in a window of its own. The one with a control
 * handler hears CTRL_CLOSE_EVENT when its window's close box is chosen, and
 * ends from its handler with its own code, and its window goes a moment
 * after it, closed by the program that shows it (ADR-322); the one without
 * runs on, as Windows 95's did (Q65RISK close_live), until it is told to
 * end, with its own code too. Each child reports through its exit code, and
 * the program in its exit status (ADR-029).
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
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall SetConsoleCtrlHandler(int(__stdcall *HandlerRoutine)(
                                                              unsigned long dwCtrlType),
                                                          int Add);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall ResetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define CTRL_CLOSE_EVENT 2UL
#define WM_CLOSE 0x0010U
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WAIT_OBJECT_0 0UL
#define WAIT_TIMEOUT 0x102UL
#define INFINITE 0xFFFFFFFFUL
#define CHILD_FAILED 0xFFFFFFFFUL
/* The children's own codes: closed from its handler, told to end, or waited too long. */
#define CODE_CLOSED 0x42UL
#define CODE_TOLD 0x43UL
#define CODE_WAITED 0x44UL
/* A child waits this long to be closed or told; its window this long to be made. */
#define CHILD_WAIT 30000UL
#define WINDOW_TRIES 100UL
#define WINDOW_STEP 50UL
/* Windows 95's child still ran 1.5 s after its window's close (Q65RISK close_after). */
#define RUNS_ON_WAIT 1500UL
#define CLOSE_WAIT 10000UL

#define READY_EVENT "CONSOLE_CLOSE_READY"
#define END_EVENT "CONSOLE_CLOSE_END"

/* The children, by the character after "/child ". */
#define CHILD_HEARS '1'
#define CHILD_RUNS_ON '2'

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Where @p text starts on the command line, or NULL. */
static const char *find(const char *text)
{
    for (const char *line = GetCommandLineA(); *line != '\0'; line++) {
        unsigned long at = 0;

        while (text[at] != '\0' && line[at] == text[at]) {
            at++;
        }
        if (text[at] == '\0') {
            return line;
        }
    }

    return 0;
}

static int __stdcall on_close(unsigned long event)
{
    if (event == CTRL_CLOSE_EVENT) {
        ExitProcess(CODE_CLOSED);
    }

    return 0;
}

/* A child waits to be told to end; the one that hears its close says when it listens. */
static void child(char part)
{
    void *end = CreateEventA(0, 1, 0, END_EVENT);
    void *ready;

    if (part == CHILD_HEARS) {
        SetConsoleCtrlHandler(on_close, 1);
        ready = CreateEventA(0, 1, 0, READY_EVENT);
        SetEvent(ready);
    }
    ExitProcess(end != 0 && WaitForSingleObject(end, CHILD_WAIT) == WAIT_OBJECT_0 ? CODE_TOLD
                                                                                : CODE_WAITED);
}

/* The console's window, titled after the program, once its view has made it. */
static void *console_window(void)
{
    for (unsigned long tries = 0; tries < WINDOW_TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", "APP"));
        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        CALL(Sleep(WINDOW_STEP));
    }

    return 0;
}

/* Whether @p window went: a console's goes a moment after its last program has. */
static int gone(void *window)
{
    for (unsigned long tries = 0; tries < WINDOW_TRIES; tries++) {
        int there;

        CALL(there = IsWindow(window));
        if (!there) {
            return 1;
        }
        CALL(Sleep(WINDOW_STEP));
    }

    return 0;
}

static int start(char part, PROCESS_INFORMATION *process)
{
    static char line[] = "\"C:\\APP.EXE\" /child ?";
    STARTUPINFOA startup;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    line[sizeof(line) - 2] = part;
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, process));

    return ok;
}

/* The child's code once it has ended, after @p wait, or CHILD_FAILED. */
static unsigned long ended(PROCESS_INFORMATION *process, unsigned long wait)
{
    unsigned long code = CHILD_FAILED;
    int ok;

    CALL(ok = WaitForSingleObject(process->hProcess, wait) == WAIT_OBJECT_0);
    if (ok) {
        CALL(GetExitCodeProcess(process->hProcess, &code));
    }

    return code;
}

static void reap(PROCESS_INFORMATION *process)
{
    CALL(WaitForSingleObject(process->hProcess, INFINITE));
    CALL(CloseHandle(process->hThread));
    CALL(CloseHandle(process->hProcess));
}

void mainCRTStartup(void)
{
    const char *child_at = find("/child ");
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    void *ready;
    void *end;
    void *window;

    if (child_at != 0) {
        child(child_at[7]);
    }
    CALL(end = CreateEventA(0, 1, 0, END_EVENT));
    CALL(ready = CreateEventA(0, 1, 0, READY_EVENT));
    CALL(FreeConsole());

    /* The close box, as its user chooses it: WM_SYSCOMMAND's SC_CLOSE, then WM_CLOSE. */
    if (start(CHILD_HEARS, &process)) {
        int heard;

        window = console_window();
        heard = window != 0 && WaitForSingleObject(ready, CLOSE_WAIT) == WAIT_OBJECT_0 &&
                PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) &&
                ended(&process, CLOSE_WAIT) == CODE_CLOSED;
        CALL(SetEvent(end));
        reap(&process);
        /* Its window is gone before the next child's is looked for, by the same title. */
        if (heard && gone(window)) {
            checks |= APP_CONSOLE_CLOSE_HEARD;
        }
    }

    /* WM_CLOSE posted, as Q65RISK posted it, to a program that has no handler. */
    CALL(ResetEvent(end));
    if (start(CHILD_RUNS_ON, &process)) {
        window = console_window();
        if (window != 0 && PostMessageA(window, WM_CLOSE, 0, 0) &&
            WaitForSingleObject(process.hProcess, RUNS_ON_WAIT) == WAIT_TIMEOUT) {
            CALL(SetEvent(end));
            if (ended(&process, CLOSE_WAIT) == CODE_TOLD) {
                checks |= APP_CONSOLE_CLOSE_RUNS_ON;
            }
        }
        CALL(SetEvent(end));
        reap(&process);
    }
    if (stack_balanced) {
        checks |= APP_CONSOLE_CLOSE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
