/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The control event program: Ctrl+C and Ctrl+Break sent to its console with
 * GenerateConsoleCtrlEvent, heard by its handlers on a thread of their own,
 * the newest first, until one takes the event; a child with no handler
 * ended by the event, and one that ignores Ctrl+C left running. Each child
 * reports through its exit code, and the program in its exit status
 * (ADR-029).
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

__declspec(dllimport) int __stdcall SetConsoleCtrlHandler(void *HandlerRoutine, int Add);
__declspec(dllimport) int __stdcall GenerateConsoleCtrlEvent(unsigned long dwCtrlEvent,
                                                             unsigned long dwProcessGroupId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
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
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define CTRL_C_EVENT 0UL
#define CTRL_BREAK_EVENT 1UL
#define WAIT_OBJECT_0 0UL
#define INFINITE 0xFFFFFFFFUL
#define ERROR_INVALID_PARAMETER 87
#define DEFAULT_EXIT 0xC000013AUL
#define IGNORED_EXIT 0x55UL

/* The children, by the character after "/child ". */
#define CHILD_PLAIN '1'
#define CHILD_IGNORES '2'

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static void *heard;
static unsigned long main_thread;
static volatile unsigned long taken_event = 99;
static volatile unsigned long taken_thread;
static volatile unsigned long declined;
static volatile unsigned long order_right;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The first handler added: it takes every event, after the declining one if that came first. */
static int __stdcall take_event(unsigned long event)
{
    taken_event = event;
    taken_thread = GetCurrentThreadId();
    order_right = declined;
    SetEvent(heard);

    return 1;
}

/* The second: it lets each event go on to the one before it. */
static int __stdcall decline_event(unsigned long event)
{
    (void) event;
    declined = 1;

    return 0;
}

static char child_part(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c' && line[2] == 'h' && line[3] == 'i' &&
            line[4] == 'l' && line[5] == 'd' && line[6] == ' ') {
            return line[7];
        }
    }

    return 0;
}

/* The children say they are ready on an event named after them, then wait to be reached. */
static void child(char part)
{
    void *ready = CreateEventA(0, 1, 0, part == CHILD_PLAIN ? "CTRL1" : "CTRL2");

    if (part == CHILD_IGNORES) {
        SetConsoleCtrlHandler(0, 1);
    }
    SetEvent(ready);
    if (part == CHILD_IGNORES) {
        Sleep(300);
        ExitProcess(IGNORED_EXIT);
    }
    Sleep(INFINITE);
}

static int start_child(char part, PROCESS_INFORMATION *process)
{
    static char line[] = "\"C:\\APP.EXE\" /child ?";
    STARTUPINFOA startup;
    unsigned long i;
    int ok;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    line[sizeof(line) - 2] = part;
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, process));

    return ok;
}

/* The child's end, once it has said it is ready and the event has been sent to it alone. */
static unsigned long child_ends_with(char part, unsigned long event)
{
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *ready;
    int ok;

    CALL(ready = CreateEventA(0, 1, 0, part == CHILD_PLAIN ? "CTRL1" : "CTRL2"));
    if (ready == 0 || !start_child(part, &process)) {
        return 0;
    }
    CALL(WaitForSingleObject(ready, INFINITE));
    CALL(ok = GenerateConsoleCtrlEvent(event, process.dwProcessId));
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(ok = ok && GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));
    CALL(CloseHandle(ready));

    return ok ? code : 0;
}

/* Ctrl+C to the program itself: its handler hears it, on another thread. */
static int handler_right(void)
{
    unsigned long waited;
    int ok;
    int right;

    CALL(right = SetConsoleCtrlHandler((void *) take_event, 1));
    SetLastError(0xF00DUL);
    CALL(ok = GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0));
    right = right && ok && GetLastError() == 0xF00DUL;
    CALL(waited = WaitForSingleObject(heard, 3000));

    return right && waited == WAIT_OBJECT_0 && taken_event == CTRL_C_EVENT &&
           taken_thread != main_thread && taken_thread != 0;
}

/* Ctrl+Break: the newest handler first, which declines, then the first, which takes it. */
static int order_right_check(void)
{
    unsigned long waited;
    int right;

    CALL(right = SetConsoleCtrlHandler((void *) decline_event, 1));
    taken_event = 99;
    order_right = 0;
    declined = 0;
    CALL(right = right && GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, 0));
    CALL(waited = WaitForSingleObject(heard, 3000));

    return right && waited == WAIT_OBJECT_0 && taken_event == CTRL_BREAK_EVENT && order_right;
}

static int bad_right(void)
{
    int ok;

    CALL(ok = GenerateConsoleCtrlEvent(7, 0));

    return !ok && GetLastError() == ERROR_INVALID_PARAMETER;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    char part = child_part();

    if (part != 0) {
        child(part);
    }
    main_thread = GetCurrentThreadId();
    CALL(heard = CreateEventA(0, 0, 0, 0));
    if (handler_right()) {
        checks |= APP_CONSOLE_CTRL_HANDLER;
    }
    if (order_right_check()) {
        checks |= APP_CONSOLE_CTRL_ORDER;
    }
    if (child_ends_with(CHILD_PLAIN, CTRL_C_EVENT) == DEFAULT_EXIT) {
        checks |= APP_CONSOLE_CTRL_DEFAULT;
    }
    if (child_ends_with(CHILD_IGNORES, CTRL_C_EVENT) == IGNORED_EXIT) {
        checks |= APP_CONSOLE_CTRL_IGNORED;
    }
    if (bad_right()) {
        checks |= APP_CONSOLE_CTRL_BAD;
    }
    if (stack_balanced) {
        checks |= APP_CONSOLE_CTRL_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
