/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The windows of DOS programs with program information files (D2, W4, W7
 * and W9; ADR-321). With no console, as a windowed program has none, this
 * program starts three programs whose PIFs say what their windows do. The
 * first leaves text on its screen, and its PIF closes the window on exit:
 * the window goes with the program and is never "Finished". The second
 * waits under a PIF as Windows 95 writes a new one: its window carries the
 * PIF's title, and its close box asks first, as any running program's does.
 * The third waits under a PIF that takes the warning away: its close box
 * ends it with nothing asked, with the exit code the question's Yes gives
 * (PROVISIONAL: D2 saw the window go in a fifth of a second and logged no
 * code). It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define WM_SYSCOMMAND 0x0112U
#define WM_COMMAND 0x0111U
#define SC_CLOSE 0xF060U
#define GW_OWNER 4U
#define IDYES 6
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
#define GENERIC_READ 0x80000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
/* A window, a line or an end is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL
/* Windows 95's exit code for a DOS program ended at its window's close. */
#define ENDED_AT_CLOSE 65413UL
/* What the program that closes on exit ends with: any code of its own. */
#define OWN_CODE 23UL

#define LINES "C:\\APPS\\W.TXT"
#define ASKS_TITLE "Asks First"
#define QUIET_TITLE "Closes Unasked"
#define CLOSES_FINISHED "Finished - Closes By Its File"

void mainCRTStartup(void);

static char text[512];

/* Whether @p needle is in the running program's lines as they are now. */
static int holds(const char *needle)
{
    unsigned long length = app_strlen(needle);
    unsigned long got = 0;
    void *file = CreateFileA(LINES, GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);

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

static int said(const char *needle)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (holds(needle)) {
            return 1;
        }
        Sleep(STEP);
    }

    return 0;
}

/* A visible window of @p class_name titled @p title, once there is one, or 0. */
static void *found(const char *class_name, const char *title)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA(class_name, title);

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

static int started(char *line, PROCESS_INFORMATION *process_out)
{
    STARTUPINFOA startup;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);

    return CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, process_out);
}

static int ended_with(void *process, unsigned long wanted)
{
    unsigned long code = 0;

    return WaitForSingleObject(process, END_WAIT) == WAIT_OBJECT_0 &&
           GetExitCodeProcess(process, &code) && code == wanted;
}

/*
 * The program that leaves text and whose PIF closes its window on exit: it
 * ends by itself with its own code, and at no look was a window "Finished".
 */
static int closes_on_exit(void)
{
    static char line[] = "C:\\APPS\\P1\\CLOSES.EXE /M:k /X:23 /O:" LINES;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    int finished = 0;
    int ended = 0;

    if (!started(line, &process)) {
        return 0;
    }
    for (unsigned long tries = 0; tries < TRIES && !ended; tries++) {
        finished = finished || FindWindowA("tty", CLOSES_FINISHED) != 0;
        ended = WaitForSingleObject(process.hProcess, STEP) == WAIT_OBJECT_0;
    }
    ended = ended && !finished && GetExitCodeProcess(process.hProcess, &code) && code == OWN_CODE;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return ended;
}

/*
 * @p line's program once it waits, its window titled @p title: the window,
 * or 0. The lines are a file every program here writes anew, so the last
 * program's are removed first.
 */
static void *waits(char *line, const char *title, PROCESS_INFORMATION *process_out)
{
    void *window;

    DeleteFileA(LINES);
    if (!started(line, process_out)) {
        process_out->hProcess = 0;
        return 0;
    }
    window = found("tty", title);

    return window != 0 && said("KNOWN:title_vm|") ? window : 0;
}

void mainCRTStartup(void)
{
    /* Each waits longer than the test may take: only its window's close ends it. */
    static char asks[] = "C:\\APPS\\P1\\ASKS.EXE /W:3000 /O:" LINES;
    static char quiet[] = "C:\\APPS\\P1\\QUIET.EXE /W:3000 /O:" LINES;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    unsigned long code = 0;
    void *window;
    void *other;
    void *box;

    FreeConsole();
    if (closes_on_exit()) {
        checks |= APP_DOS_PIF_WINDOW_CLOSES;
    }

    window = waits(asks, ASKS_TITLE, &process);
    if (window != 0 && GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE) {
        checks |= APP_DOS_PIF_WINDOW_TITLED;
        box = PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) ? found("#32770", ASKS_TITLE) : 0;
        if (box != 0 && GetWindow(box, GW_OWNER) == window && !IsWindowEnabled(window) &&
            GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE &&
            PostMessageA(box, WM_COMMAND, IDYES, 0) &&
            ended_with(process.hProcess, ENDED_AT_CLOSE) && gone(window)) {
            checks |= APP_DOS_PIF_WINDOW_ASKED;
        }
    }
    if (process.hProcess != 0) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }

    other = waits(quiet, QUIET_TITLE, &process);
    if (other != 0 && PostMessageA(other, WM_SYSCOMMAND, SC_CLOSE, 0)) {
        int asked = 0;
        int ended = 0;

        for (unsigned long tries = 0; tries < TRIES && !ended; tries++) {
            asked = asked || FindWindowA("#32770", 0) != 0;
            ended = WaitForSingleObject(process.hProcess, STEP) == WAIT_OBJECT_0;
        }
        if (ended && !asked && GetExitCodeProcess(process.hProcess, &code) &&
            code == ENDED_AT_CLOSE && gone(other)) {
            checks |= APP_DOS_PIF_WINDOW_UNASKED;
        }
    }
    if (process.hProcess != 0) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
