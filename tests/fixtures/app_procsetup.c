/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The process set-up program: what a C runtime asks of KERNEL32 before main,
 * with Windows 95's answers from Q53GAME. The pseudo-handles and closing one,
 * DuplicateHandle of each and of a value that names nothing, SetHandleCount's
 * cap, SetErrorMode and SetUnhandledExceptionFilter answering what they were
 * given before, GetCommandLineW as the command line in UTF-16, and
 * OutputDebugStringA leaving the last error alone. A real handle to its own
 * process is one it can wait on and ask for an exit code, as Q54PROC's
 * running child's handle was, until it is closed. It reports what it found
 * in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) void *__stdcall GetCurrentThread(void);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle, void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned int __stdcall SetHandleCount(unsigned int uNumber);
__declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int uMode);
__declspec(dllimport) void *__stdcall SetUnhandledExceptionFilter(void *lpFilter);
__declspec(dllimport) void __stdcall OutputDebugStringA(const char *lpOutputString);
__declspec(dllimport) int __stdcall Beep(unsigned long dwFreq, unsigned long dwDuration);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned short *__stdcall GetCommandLineW(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define DUPLICATE_SAME_ACCESS 0x00000002
#define ERROR_INVALID_HANDLE 6
#define STILL_ACTIVE 0x103
#define WAIT_TIMEOUT 0x102
#define WAIT_FAILED 0xFFFFFFFFUL
#define SEM_FAILCRITICALERRORS 0x0001
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int pseudo_right(void)
{
    void *process;
    void *thread;
    int closed;

    CALL(process = GetCurrentProcess());
    CALL(thread = GetCurrentThread());
    SetLastError(KEPT);
    CALL(closed = CloseHandle(process));

    return (unsigned long) process == 0x7FFFFFFFUL && (unsigned long) thread == 0xFFFFFFFEUL &&
           closed && GetLastError() == KEPT;
}

static int duplicate_right(void)
{
    void *process = GetCurrentProcess();
    void *real_process = 0;
    void *real_thread = 0;
    unsigned long code = 0;
    int answer;
    int right;

    SetLastError(KEPT);
    CALL(answer = DuplicateHandle(process, process, process, &real_process, 0, 0,
                                  DUPLICATE_SAME_ACCESS));
    right = answer && real_process != 0 && real_process != process && GetLastError() == KEPT;
    CALL(answer = DuplicateHandle(process, GetCurrentThread(), process, &real_thread, 0, 0,
                                  DUPLICATE_SAME_ACCESS));
    right = right && answer && real_thread != 0 && real_thread != GetCurrentThread();
    CALL(answer = GetExitCodeThread(real_thread, &code));
    right = right && answer && code == STILL_ACTIVE;
    CALL(right = right && CloseHandle(real_thread) && CloseHandle(real_process));
    CALL(answer = DuplicateHandle(process, (void *) 0x7777, process, &real_thread, 0, 0,
                                  DUPLICATE_SAME_ACCESS));

    return right && !answer && GetLastError() == ERROR_INVALID_HANDLE;
}

/* Q54PROC running and closed: 258 at 0 and after a while, STILL_ACTIVE, then 6. */
static int process_wait_right(void)
{
    void *process = GetCurrentProcess();
    void *real = 0;
    unsigned long code = 0;
    unsigned long waited;
    unsigned long later;
    int answer;
    int right;

    CALL(answer = DuplicateHandle(process, process, process, &real, 0, 0, DUPLICATE_SAME_ACCESS));
    SetLastError(KEPT);
    CALL(waited = WaitForSingleObject(real, 0));
    CALL(later = WaitForSingleObject(real, 20));
    right = answer && waited == WAIT_TIMEOUT && later == WAIT_TIMEOUT && GetLastError() == KEPT;
    CALL(answer = GetExitCodeProcess(real, &code));
    right = right && answer && code == STILL_ACTIVE;
    CALL(right = right && CloseHandle(real));
    CALL(waited = WaitForSingleObject(real, 0));

    return right && waited == WAIT_FAILED && GetLastError() == ERROR_INVALID_HANDLE;
}

static int command_line_right(void)
{
    const char *narrow = GetCommandLineA();
    const unsigned short *wide;
    unsigned long i;

    CALL(wide = GetCommandLineW());
    if (wide == 0) {
        return 0;
    }
    for (i = 0; narrow[i] != '\0'; i++) {
        if (wide[i] != (unsigned char) narrow[i]) {
            return 0;
        }
    }

    return wide[i] == 0 && i > 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (pseudo_right()) {
        checks |= APP_PROCSETUP_PSEUDO;
    }
    if (duplicate_right()) {
        checks |= APP_PROCSETUP_DUPLICATE;
    }
    if (process_wait_right()) {
        checks |= APP_PROCSETUP_PROCESS_WAIT;
    }

    /* Q53GAME handlecount: 20, 255, 300 capped to 256, and 0. */
    {
        unsigned int c20;
        unsigned int c255;
        unsigned int c300;
        unsigned int c0;

        CALL(c20 = SetHandleCount(20));
        CALL(c255 = SetHandleCount(255));
        CALL(c300 = SetHandleCount(300));
        CALL(c0 = SetHandleCount(0));
        if (c20 == 20 && c255 == 255 && c300 == 256 && c0 == 0) {
            checks |= APP_PROCSETUP_HANDLE_COUNT;
        }
    }

    /* Q53GAME errmode and filter: each answers what it was given before. */
    {
        unsigned int first;
        unsigned int second;
        void *filter_first;
        void *filter_second;

        CALL(first = SetErrorMode(SEM_FAILCRITICALERRORS));
        CALL(second = SetErrorMode(first));
        CALL(filter_first = SetUnhandledExceptionFilter((void *) mainCRTStartup));
        CALL(filter_second = SetUnhandledExceptionFilter(filter_first));
        if (first == 0 && second == SEM_FAILCRITICALERRORS && filter_first == 0 &&
            filter_second == (void *) mainCRTStartup) {
            checks |= APP_PROCSETUP_MODES;
        }
    }

    if (command_line_right()) {
        checks |= APP_PROCSETUP_COMMAND_LINE_W;
    }

    {
        int beeped;

        SetLastError(KEPT);
        CALL(OutputDebugStringA("procsetup\r\n"));
        CALL(beeped = Beep(440, 10));
        if (GetLastError() == KEPT && beeped) {
            checks |= APP_PROCSETUP_DEBUG_STRING;
        }
    }

    if (stack_balanced) {
        checks |= APP_PROCSETUP_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
