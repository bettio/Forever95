/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The taskbar under a window over the whole screen, as Paint's View Bitmap
 * had it on Windows 95 (run 12's SHOTSPA8, PA39): under SHELL.EXE, a popup as
 * big as the screen with no system menu, once active, has the taskbar under
 * it, no longer topmost, though still over the shell's desktop, and a
 * button of its own on the taskbar, pushed, though it has no title; a
 * window of the usual kind made active brings the taskbar back on top; a
 * popup as big with a system menu leaves it there. Where the taskbar was,
 * the popup is drawn once the taskbar is under it (PA39: View Bitmap's
 * picture over the whole screen), though the taskbar goes there while the
 * popup is erasing itself: the popup ends that only then. It reports through
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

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

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(
    unsigned long dwExStyle, const char *lpClassName, const char *lpWindowName,
    unsigned long dwStyle, int X, int Y, int nWidth, int nHeight, void *hWndParent, void *hMenu,
    void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall WindowFromPoint(POINT Point);
__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_SYSMENU 0x00080000UL
#define WS_EX_TOPMOST 0x00000008UL
#define GW_HWNDNEXT 2U
#define TCM_GETITEMCOUNT 0x1304U
#define TCM_GETCURSEL 0x130BU
#define GWL_EXSTYLE (-20)
#define SW_SHOW 5
#define PM_REMOVE 0x0001U
#define WM_ERASEBKGND 0x0014U
#define WAIT_MS 30000UL
/* How long a window's erase waits for the taskbar at most. */
#define ERASE_MS 2000UL
#define POLL_MS 50UL
/* A point in the taskbar's row, 452 to 480 on the screen. */
#define TRAY_X 320L
#define TRAY_Y 466L

/* What the windows here are filled with. */
#define POPUP_COLOUR 0x000000FFUL

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);

static void *tray;
/* Whether the next window to erase itself waits, once it has, for the taskbar to go under it. */
static int erase_waits;

static int topmost(void *window)
{
    return ((unsigned long) GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    long result = DefWindowProcA(hwnd, message, wparam, lparam);

    if (message == WM_ERASEBKGND && erase_waits) {
        erase_waits = 0;
        for (unsigned long waited = 0; waited < ERASE_MS && topmost(tray); waited += POLL_MS) {
            Sleep(POLL_MS);
        }
    }

    return result;
}

/* The top-level window at the taskbar's row. */
static void *on_top_at_tray(void)
{
    POINT at = {TRAY_X, TRAY_Y};
    void *window = WindowFromPoint(at);

    while (window != 0 && GetParent(window) != 0) {
        window = GetParent(window);
    }

    return window;
}

/* Until the screen shows the popup's colour where the taskbar was. */
static int popup_at_tray(void)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *screen = GetDC(0);
        unsigned long colour = GetPixel(screen, TRAY_X, TRAY_Y);
        MSG message;

        ReleaseDC(0, screen);
        if (colour == POPUP_COLOUR) {
            return 1;
        }
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/* Until the taskbar is topmost and in front at its row, or is neither, as @p wanted says. */
static int tray_comes(int wanted, void *in_front)
{
    unsigned long start = GetTickCount();

    do {
        MSG message;

        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (topmost(tray) == wanted && on_top_at_tray() == (wanted ? tray : in_front)) {
            return 1;
        }
        Sleep(POLL_MS);
    } while (GetTickCount() - start < WAIT_MS);

    return 0;
}

/* The taskbar's buttons, a tab control in its task band as in Explorer's (SHOTSPA8, PA39). */
static void *task_tabs(void)
{
    void *band = FindWindowExA(tray, 0, "MSTaskSwWClass", 0);

    return band != 0 ? FindWindowExA(band, 0, "SysTabControl32", 0) : 0;
}

static long task_buttons(void)
{
    void *tabs = task_tabs();

    return tabs != 0 ? SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0) : -1;
}

/* Until the taskbar has @p wanted buttons, which a window's coming gives it a moment later. */
static int buttons_come(long wanted)
{
    unsigned long start = GetTickCount();

    do {
        MSG message;

        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (task_buttons() == wanted) {
            return 1;
        }
        Sleep(POLL_MS);
    } while (GetTickCount() - start < WAIT_MS);

    return 0;
}

static void *made(const char *title, unsigned long style, int x, int y, int width, int height)
{
    void *window = CreateWindowExA(0, "FullScreen", title, style, x, y, width, height, 0, 0,
                                   GetModuleHandleA(0), 0);

    if (window != 0) {
        ShowWindow(window, SW_SHOW);
        SetForegroundWindow(window);
    }

    return window;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    WNDCLASSA kind = {0};
    long buttons;
    void *usual;
    void *bitmap;
    void *menued;

    startup.cb = sizeof(startup);
    kind.lpfnWndProc = (void *) window_proc;
    kind.hInstance = GetModuleHandleA(0);
    kind.lpszClassName = "FullScreen";
    kind.hbrBackground = CreateSolidBrush(POPUP_COLOUR);
    if (!RegisterClassA(&kind) ||
        !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && (tray = FindWindowA("Shell_TrayWnd", 0)) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    usual = made("Usual", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200);
    if (tray != 0 && usual != 0 && tray_comes(1, 0)) {
        checks |= APP_FULL_SCREEN_TOPMOST;
    }

    /* As View Bitmap: 0x96000000, the whole screen, no system menu, no title. */
    buttons = buttons_come(1) ? 1 : -1;
    erase_waits = 1;
    bitmap = made("", WS_POPUP, 0, 0, 640, 480);
    if (bitmap != 0 && tray_comes(0, bitmap)) {
        checks |= APP_FULL_SCREEN_UNDER;
        if (popup_at_tray()) {
            checks |= APP_FULL_SCREEN_COVERED;
        }
    }
    if (bitmap != 0 && GetWindow(tray, GW_HWNDNEXT) == FindWindowA("Progman", 0)) {
        checks |= APP_FULL_SCREEN_OVER_DESKTOP;
    }
    if (bitmap != 0 && buttons >= 0 && buttons_come(buttons + 1) &&
        SendMessageA(task_tabs(), TCM_GETCURSEL, 0, 0) == buttons) {
        checks |= APP_FULL_SCREEN_BUTTON;
    }

    SetForegroundWindow(usual);
    if (tray_comes(1, 0)) {
        checks |= APP_FULL_SCREEN_BACK;
    }

    DestroyWindow(bitmap);
    menued = made("Menued", WS_POPUP | WS_SYSMENU, 0, 0, 640, 480);
    if (menued != 0 && tray_comes(1, 0)) {
        checks |= APP_FULL_SCREEN_MENUED;
    }

    DestroyWindow(menued);
    DestroyWindow(usual);
    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
