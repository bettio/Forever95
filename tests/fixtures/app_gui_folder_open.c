/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL.EXE's folder windows as they open (ADR-227; run 11's SHOTSV4, SHOTSV5,
 * SHOTSW19, SHOTSW20): ShellExecuteA on a folder answers 7207 and a
 * CabinetWClass captioned with its display name comes, on a thread of its own,
 * 75c + 40 by 75r + 69 within 210..424 by 201..340 for what it shows, at
 * CW_USEDEFAULT's five places under the taskbar; the same folder spelt
 * otherwise makes no second window but brings the first up, restored if
 * minimized; C:\ is " (C:)"; Backspace brings up the parent's window; closed,
 * every window goes, and the folders open again on new threads. The shell's
 * desktop takes the foreground as it starts (run 11's Q95PEERA), and a new
 * window's first item has the focus, unselected (SHOTSW19); ShellExecuteA on
 * a folder already open returns with the foreground as it was, the window
 * coming up after (SV4, SHOTSW19 exec). It reports what it found in its exit
 * status (ADR-029).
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                      unsigned long *lpdwProcessId);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define SW_SHOWNORMAL 1
/* What ShellExecuteA answers for a folder the shell opened, as Explorer did (ADR-664). */
#define FOLDER_OPENED 7207UL
#define LVM_GETITEMSTATE 0x102CU
#define LVIS_FOCUSED 0x0001UL
#define LVIS_SELECTED 0x0002UL
#define WM_CLOSE 0x0010U
#define WM_SYSCOMMAND 0x0112U
#define SC_MINIMIZE 0xF020U
#define VK_BACK 0x08
#define KEYEVENTF_KEYUP 0x0002UL
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"

static void *shown(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA(CABINET, caption);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static int gone(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (FindWindowA(CABINET, caption) == 0) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static int cabinets(void)
{
    int count = 0;
    void *at = 0;

    while ((at = FindWindowExA(0, at, CABINET, 0)) != 0) {
        count++;
    }

    return count;
}

static int foreground_is(void *window)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (GetForegroundWindow() == window) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *open_folder(const char *path, const char *caption)
{
    unsigned long answer = (unsigned long) ShellExecuteA(0, "open", path, 0, 0, SW_SHOWNORMAL);

    return answer == FOLDER_OPENED ? shown(caption) : 0;
}

static int placed(void *window, long x, long y, long width, long height)
{
    RECT rect;

    return window != 0 && GetWindowRect(window, &rect) && rect.left == x && rect.top == y &&
           rect.right - rect.left == width && rect.bottom - rect.top == height;
}

static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    unsigned long desktop_thread;
    unsigned long first_threads[6];
    const char *paths[6] = {"C:\\FOLD", "C:\\N00", "C:\\N05", "C:\\N13", "C:\\N40", "C:\\"};
    const char *captions[6] = {"Fold", "N00", "N05", "N13", "N40", " (C:)"};
    void *windows[6];

    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    desktop_thread = GetWindowThreadProcessId(FindWindowA("Progman", 0), 0);
    int desktop_first = foreground_is(FindWindowA("Progman", 0));

    /* Each its own window on a thread of its own, at the five places, sized as it shows. */
    for (int index = 0; index < 6; index++) {
        windows[index] = open_folder(paths[index], captions[index]);
        first_threads[index] = windows[index] != 0 ? GetWindowThreadProcessId(windows[index], 0) : 0;
    }

    int threads_own = 1;

    for (int index = 0; index < 6; index++) {
        for (int other = 0; other < index; other++) {
            threads_own = threads_own && first_threads[index] != first_threads[other];
        }
        threads_own = threads_own && first_threads[index] != 0 && first_threads[index] != desktop_thread;
    }
    if (threads_own && placed(windows[0], 0, 0, 210, 219) && cabinets() == 6) {
        checks |= APP_FOLDER_OPEN_ONE;
    }
    /* N05's first item: focused, not selected (SW19 shotli s=0x1). */
    void *view = windows[2] != 0 ? FindWindowExA(windows[2], 0, "SHELLDLL_DefView", 0) : 0;
    void *list = view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;

    if (desktop_first && list != 0 &&
        (unsigned long) SendMessageA(list, LVM_GETITEMSTATE, 0, LVIS_FOCUSED | LVIS_SELECTED) ==
            LVIS_FOCUSED &&
        (unsigned long) SendMessageA(list, LVM_GETITEMSTATE, 1, LVIS_FOCUSED | LVIS_SELECTED) ==
            0) {
        checks |= APP_FOLDER_OPEN_FOCUS;
    }
    if (placed(windows[1], 22, 22, 210, 201) && placed(windows[2], 44, 44, 265, 219) &&
        placed(windows[3], 66, 66, 340, 340) && placed(windows[4], 88, 88, 424, 340) &&
        placed(windows[5], 0, 0, 265, 219)) {
        checks |= APP_FOLDER_OPEN_SIZES;
    }

    /*
     * Spelt otherwise: no second window, the first brought up (SW19), after
     * the call returns, 12-65 ms later (SV4). A look held up past 20 ms on a
     * loaded host cannot tell, and the window may be up by then.
     */
    int before = GetForegroundWindow() == windows[5];

    ShellExecuteA(0, "open", "c:\\fold", 0, 0, SW_SHOWNORMAL);

    unsigned long returned = GetTickCount();
    void *now = GetForegroundWindow();
    int unchanged = before && (now == windows[5] || GetTickCount() - returned >= 20);
    int lower = foreground_is(windows[0]);

    if (unchanged && lower) {
        checks |= APP_FOLDER_OPEN_LATER;
    }

    SetForegroundWindow(windows[4]);
    ShellExecuteA(0, "open", "C:\\FOLD\\", 0, 0, SW_SHOWNORMAL);
    if (lower && foreground_is(windows[0]) && cabinets() == 6) {
        checks |= APP_FOLDER_OPEN_SPELLINGS;
    }

    /* Minimized, it comes back as it was (SW19 iconic). */
    PostMessageA(windows[2], WM_SYSCOMMAND, SC_MINIMIZE, 0);
    for (unsigned long waited = 0; waited < WAIT_MS && !IsIconic(windows[2]); waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    ShellExecuteA(0, "open", "C:\\N05", 0, 0, SW_SHOWNORMAL);
    if (foreground_is(windows[2]) && !IsIconic(windows[2]) &&
        placed(windows[2], 44, 44, 265, 219)) {
        checks |= APP_FOLDER_OPEN_RESTORED;
    }

    /* Backspace in Fold brings up C:\'s window, and makes none (SW20:8-13). */
    SetForegroundWindow(windows[0]);
    foreground_is(windows[0]);
    key(VK_BACK);
    if (foreground_is(windows[5]) && cabinets() == 6) {
        checks |= APP_FOLDER_OPEN_PARENT;
    }

    /* Closed, every window goes; opened again, each is on a new thread. */
    int all_gone = 1;

    for (int index = 0; index < 6; index++) {
        PostMessageA(windows[index], WM_CLOSE, 0, 0);
        all_gone = all_gone && gone(captions[index]);
    }

    int again = all_gone;

    for (int index = 0; index < 6 && again; index++) {
        void *window = open_folder(paths[index], captions[index]);

        again = window != 0 && GetWindowThreadProcessId(window, 0) != first_threads[index];
        if (window != 0) {
            PostMessageA(window, WM_CLOSE, 0, 0);
            again = again && gone(captions[index]);
        }
    }
    if (again) {
        checks |= APP_FOLDER_OPEN_CLOSED;
    }

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
