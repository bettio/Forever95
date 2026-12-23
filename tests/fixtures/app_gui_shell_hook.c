/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a shell hears, as run 9's Q84HOOK and Q83TRAY measured it on Windows
 * 95: RegisterShellHook's answers by type, and the registered "SHELLHOOK"
 * message a listening window is posted, only while minimized windows are
 * hidden as a taskbar asks: a window shown, activated, retitled and hidden
 * tells 1, 4, 6 and 2 in that order; an owned window and a tool window tell
 * nothing of themselves; a forgotten listener hears nothing more. An
 * activation is told with the window at the end of the owners, so that a
 * program's button stands for its boxes too. A window's new icon tells 6 too,
 * but not one that changes nothing it shows (PROVISIONAL). And the shell's
 * desktop, which a click activates where it is: a window over it stays over
 * it.
 */

#include "app_checks.h"
#include "app_support.h"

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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

typedef struct
{
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                          void *pvParam, unsigned int fWinIni);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                unsigned long dy, unsigned long dwData,
                                                unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall WindowFromPoint(POINT Point);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define SW_HIDE 0
#define SW_SHOW 5
#define SW_SHOWNOACTIVATE 4
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define PM_REMOVE 0x0001U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 8
#define WM_SETICON 0x0080U
#define ICON_SMALL 0U
#define ICON_BIG 1U
#define IDI_APPLICATION ((const char *) 32512)
#define IDI_HAND ((const char *) 32513)

#define ACTIVATED 0x0004UL
#define ACTIVATED_FULL_SCREEN 0x8004UL

/* The messages the listener heard, a code and a window each. */
#define HEARD_CAPACITY 16

