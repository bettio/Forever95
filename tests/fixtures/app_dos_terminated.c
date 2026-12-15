/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A key typed at a DOS program that has ended (D2, W4; ADR-320). With no
 * console, as a windowed program has none, this program starts
 * C:\APPS\A1\TITLED.EXE, which writes its lines and ends, its window staying
 * "Finished - A Known Program". A click in the window brings nothing. The
 * first key does: a message box the window owns, titled as the window, with
 * OK alone, the window disabled while it shows. Once it is answered a
 * second key brings nothing, the program's host still there until the
 * window is closed, which asks nothing. It reports in its exit status
 * (ADR-029).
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
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);

#define WM_SYSCOMMAND 0x0112U
#define WM_COMMAND 0x0111U
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define MK_LBUTTON 0x0001U
#define VK_SPACE 0x20U
#define VK_RETURN 0x0DU
#define SC_CLOSE 0xF060U
#define GW_OWNER 4U
#define IDOK 1
#define IDCANCEL 2
#define IDYES 6
#define IDNO 7
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
/* A window is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL
/* How long something that must not come is waited for. */
#define STAYS 600UL
/* A place in the window's text, as a client point. */
#define TEXT_POINT ((60L << 16) | 100L)
/* A key's lParam: one press of scan code @p scan, and its release. */
#define PRESS(scan) ((long) (((unsigned long) (scan) << 16) | 1UL))
#define RELEASE(scan) ((long) (((unsigned long) (scan) << 16) | 0xC0000001UL))
#define SCAN_SPACE 0x39U
#define SCAN_ENTER 0x1CU

#define FINISHED "Finished - A Known Program"

void mainCRTStartup(void);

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

/* Whether no box has come, some time after what might have brought one. */
static int quiet(void)
{
    Sleep(STAYS);

    return FindWindowA("#32770", 0) == 0;
}

static void type(void *window, unsigned int key, unsigned int scan)
{
    PostMessageA(window, WM_KEYDOWN, key, PRESS(scan));
    PostMessageA(window, WM_KEYUP, key, RELEASE(scan));
}

void mainCRTStartup(void)
{
    static char line[] = "C:\\APPS\\A1\\TITLED.EXE";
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
    window = found("tty", FINISHED);
    if (window != 0) {
        PostMessageA(window, WM_LBUTTONDOWN, MK_LBUTTON, TEXT_POINT);
        PostMessageA(window, WM_LBUTTONUP, 0, TEXT_POINT);
        if (quiet()) {
            checks |= APP_DOS_TERMINATED_CLICK;
        }
        type(window, VK_SPACE, SCAN_SPACE);
        box = found("#32770", FINISHED);
        if (box != 0 && GetWindow(box, GW_OWNER) == window && !IsWindowEnabled(window)) {
            checks |= APP_DOS_TERMINATED_TOLD;
            /* Windows 95 numbers a lone OK 2. */
            if (GetDlgItem(box, IDCANCEL) != 0 && GetDlgItem(box, IDYES) == 0 &&
                GetDlgItem(box, IDNO) == 0) {
                checks |= APP_DOS_TERMINATED_BUTTON;
            }
            /* As large as Windows 95's: the words differ, their three lines do not. */
            if (GetWindowRect(box, &at) && at.right - at.left == 398 &&
                at.bottom - at.top == 126) {
                checks |= APP_DOS_TERMINATED_LINES;
            }
            if (PostMessageA(box, WM_COMMAND, IDCANCEL, 0) && gone(box) &&
                IsWindowEnabled(window)) {
                type(window, VK_RETURN, SCAN_ENTER);
                if (quiet() && FindWindowA("tty", FINISHED) == window &&
                    GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE) {
                    checks |= APP_DOS_TERMINATED_ONCE;
                }
            }
        }
        if (PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) &&
            WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0 && gone(window)) {
            checks |= APP_DOS_TERMINATED_CLOSED;
        }
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
