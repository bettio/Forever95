/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-311: a DOS program that takes the close command, closed by its
 * window's close box, as Windows 95 closed D1CLOSE (D1WIN). With no console,
 * as a windowed program has none, this program starts C:\DOS\D1CLOSE.EXE,
 * finds its window titled with its name, waits until its file says it has
 * taken the close command, and closes the window: the program hears
 * the close at its next question, says it will end and ends with its own
 * 42h, and its window goes with it. D1CLOSE's lines, in C:\D1CLOSE.TXT, hold
 * its three answers, each AX=0000. It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WAIT_OBJECT_0 0UL
#define GENERIC_READ 0x80000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
#define TRIES 200UL
#define STEP 50UL
#define END_WAIT 10000UL
#define CLOSED_CODE 0x42UL

void mainCRTStartup(void);

static char text[512];

static void *running_window(void)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA("tty", "D1CLOSE");

        if (window != 0) {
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

static int holds(unsigned long got, const char *needle);

/* C:\D1CLOSE.TXT as it is now: how much of it was read into text. */
static unsigned long read_lines(void)
{
    unsigned long got = 0;
    void *file = CreateFileA("C:\\D1CLOSE.TXT", GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);

    if (file != (void *) -1) {
        ReadFile(file, text, sizeof(text), &got, 0);
        CloseHandle(file);
    }

    return got;
}

/* Until the program says it takes the close command, as D1WIN let it start before closing it. */
static int close_taken(void)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (holds(read_lines(), "D1CLOSE:168f_enable|ax=0000|")) {
            return 1;
        }
        Sleep(STEP);
    }

    return 0;
}

/* Whether @p needle is in what was read. */
static int holds(unsigned long got, const char *needle)
{
    unsigned long length = app_strlen(needle);

    for (unsigned long at = 0; at + length <= got; at++) {
        if (app_bytes_equal(&text[at], needle, length)) {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    static char line[] = "C:\\DOS\\D1CLOSE.EXE /O:C:\\D1CLOSE.TXT";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long got = 0;
    unsigned long checks = 0;
    void *window;

    FreeConsole();
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    window = running_window();
    if (window != 0 && close_taken() && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) &&
        WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(process.hProcess, &code) && code == CLOSED_CODE) {
        checks |= APP_DOS_CLOSE_ENDED;
    }
    if (window != 0 && gone(window)) {
        checks |= APP_DOS_CLOSE_WINDOW_GONE;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    got = read_lines();
    if (holds(got, "D1CLOSE:168f_enable|ax=0000|") &&
        holds(got, "D1CLOSE:168f_query_chosen|ax=0000|") &&
        holds(got, "D1CLOSE:168f_ack|ax=0000|")) {
        checks |= APP_DOS_CLOSE_ANSWERS;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
