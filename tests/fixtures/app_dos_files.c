/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A console program that runs FILES.COM, or with DIRS_CASE DIRS.COM, from
 * C:\DOS in the DOS host: its exit code, a bit for each of DOS's functions
 * that held (tests/dos/files_com.S, dirs_com.S), is this program's report
 * (ADR-029, ADR-277).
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
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 30000UL
#define FILES_BITS 0xFFUL

void mainCRTStartup(void);

void mainCRTStartup(void)
{
#ifdef DIRS_CASE
    static char line[] = "C:\\DOS\\DIRS.COM";
#else
    static char line[] = "C:\\DOS\\FILES.COM";
#endif
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        if (WaitForSingleObject(process.hProcess, CHILD_WAIT) != WAIT_OBJECT_0 ||
            !GetExitCodeProcess(process.hProcess, &code)) {
            code = 0;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    ExitProcess(APP_CHECKS_STATUS(code & FILES_BITS));
}
