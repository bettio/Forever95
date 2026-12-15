/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program on C: run by its name, as a console program starts one, so
 * that the program is called what it was on Windows 95 (ADR-311): its name is
 * this program's first argument, the program C:\DOS\<name>.EXE, which prints
 * its own lines, and what follows the name is its tail. Its exit code 0 says it ended as it should. It reports in its
 * exit status (ADR-029).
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

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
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

#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 60000UL
#define NAME_MAX 8UL

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    static char line[64] = "C:\\DOS\\";
    const char *argument = GetCommandLineA();
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 1;
    unsigned long at = 7;
    unsigned long checks = 0;

    /* Past this program's own name, then its spaces, to the argument. */
    while (*argument != '\0' && *argument != ' ') {
        argument++;
    }
    while (*argument == ' ') {
        argument++;
    }
    unsigned long length = 0;

    for (; length < NAME_MAX && argument[length] > ' '; length++) {
        line[at++] = argument[length];
    }
    line[at++] = '.';
    line[at++] = 'E';
    line[at++] = 'X';
    line[at++] = 'E';
    for (argument += length; *argument != '\0' && at < sizeof(line) - 1; argument++) {
        line[at++] = *argument;
    }
    line[at] = '\0';
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        if (WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0) {
            checks |= APP_DOS_RUN_ENDED;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
