/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The close box of a DOS program that takes no close command (D2, W7;
 * ADR-320). With no console, as a windowed program has none, this program
 * starts C:\APPS\A1\TITLED.EXE, which waits, and closes its window once the
 * program's file says it runs. Windows 95 asks first, in a message box the
 * window owns: titled as the window, Yes and No with No the default, the
 * window disabled while it shows. No keeps the program, its window as it
 * was; at a second close, Yes ends the program with exit code 65413 and its
 * window goes. It reports in its exit status (ADR-029).
 */
#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);

#define WM_SYSCOMMAND 0x0112U
#define WM_COMMAND 0x0111U
#define DM_GETDEFID 0x0400U
#define DC_HASDEFID 0x534BU
#define SC_CLOSE 0xF060U
#define GW_OWNER 4U
#define IDOK 1
#define IDCANCEL 2
#define IDYES 6
#define IDNO 7
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
#define GENERIC_READ 0x80000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
/* A window or a line is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL
/* How long something that must stay is watched. */
#define STAYS 600UL
/* Windows 95's exit code for a DOS program ended at this question. */
#define ENDED_AT_CLOSE 65413UL

#define TITLE "A Known Program"
#define LINES "C:\\APPS\\R.TXT"

void mainCRTStartup(void);

static char text[512];

/* Whether @p needle is in the program's lines as they are now. */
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

/*
 * A window of @p class_name titled @p title, once it is shown, or 0. A box
 * is shown last, when its buttons are all there: one found sooner may have
 * none yet.
 */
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

/* The question the window asks at its close box, once it shows, or 0. */
static void *asked(void *window)
{
    void *box;

    if (!PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0)) {
        return 0;
    }
    box = found("#32770", TITLE);

    return box != 0 && GetWindow(box, GW_OWNER) == window && !IsWindowEnabled(window) ? box : 0;
}

void mainCRTStartup(void)
{
    /* The program waits longer than the test may take: only the question's Yes ends it. */
    static char line[] = "C:\\APPS\\A1\\TITLED.EXE /W:3000 /O:" LINES;
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    unsigned long code = 0;
    void *window;
    void *box;
    RECT at;

    FreeConsole();
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    window = found("tty", TITLE);
    box = window != 0 && said("KNOWN:title_vm|") ? asked(window) : 0;
    if (box != 0 && GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE) {
        checks |= APP_DOS_REFUSED_ASKED;
        if (GetDlgItem(box, IDYES) != 0 && GetDlgItem(box, IDNO) != 0 &&
            GetDlgItem(box, IDOK) == 0 && GetDlgItem(box, IDCANCEL) == 0 &&
            SendMessageA(box, DM_GETDEFID, 0, 0) == (long) ((DC_HASDEFID << 16) | IDNO)) {
            checks |= APP_DOS_REFUSED_BUTTONS;
        }
        /* As large as Windows 95's: the words differ, their nine lines and the widest do not. */
        if (GetWindowRect(box, &at) && at.right - at.left == 399 && at.bottom - at.top == 204) {
            checks |= APP_DOS_REFUSED_LINES;
        }
        if (PostMessageA(box, WM_COMMAND, IDNO, 0) && gone(box)) {
            Sleep(STAYS);
            if (IsWindowEnabled(window) && FindWindowA("tty", TITLE) == window &&
                FindWindowA("#32770", 0) == 0 && GetExitCodeProcess(process.hProcess, &code) &&
                code == STILL_ACTIVE) {
                checks |= APP_DOS_REFUSED_KEPT;
            }
        }
        box = asked(window);
        if (box != 0 && PostMessageA(box, WM_COMMAND, IDYES, 0) &&
            WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == ENDED_AT_CLOSE &&
            gone(window)) {
            checks |= APP_DOS_REFUSED_ENDED;
        }
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
