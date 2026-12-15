/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The window of a DOS program that takes the close command, while a close
 * waits for the program's answer (D2CLOSE on Windows 95; D2, W7). With no
 * console, as a windowed program has none, this program starts
 * C:\DOS\CLOSING.EXE three times, waits each time until the program's file
 * says it has taken the command, and closes its window, which is then titled
 * "Closing - CLOSING":
 *   - the program says it will end and ends with its own 42h, the window
 *     going with it;
 *   - the program takes the close back: the title is "CLOSING" again, and
 *     the program runs to its own end, which is an ordinary one, "Finished -
 *     CLOSING" until the window is closed;
 *   - the program never answers: a second close changes nothing and asks
 *     nothing, the title stays until the program ends by itself, and the
 *     window goes then.
 * It reports in its exit status (ADR-029).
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
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
#define GENERIC_READ 0x80000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
/* A title or a line is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL
/* How long a title that must stay is watched. */
#define STAYS 600UL
#define ACKNOWLEDGED_CODE 0x42UL
#define OWN_END_CODE 9UL

#define RUNNING "CLOSING"
#define CLOSING "Closing - CLOSING"
#define FINISHED "Finished - CLOSING"

void mainCRTStartup(void);

static char text[512];

/* Whether @p needle is in @p path's bytes as they are now. */
static int holds(const char *path, const char *needle)
{
    unsigned long length = app_strlen(needle);
    unsigned long got = 0;
    void *file = CreateFileA(path, GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);

    if (file == (void *) -1) {
        return 0;
    }
    ReadFile(file, text, sizeof(text), &got, 0);
    CloseHandle(file);
    for (unsigned long at = 0; at + length <= got; at++) {
        if (app_bytes_equal(&text[at], needle, length)) {
            return 1;
        }
    }

    return 0;
}

static int said(const char *path, const char *needle)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (holds(path, needle)) {
            return 1;
        }
        Sleep(STEP);
    }

    return 0;
}

/* The program's window once it is titled @p title, or 0. */
static void *titled(const char *title)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA("tty", title);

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

/*
 * @p line started, its window closed once the program's lines in @p path
 * say it takes the close command: the window, when it is then titled as one
 * whose close waits, or 0.
 */
static void *closed_while_running(char *line, const char *path, PROCESS_INFORMATION *process_out)
{
    STARTUPINFOA startup;
    void *window;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, process_out)) {
        process_out->hProcess = 0;
        return 0;
    }
    window = titled(RUNNING);
    if (window == 0 || !said(path, "CLOSING:enable|ax=0000|") ||
        !PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) || titled(CLOSING) != window) {
        return 0;
    }

    return window;
}

/* Whether the program has ended by itself with @p wanted, its window with it. */
static int ended_with(const PROCESS_INFORMATION *process, void *window, unsigned long wanted)
{
    unsigned long code = 0;

    return WaitForSingleObject(process->hProcess, END_WAIT) == WAIT_OBJECT_0 &&
           GetExitCodeProcess(process->hProcess, &code) && code == wanted && gone(window);
}

static void release(const PROCESS_INFORMATION *process)
{
    if (process->hProcess != 0) {
        CloseHandle(process->hThread);
        CloseHandle(process->hProcess);
    }
}

void mainCRTStartup(void)
{
    static char acknowledges[] = "C:\\DOS\\CLOSING.EXE /M:a /D:18 /O:C:\\CA.TXT";
    static char takes_back[] = "C:\\DOS\\CLOSING.EXE /M:c /D:18 /L:110 /O:C:\\CC.TXT";
    static char never_answers[] = "C:\\DOS\\CLOSING.EXE /M:n /L:110 /O:C:\\CN.TXT";
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    unsigned long code = 0;
    void *window;

    FreeConsole();

    window = closed_while_running(acknowledges, "C:\\CA.TXT", &process);
    if (window != 0) {
        checks |= APP_DOS_CLOSING_SAID;
        if (ended_with(&process, window, ACKNOWLEDGED_CODE) &&
            holds("C:\\CA.TXT", "CLOSING:ack|ax=0000|")) {
            checks |= APP_DOS_CLOSING_ENDED;
        }
    }
    release(&process);

    window = closed_while_running(takes_back, "C:\\CC.TXT", &process);
    if (window != 0 && said("C:\\CC.TXT", "CLOSING:cancel|ax=0000|") &&
        titled(RUNNING) == window) {
        checks |= APP_DOS_CLOSING_TAKEN_BACK;
        if (titled(FINISHED) == window && GetExitCodeProcess(process.hProcess, &code) &&
            code == STILL_ACTIVE && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) &&
            ended_with(&process, window, OWN_END_CODE)) {
            checks |= APP_DOS_CLOSING_RAN_ON;
        }
    }
    release(&process);

    window = closed_while_running(never_answers, "C:\\CN.TXT", &process);
    if (window != 0 && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0)) {
        Sleep(STAYS);
        if (FindWindowA("tty", CLOSING) == window && FindWindowA("#32770", 0) == 0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE) {
            checks |= APP_DOS_CLOSING_WAITED;
        }
        if (ended_with(&process, window, OWN_END_CODE) &&
            !holds("C:\\CN.TXT", "CLOSING:ack|") && !holds("C:\\CN.TXT", "CLOSING:cancel|")) {
            checks |= APP_DOS_CLOSING_LEFT_NONE;
        }
    }
    release(&process);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
