/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DOS programs Windows 95 knows by their files' names (D2, W6; ADR-319). The
 * disk's C:\WINDOWS\INF\APPS.INF is the tests' own, and copies of KNOWN.EXE
 * carry the names it lists. From C:\APPS this program starts each with a
 * console of its own, where the settings count, and one in its own console,
 * where they do not; each prints the tail, the directory and the titles it
 * found, which the test holds line by line, and ends with 0. It reports in
 * its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);

#define CREATE_NEW_CONSOLE 0x00000010UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 60000UL
#define LINE_SIZE 40

typedef struct
{
    char line[LINE_SIZE];
    unsigned long flags;
} Start;

/*
 * In order: a title alone; a program that runs in its own directory; one
 * whose other file is beside it, and the same name without that file, which
 * nothing knows then; parameters for a start that gives none, and a start's
 * own instead; a name in small letters; an entry with no title; a program
 * nothing knows, in capitals and in small letters; one in the root that runs
 * in its own directory, the root; one whose parameters Windows 95 asks for
 * in a box, which gets none (STAND-IN: the box is not built); one that sees
 * Windows, and one that its entry keeps from it (ADR-373); and two known ones
 * in this program's console, which keep none of their settings.
 */
static Start starts[] = {
    {"C:\\APPS\\A1\\TITLED.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\PLACED.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\NEEDS.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A2\\NEEDS.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\TAILED.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\TAILED.EXE /x", CREATE_NEW_CONSOLE},
    {"c:\\apps\\a1\\titled.exe", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\BARE.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\KNOWN.EXE", CREATE_NEW_CONSOLE},
    {"c:\\apps\\a1\\known.exe", CREATE_NEW_CONSOLE},
    {"C:\\ROOTED.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\ASKS.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\SEES.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\HIDDEN.EXE", CREATE_NEW_CONSOLE},
    {"C:\\APPS\\A1\\TAILED.EXE", 0},
    {"C:\\APPS\\A1\\HIDDEN.EXE /S", 0},
};

void mainCRTStartup(void);

static int ran(Start *start)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 1;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, start->line, 0, 0, 0, start->flags, 0, 0, &startup, &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int right = SetCurrentDirectoryA("C:\\APPS") != 0;

    for (unsigned long i = 0; i < sizeof(starts) / sizeof(starts[0]); i++) {
        right = ran(&starts[i]) && right;
    }
    if (right) {
        checks |= APP_DOS_KNOWN_RAN;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
