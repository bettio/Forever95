/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The killed holder's program (ADR-191): over the toy server, which opens
 * \HOLD.INI and never answers a read of it, a child reads that file through
 * the profile calls and waits for good, holding their lock. Once the server
 * says it holds the read, this program ends the child, and its own profile
 * call is answered: the lock went with the child, and the server is told
 * the close of what the child had open. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow, cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput, *hStdOutput, *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
    const char *lpAppName, const char *lpKeyName, const char *lpDefault, char *lpReturnedString,
    unsigned long nSize, const char *lpFileName);

#define INFINITE 0xFFFFFFFFUL
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define SENTINEL 0xDEADUL

static unsigned long before_call;
static int stack_balanced = 1;
static char text[16];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int is_child(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c') {
            return 1;
        }
    }
    return 0;
}

/* The toy server says it holds a read once \HOLDING is there, for 5 s at most. */
static int server_holds(void)
{
    unsigned long attributes = INVALID_FILE_ATTRIBUTES;

    for (int i = 0; i < 500 && attributes == INVALID_FILE_ATTRIBUTES; i++) {
        CALL(attributes = GetFileAttributesA("C:\\HOLDING"));
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            Sleep(10);
        }
    }

    return attributes != INVALID_FILE_ATTRIBUTES;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /child";
    unsigned long got;
    int right;

    if (is_child()) {
        GetPrivateProfileStringA("s", "k", "d", text, sizeof(text), "C:\\HOLD.INI");
        ExitProcess(9);
    }

    for (unsigned int i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(right = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started));
    if (right && server_holds()) {
        checks |= APP_PROFILE_KILLED_HELD;
    }
    if (right) {
        CALL(TerminateProcess(started.hProcess, 1));
        CALL(WaitForSingleObject(started.hProcess, INFINITE));
        CloseHandle(started.hThread);
        CloseHandle(started.hProcess);
    }

    SetLastError(SENTINEL);
    CALL(got = GetPrivateProfileStringA("s", "k", "d", text, sizeof(text), "C:\\OTHER.INI"));
    if (got == 1 && text[0] == 'd' && text[1] == '\0' && GetLastError() == SENTINEL) {
        checks |= APP_PROFILE_KILLED_AFTER;
    }
    if (stack_balanced) {
        checks |= APP_PROFILE_KILLED_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
