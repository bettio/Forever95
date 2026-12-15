/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DOS programs with program information files (D2, W8 and W9; ADR-321). With
 * C:\APPS\CWD current, this program starts copies of KNOWN.EXE whose names
 * have PIFs on the disk, each in a console of its own, and each prints what
 * it found. ORDERED.EXE has a PIF in each of the five places Windows 95
 * looks in, titled by its place: it runs once for each, this program
 * deleting the file that counted before the next start, and once more with
 * none left. The others have one PIF each: a directory to run in;
 * parameters, the 386 section's before the first fields', and a start's own
 * before both; a file of the first fields alone, and one of Windows 3.x's
 * shape; no title, under the name's two spellings; a PIF for a program the
 * disk's APPS.INF knows as well; and a file too short to be one before a
 * whole one. Last, a program with a PIF in this program's console, which
 * keeps none of it. It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);

#define CREATE_NEW_CONSOLE 0x00000010UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 60000UL
#define LINE_SIZE 40

typedef struct
{
    char line[LINE_SIZE];
    unsigned long flags;
    /* The PIF that counted for this start, deleted once the program has ended. */
    const char *used;
} Start;

/*
 * ORDERED's places in Windows 95's order: the current directory, beside the
 * program, the Windows directory's PIF, the Windows directory, and the
 * PATH's second directory, the root, after one that holds none.
 */
static Start starts[] = {
    {"C:\\APPS\\P1\\ORDERED.EXE", CREATE_NEW_CONSOLE, "C:\\APPS\\CWD\\ORDERED.PIF"},
    {"C:\\APPS\\P1\\ORDERED.EXE", CREATE_NEW_CONSOLE, "C:\\APPS\\P1\\ORDERED.PIF"},
    {"C:\\APPS\\P1\\ORDERED.EXE", CREATE_NEW_CONSOLE, "C:\\WINDOWS\\PIF\\ORDERED.PIF"},
    {"C:\\APPS\\P1\\ORDERED.EXE", CREATE_NEW_CONSOLE, "C:\\WINDOWS\\ORDERED.PIF"},
    {"C:\\APPS\\P1\\ORDERED.EXE", CREATE_NEW_CONSOLE, "C:\\ORDERED.PIF"},
    {"C:\\APPS\\P1\\ORDERED.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\PLACED.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\TAILED.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\TAILED.EXE /x", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\BASIC.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\OLDER.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\BLANK.EXE", CREATE_NEW_CONSOLE, 0},
    {"c:\\apps\\p1\\blank.exe", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\OVER.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\SHORT.EXE", CREATE_NEW_CONSOLE, 0},
    {"C:\\APPS\\P1\\PLACED.EXE", 0, 0},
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
    int right = SetCurrentDirectoryA("C:\\APPS\\CWD") != 0;
    int deleted = 1;

    right = SetEnvironmentVariableA("PATH", "C:\\APPS\\P2;C:\\") && right;

    for (unsigned long i = 0; i < sizeof(starts) / sizeof(starts[0]); i++) {
        right = ran(&starts[i]) && right;
        /* Each was there to count, and is there no more: the second DeleteFileA finds none. */
        if (starts[i].used != 0) {
            deleted = DeleteFileA(starts[i].used) && !DeleteFileA(starts[i].used) && deleted;
        }
    }
    if (right) {
        checks |= APP_DOS_PIF_RAN;
    }
    if (deleted) {
        checks |= APP_DOS_PIF_DELETED;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
