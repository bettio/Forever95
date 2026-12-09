/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * How a process got its console, as the private call 0xF02C answers it
 * (ADR-272): the program's own console at its start; a child's shared with
 * it, one of the child's own with CREATE_NEW_CONSOLE, and none with
 * DETACHED_PROCESS until AllocConsole makes it one; none once the program
 * frees its own, and its own again from AllocConsole. Started with "window"
 * after "--", its console has a window, and so has every console made with
 * AllocConsole, as their answers say. Each child reports through its exit
 * code, and the program in its exit status (ADR-029).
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

__declspec(dllimport) int __stdcall AllocConsole(void);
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

#define SYSCALL_CONSOLE_ORIGIN 0xF02CUL
#define ORIGIN_NONE 0UL
#define ORIGIN_PARENT 1UL
#define ORIGIN_OWN 2UL
#define ORIGIN_WINDOW 0x100UL
#define DETACHED_PROCESS 0x00000008UL
#define CREATE_NEW_CONSOLE 0x00000010UL
#define INFINITE 0xFFFFFFFFUL
#define CHILD_FAILED 0xFFFFFFFFUL

/* The children, by the character after "/child ". */
#define CHILD_ASKS '1'
#define CHILD_ALLOCATES '2'

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long origin(void)
{
    unsigned long answer = SYSCALL_CONSOLE_ORIGIN;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : : "ecx", "edx", "memory", "cc");

    return answer;
}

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

/* A child asks, and AllocConsole's child asks again once it has one. */
static void child(char part)
{
    unsigned long before = origin();
    int made;

    if (part == CHILD_ASKS) {
        ExitProcess(before);
    }
    CALL(made = AllocConsole());
    ExitProcess(made && stack_balanced ? (before << 16) | origin() : CHILD_FAILED);
}

/* A child started with @p flags; what it ended with. */
static unsigned long run_child(char part, unsigned long flags)
{
    static char line[] = "\"C:\\APP.EXE\" /child ?";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    line[sizeof(line) - 2] = part;
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, flags, 0, 0, &startup, &process));
    if (!ok) {
        return CHILD_FAILED;
    }
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(ok = GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return ok ? code : CHILD_FAILED;
}

void mainCRTStartup(void)
{
    const char *child_at = find("/child ");
    unsigned long window = find(" window") != 0 ? ORIGIN_WINDOW : 0;
    unsigned long checks = 0;
    int ok;

    if (child_at != 0) {
        child(child_at[7]);
    }
    if (origin() == (ORIGIN_OWN | window)) {
        checks |= APP_ORIGIN_START;
    }
    if (run_child(CHILD_ASKS, 0) == (ORIGIN_PARENT | window)) {
        checks |= APP_ORIGIN_SHARED;
    }
    /* A child's console of its own has no window yet. */
    if (run_child(CHILD_ASKS, CREATE_NEW_CONSOLE) == ORIGIN_OWN) {
        checks |= APP_ORIGIN_OWN;
    }
    if (run_child(CHILD_ALLOCATES, DETACHED_PROCESS) ==
        ((ORIGIN_NONE << 16) | ORIGIN_OWN | window)) {
        checks |= APP_ORIGIN_DETACHED;
    }
    CALL(ok = FreeConsole());
    if (ok && origin() == ORIGIN_NONE) {
        checks |= APP_ORIGIN_FREED;
    }
    CALL(ok = AllocConsole());
    if (ok && origin() == (ORIGIN_OWN | window)) {
        checks |= APP_ORIGIN_ALLOCATED;
    }
    if (stack_balanced) {
        checks |= APP_ORIGIN_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
