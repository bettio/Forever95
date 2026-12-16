/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program's window while it runs another, as Windows 95 showed
 * TITLE.BAT's (D2's BT1): with no console of its own this program starts
 * "C:\DOS\TITLEP.EXE 2", which runs a Win32 console program, then TITLEC,
 * which runs TITLEG. The window is titled "TITLEP - TITLEG" while the
 * grandchild runs; C:\GO0.TXT ends it, and the window is "TITLEP - TITLEC"
 * again (PROVISIONAL: D2 ran no grandchild); C:\GO1.TXT ends the child, and
 * the window is "TITLEP" again; C:\GO2.TXT ends TITLEP, whose window stays
 * "Finished - TITLEP" until it is closed, and DOSHOST with it. Then
 * "C:\DOS\TITLEP.EXE 3", given handles, runs the same children, which
 * wait for nothing now: its window keeps the Win32 child's name to its end
 * (D2's T05, T09, S06). It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ_WRITE 3UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define NO_FILE 0xFFFFFFFFUL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE ((void *) -1)
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WAIT_OBJECT_0 0UL
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL

void mainCRTStartup(void);

static void *titled(const char *title)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA("tty", title);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(STEP);
    }

    return 0;
}

static int gone(void *window)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (!IsWindow(window)) {
            return 1;
        }
        Sleep(STEP);
    }

    return 0;
}

static void make(const char *path)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file != INVALID_HANDLE) {
        CloseHandle(file);
    }
}

/* Whether @p path came within the time a title is given. */
static int there(const char *path)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (GetFileAttributesA(path) != NO_FILE) {
            return 1;
        }
        Sleep(STEP);
    }

    return 0;
}

/*
 * TITLEP started with its handles given, a file's: whether its window still
 * had the Win32 child's name once both children had run, and it went at
 * TITLEP's end.
 */
static int given(void)
{
    static char line[] = "C:\\DOS\\TITLEP.EXE 3";
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    void *file = CreateFileA("C:\\GIVEN.TXT", GENERIC_WRITE, FILE_SHARE_READ_WRITE, &inherited,
                             CREATE_ALWAYS, 0, 0);
    int right;

    if (file == INVALID_HANDLE) {
        return 0;
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = file;
    startup.hStdOutput = file;
    startup.hStdError = file;
    right = CreateProcessA(0, line, 0, 0, 1, 0, 0, 0, &startup, &process);
    CloseHandle(file);
    if (!right) {
        return 0;
    }
    right = there("C:\\AT3.TXT") && titled("WINCHILD") != 0;
    make("C:\\GO3.TXT");
    right = WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 && right;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

void mainCRTStartup(void)
{
    static char line[] = "C:\\DOS\\TITLEP.EXE 2";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    void *window;

    FreeConsole();
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (titled("TITLEP - TITLEG") != 0) {
        checks |= APP_DOS_TITLE_CHILD;
    }
    make("C:\\GO0.TXT");
    if (titled("TITLEP - TITLEC") != 0) {
        checks |= APP_DOS_TITLE_NESTED;
    }
    make("C:\\GO1.TXT");
    if (titled("TITLEP") != 0) {
        checks |= APP_DOS_TITLE_BACK;
    }
    make("C:\\GO2.TXT");
    window = titled("Finished - TITLEP");
    if (window != 0 && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) && gone(window) &&
        WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0) {
        checks |= APP_DOS_TITLE_FINISHED;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (given()) {
        checks |= APP_DOS_TITLE_GIVEN;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
