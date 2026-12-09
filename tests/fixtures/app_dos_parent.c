/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A console program that starts the DOS programs on C:, as Windows 95's
 * Q101DCOC did: each runs in the DOS host from C:\WINDOWS\SYSTEM, in this
 * program's own console, whose title it leaves alone, and its exit code
 * comes back, 7 for HELLO.COM and 8 for HELLO.EXE (W1 §8; ADR-273). It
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
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleA(char *lpConsoleTitle,
                                                               unsigned long nSize);

#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 30000UL
#define CHILD_FAILED 0xFFFFFFFFUL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The program on C: run to its end; its exit code. */
static unsigned long run(const char *command)
{
    static char line[64];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    unsigned long at = 0;
    int ok;

    while (command[at] != '\0' && at + 1 < sizeof(line)) {
        line[at] = command[at];
        at++;
    }
    line[at] = '\0';
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return CHILD_FAILED;
    }
    CALL(ok = WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0);
    if (ok) {
        CALL(GetExitCodeProcess(process.hProcess, &code));
    }
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return code;
}

void mainCRTStartup(void)
{
    char before[32];
    char after[32];
    unsigned long checks = 0;

    /* GetConsoleTitleA leaves no room for a terminator: one is kept back. */
    app_fill(before, 0, sizeof(before));
    app_fill(after, 0, sizeof(after));
    CALL(GetConsoleTitleA(before, sizeof(before) - 1));
    if (run("C:\\DOS\\HELLO.COM") == 7) {
        checks |= APP_DOS_PARENT_COM;
    }
    if (run("C:\\DOS\\HELLO.EXE") == 8) {
        checks |= APP_DOS_PARENT_MZ;
    }
    CALL(GetConsoleTitleA(after, sizeof(after) - 1));
    if (app_text_equal(after, before) && app_text_equal(after, "APP")) {
        checks |= APP_DOS_PARENT_TITLE;
    }
    if (stack_balanced) {
        checks |= APP_DOS_PARENT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