static unsigned int shellhook;
static unsigned long heard_code[HEARD_CAPACITY];
static void *heard_window[HEARD_CAPACITY];
static int heard_count;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shellhook && shellhook != 0 && heard_count < HEARD_CAPACITY) {
        heard_code[heard_count] = wparam;
        heard_window[heard_count] = (void *) lparam;
        heard_count++;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static int arrange(int how)
{
    MINIMIZEDMETRICS metrics;

    app_fill(&metrics, 0, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = how;

    return SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
}

static int heard_is(int index, unsigned long code, void *window)
{
    return index < heard_count && heard_code[index] == code && heard_window[index] == window;
}

static void *shown(unsigned long extended, void *owner, int left, int width, int height)
{
    void *window = CreateWindowExA(extended, "F95_SHELL_HOOK", "s", WS_POPUP | WS_VISIBLE, left, left,
                                   width, height, owner, 0, GetModuleHandleA(0), 0);

    pump();

    return window;
}

/* Whether bringing @p window to the front is told as @p code about @p told, and as nothing else. */
static int told_as(void *window, unsigned long code, void *told)
{
    heard_count = 0;
    SetForegroundWindow(window);
    pump();

    return heard_count == 1 && heard_is(0, code, told) && GetForegroundWindow() == window;
}

/*
 * A box a program's window owns is told as that window, disabled or not, and
 * so is a box of the box's and a tool window it owns; a tool window that
 * nothing owns as no window at all (Q95HOOK2). While the window that owns it
 * is hidden, nothing is told. A box over a window that takes the whole screen
 * leaves the taskbar under it, and so does an owned window that takes it, but
 * no tool window: the shell's own desktop is one.
 */
static int owners_told(void)
{
    void *other = shown(0, 0, 300, 100, 80);
    void *window = shown(0, 0, 40, 200, 120);
    void *box = shown(0, window, 60, 80, 60);
    void *inner = shown(0, box, 80, 80, 60);
    void *bar = shown(WS_EX_TOOLWINDOW, window, 100, 80, 60);
    void *tool = shown(WS_EX_TOOLWINDOW, 0, 120, 80, 60);
    int good = told_as(other, ACTIVATED, other) && told_as(box, ACTIVATED, window) &&
               told_as(other, ACTIVATED, other) && told_as(inner, ACTIVATED, window) &&
               told_as(other, ACTIVATED, other) && told_as(bar, ACTIVATED, window) &&
               told_as(tool, ACTIVATED, 0);

    EnableWindow(window, 0);
    good = good && told_as(other, ACTIVATED, other) && told_as(box, ACTIVATED, window);

    ShowWindow(window, SW_HIDE);
    SetForegroundWindow(other);
    pump();
    heard_count = 0;
    SetForegroundWindow(inner);
    pump();
    good = good && GetForegroundWindow() == inner && heard_count == 0;

    void *whole = shown(0, 0, 0, 640, 480);
    void *over = shown(0, whole, 60, 80, 60);
    void *cover = shown(0, other, 0, 640, 480);
    void *veil = shown(WS_EX_TOOLWINDOW, 0, 0, 640, 480);

    good = good && told_as(other, ACTIVATED, other) &&
           told_as(over, ACTIVATED_FULL_SCREEN, whole) && told_as(other, ACTIVATED, other) &&
           told_as(whole, ACTIVATED_FULL_SCREEN, whole) && told_as(other, ACTIVATED, other) &&
           told_as(cover, ACTIVATED_FULL_SCREEN, other) && told_as(veil, ACTIVATED, 0);

    DestroyWindow(veil);
    DestroyWindow(whole);
    DestroyWindow(tool);
    DestroyWindow(window);
    DestroyWindow(other);
    pump();

    return good;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_SHELL_HOOK";
    RegisterClassA(&window_class);
    shellhook = RegisterWindowMessageA("SHELLHOOK");

    void *listener = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_SHELL_HOOK", "tray", WS_POPUP, 0, 452,
                                     640, 28, 0, 0, GetModuleHandleA(0), 0);
    void *desktop = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_SHELL_HOOK", "desktop", WS_POPUP, 0, 0,
                                    640, 480, 0, 0, GetModuleHandleA(0), 0);

    /* The answers by type (Q84HOOK 17-33): the task list's word is masked there. */
    long before = RegisterShellHook(listener, 4);
    long progman = RegisterShellHook(desktop, 2);
    long taskman = RegisterShellHook(listener, 3);
    long after = RegisterShellHook(listener, 4);
    long five = RegisterShellHook(listener, 5);

    if (before == 1 && progman == (long) desktop && taskman != 0 && after == 0 && five == 1) {
        checks |= APP_SHELL_HOOK_ANSWERS;
    }

    /* Under Program Manager's metrics a window heard nothing (Q84HOOK 19-24). */
    void *window = CreateWindowExA(0, "F95_SHELL_HOOK", "w", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                   40, 200, 120, 0, 0, GetModuleHandleA(0), 0);

    pump();
    DestroyWindow(window);
    pump();
    if (heard_count == 0) {
        checks |= APP_SHELL_HOOK_QUIET;
    }

    /* With minimized windows hidden: shown, activated, retitled, hidden (Q83TRAY 483-516). */
    arrange(ARW_HIDE);
    window = CreateWindowExA(0, "F95_SHELL_HOOK", "w", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             200, 120, 0, 0, GetModuleHandleA(0), 0);
    pump();
    SetWindowTextA(window, "retitled");
    pump();
    ShowWindow(window, SW_HIDE);
    pump();
    if (heard_is(0, 1, window) && heard_is(1, 4, window) && heard_is(2, 6, window) &&
        heard_is(3, 2, window)) {
        checks |= APP_SHELL_HOOK_TOLD;
    }

    /*
     * A new icon, small or big; the same one again, or a big one beside the
     * window's small one, tells nothing, nor does a hidden window's.
     */
    long application = (long) LoadIconA(0, IDI_APPLICATION);
    long hand = (long) LoadIconA(0, IDI_HAND);

    heard_count = 0;
    SendMessageA(window, WM_SETICON, ICON_BIG, application);
    pump();

    int hidden_heard = heard_count;

    ShowWindow(window, SW_SHOW);
    pump();
    heard_count = 0;
    SendMessageA(window, WM_SETICON, ICON_BIG, hand);
    SendMessageA(window, WM_SETICON, ICON_SMALL, application);
    SendMessageA(window, WM_SETICON, ICON_SMALL, application);
    SendMessageA(window, WM_SETICON, ICON_BIG, application);
    pump();
    if (hidden_heard == 0 && heard_count == 2 && heard_is(0, 6, window) &&
        heard_is(1, 6, window)) {
        checks |= APP_SHELL_HOOK_ICON;
    }

    /* An owned window and a tool window tell nothing of themselves (Q83TRAY 508-511). */
    heard_count = 0;

    void *owned = CreateWindowExA(0, "F95_SHELL_HOOK", "o", WS_POPUP | WS_VISIBLE, 60, 60, 80, 60,
                                  window, 0, GetModuleHandleA(0), 0);
    void *tool = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_SHELL_HOOK", "t", WS_POPUP | WS_VISIBLE,
                                 80, 80, 80, 60, 0, 0, GetModuleHandleA(0), 0);

    pump();
    DestroyWindow(owned);
    DestroyWindow(tool);
    pump();

    int owned_heard = 0;

    for (int index = 0; index < heard_count; index++) {
        if (heard_window[index] == owned || heard_window[index] == tool) {
            owned_heard = 1;
        }
    }
    if (owned != 0 && tool != 0 && !owned_heard) {
        checks |= APP_SHELL_HOOK_SILENT;
    }

    if (owners_told()) {
        checks |= APP_SHELL_HOOK_OWNERS;
    }

    /* Forgotten, a listener hears nothing more (Q83TRAY 519-521). */
    RegisterShellHook(listener, 0);
    heard_count = 0;
    DestroyWindow(window);
    pump();
    if (heard_count == 0) {
        checks |= APP_SHELL_HOOK_FORGOTTEN;
    }

    /*
     * A click on the shell's desktop activates it where it is, at the bottom:
     * a window over it stays over it (Q83TRAY 40-41).
     */
    ShowWindow(desktop, SW_SHOWNOACTIVATE);

    void *over = CreateWindowExA(0, "F95_SHELL_HOOK", "over", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100,
                                 100, 200, 120, 0, 0, GetModuleHandleA(0), 0);
    POINT middle = {200, 160};

    pump();
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, 500UL * 65536UL / 640UL,
                400UL * 65536UL / 480UL, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    for (int round = 0; round < 10 && GetForegroundWindow() != desktop; round++) {
        Sleep(20);
        pump();
    }
    if (over != 0 && GetForegroundWindow() == desktop && WindowFromPoint(middle) == over) {
        checks |= APP_SHELL_HOOK_UNDER;
    }
    DestroyWindow(over);

    arrange(0);
    RegisterShellHook(desktop, 0);
    DestroyWindow(desktop);
    DestroyWindow(listener);
    pump();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
