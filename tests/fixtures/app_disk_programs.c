/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Programs started from their files on C: (ADR-200), on the programs disk:
 * KID.EXE in each place a name is looked for, DKID.EXE with its DLL beside
 * it, and a text file named as a program. Each child says by its end whether
 * GetModuleFileNameA named it as Windows 95 would (Q73NAME): its full path,
 * in capitals.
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
__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define OPEN_EXISTING 3UL
#define INFINITE 0xFFFFFFFFUL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_SHARING_VIOLATION 32UL
#define ERROR_BAD_EXE_FORMAT 193UL

/* What KID.EXE and DKID.EXE end with. */
#define NAMED_RIGHT 0x61UL
#define LIBRARY_FOUND 0x62UL
#define WAITED 0x63UL
#define NOT_STARTED 0xFFFFFFFFUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char line[200];

/* A child started and waited for: its exit code, or NOT_STARTED with the last error kept. */
static unsigned long run(const char *application, const char *command)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = NOT_STARTED;
    unsigned long i;
    int ok;

    for (i = 0; command[i] != '\0' && i + 1 < sizeof(line); i++) {
        line[i] = command[i];
    }
    line[i] = '\0';
    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(application, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return NOT_STARTED;
    }
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return code;
}

/* By its full path, in either case: named in capitals all the same (Q73NAME p_lower). */
static int check_full(void)
{
    return run(0, "C:\\PROG\\KID.EXE C:\\PROG\\KID.EXE") == NAMED_RIGHT &&
           run(0, "c:\\prog\\kid.exe C:\\PROG\\KID.EXE") == NAMED_RIGHT;
}

/* Q54PROC relative: a path made full against the current directory. */
static int check_relative(void)
{
    CALL(SetCurrentDirectoryA("C:\\"));

    return run(0, "PROG\\KID.EXE C:\\PROG\\KID.EXE") == NAMED_RIGHT;
}

/*
 * Q73LOAD cmd and winexec: a bare name, ".EXE" added, looked for in the
 * caller's program's directory (C:\, the boot's program's), the current
 * directory, SYSTEM, WINDOWS and PATH.
 */
static int check_search(void)
{
    unsigned int started;
    int right;

    CALL(SetCurrentDirectoryA("C:\\CWD"));
    right = run(0, "ROOTKID C:\\ROOTKID.EXE") == NAMED_RIGHT &&
            run(0, "CWDKID C:\\CWD\\CWDKID.EXE") == NAMED_RIGHT &&
            run(0, "SYSKID C:\\WINDOWS\\SYSTEM\\SYSKID.EXE") == NAMED_RIGHT &&
            run(0, "WINKID C:\\WINDOWS\\WINKID.EXE") == NAMED_RIGHT;
    CALL(SetEnvironmentVariableA("PATH", "C:\\PATHDIR"));
    right = right && run(0, "PATHKID C:\\PATHDIR\\PATHKID.EXE") == NAMED_RIGHT;
    CALL(started = WinExec("SYSKID C:\\WINDOWS\\SYSTEM\\SYSKID.EXE", 1));

    return right && started > 31;
}

/* Q73LOAD app: a bare application name is looked for in the current directory alone. */
static int check_application_name(void)
{
    unsigned long code;

    CALL(SetCurrentDirectoryA("C:\\CWD"));
    if (run("CWDKID.EXE", "CWDKID C:\\CWD\\CWDKID.EXE") != NAMED_RIGHT) {
        return 0;
    }
    SetLastError(0);
    code = run("SYSKID.EXE", "SYSKID x");

    return code == NOT_STARTED && GetLastError() == ERROR_FILE_NOT_FOUND;
}

/* Q73LOAD implicit: a DLL beside its program, which the caller's places do not hold. */
static int check_library(void)
{
    CALL(SetCurrentDirectoryA("C:\\"));

    return run(0, "C:\\PROG\\DKID.EXE") == LIBRARY_FOUND;
}

/* Q54PROC rev: a file that is no program is 193; one not there 2. */
static int check_refused(void)
{
    unsigned long code;
    unsigned long error;

    SetLastError(0);
    code = run(0, "C:\\PROG\\TEXT.EXE");
    error = GetLastError();
    if (code != NOT_STARTED || error != ERROR_BAD_EXE_FORMAT) {
        return 0;
    }
    SetLastError(0);
    code = run(0, "C:\\PROG\\NONE.EXE");

    return code == NOT_STARTED && GetLastError() == ERROR_FILE_NOT_FOUND;
}

/*
 * Q70FIO busy: while a program runs its file is held open for reading,
 * shared for reading: deleted 5, opened to write 32, read by another; once
 * its wait returns, it can be deleted.
 */
static int check_busy(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long i;
    void *go;
    void *other;
    int right;
    int ok;

    CALL(go = CreateEventA(0, 1, 0, "DISKGO"));
    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    for (i = 0; "C:\\PROG\\KID.EXE /wait"[i] != '\0'; i++) {
        line[i] = "C:\\PROG\\KID.EXE /wait"[i];
    }
    line[i] = '\0';
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok || go == 0) {
        return 0;
    }

    SetLastError(0);
    CALL(right = !DeleteFileA("C:\\PROG\\KID.EXE") && GetLastError() == ERROR_ACCESS_DENIED);
    SetLastError(0);
    CALL(other = CreateFileA("C:\\PROG\\KID.EXE", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             0, OPEN_EXISTING, 0, 0));
    right = right && other == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION;
    CALL(other = CreateFileA("C:\\PROG\\KID.EXE", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                             0, 0));
    right = right && other != INVALID_HANDLE_VALUE;
    if (other != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(other));
    }

    CALL(SetEvent(go));
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));
    CALL(CloseHandle(go));

    return right && code == WAITED && DeleteFileA("C:\\PROG\\KID.EXE");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_full()) {
        checks |= APP_DISKPROG_FULL;
    }
    if (check_relative()) {
        checks |= APP_DISKPROG_RELATIVE;
    }
    if (check_search()) {
        checks |= APP_DISKPROG_SEARCH;
    }
    if (check_application_name()) {
        checks |= APP_DISKPROG_APPNAME;
    }
    if (check_library()) {
        checks |= APP_DISKPROG_LIBRARY;
    }
    if (check_refused()) {
        checks |= APP_DISKPROG_REFUSED;
    }
    if (check_busy()) {
        checks |= APP_DISKPROG_BUSY;
    }
    if (stack_balanced) {
        checks |= APP_DISKPROG_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
