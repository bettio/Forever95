/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a DOS program leaves on its screen when it ends, read back by the
 * program itself (D2DRAW on Windows 95; D2, W4). This program starts
 * C:\APPS\A1\ENDINGS.EXE once for each of its fifteen endings, each with a
 * console of its own, so that its screen starts blank as a DOS box's does;
 * ENDINGS prints the cursor and the first and last cells it left, which the
 * test holds line by line, and ends with the code it was given. It reports
 * in its exit status (ADR-029).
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

#define CREATE_NEW_CONSOLE 0x00000010UL
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 60000UL
#define FIRST_CODE 11UL

void mainCRTStartup(void);

/* The endings, in the order of D2's table: each start's exit code is 11 and its place here. */
static const char endings[] = "kvealzmsbhxngjq";
static char line[] = "C:\\APPS\\A1\\ENDINGS.EXE /M:? /X:??";

/* Where the mode's letter and the code's two digits are, counted from the line's end. */
#define LINE_END (sizeof(line) - 1)
#define MODE_AT (LINE_END - 7)
#define CODE_AT (LINE_END - 2)

static int ran(char mode, unsigned long wanted)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    int right;

    line[MODE_AT] = mode;
    line[CODE_AT] = (char) ('0' + wanted / 10);
    line[CODE_AT + 1] = (char) ('0' + wanted % 10);
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, CREATE_NEW_CONSOLE, 0, 0, &startup, &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == wanted;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int right = 1;

    for (unsigned long i = 0; i < sizeof(endings) - 1; i++) {
        right = ran(endings[i], FIRST_CODE + i) && right;
    }
    if (right) {
        checks |= APP_DOS_ENDINGS_RAN;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
