/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DOS programs started one after another, each with a console of its own,
 * as STDIN.TXT lists them: a line "cd PATH" makes PATH the current
 * directory, and any other line is a command line, started and waited for,
 * which has to end with 0. What the programs print is the test's to hold:
 * their lines reach the serial log by themselves. This program reports in
 * its exit status (ADR-029) that every line was done.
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

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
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
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);

#define CREATE_NEW_CONSOLE 0x00000010UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 60000UL

void mainCRTStartup(void);

static char list[2048];

static int ran(char *line)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 1;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, CREATE_NEW_CONSOLE, 0, 0, &startup, &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

static int done(char *line)
{
    if (line[0] == 'c' && line[1] == 'd' && line[2] == ' ') {
        return SetCurrentDirectoryA(line + 3) != 0;
    }

    return ran(line);
}

void mainCRTStartup(void)
{
    unsigned long got = 0;
    unsigned long checks = 0;
    unsigned long lines = 0;
    char *next = list;
    int right = 1;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), list, sizeof(list) - 1, &got, 0)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    list[got] = '\0';
    for (unsigned long at = 0; at < got; at++) {
        if (list[at] == '\r' || list[at] == '\n') {
            list[at] = '\0';
        }
    }
    while (next < list + got) {
        char *line = next;

        while (*next != '\0') {
            next++;
        }
        next++;
        if (*line != '\0') {
            right = done(line) && right;
            lines++;
        }
    }
    if (right && lines != 0) {
        checks |= APP_DOS_LISTED_RAN;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
