/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The windows menus open in, as Windows 95 keeps them (Q82MENU lv2): one of
 * class #32768 exists before any menu, hidden and no thread of this
 * program's; a menu bar's popup opens in it, the menu thread's and owned by
 * the bar's window while shown, and it goes back as it was. A popup menu
 * alone opens in a window made for it, owned by no window, gone when the
 * menu closes. Each answers MN_GETHMENU with its menu. Each menu is ended
 * with Escape from the owner's WM_ENTERIDLE. Where a menu's items are
 * answers as Q82MEX found: a bar's on the screen, 18 pixels high, a closed
 * popup's an empty rectangle, and HiliteMenuItem marks an item MF_HILITE.
 * It reports what it found in its exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance,
                                                     void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall SetMenu(void *hWnd, void *hMenu);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                  int nReserved, void *hWnd,
                                                  const void *prcRect);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                      unsigned long *lpdwProcessId);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) unsigned long __stdcall GetClassLongA(void *hWnd, int nIndex);
typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) int __stdcall GetMenuItemRect(void *hWnd, void *hMenu, unsigned int uItem,
                                                   RECT *lprcItem);
__declspec(dllimport) int __stdcall MenuItemFromPoint(void *hWnd, void *hMenu, long x, long y);
__declspec(dllimport) int __stdcall HiliteMenuItem(void *hWnd, void *hMenu, unsigned int uItem,
                                                  unsigned int uHilite);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                         unsigned int uFlags);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MF_STRING 0x0000
#define MF_POPUP 0x0010
#define TPM_RETURNCMD 0x0100
#define WM_SYSCOMMAND 0x0112
#define WM_ENTERIDLE 0x0121
#define SC_KEYMENU 0xF100
#define MN_GETHMENU 0x01E1
#define GW_OWNER 4
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GCL_STYLE (-26)
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002
#define HIDDEN_STYLE 0x84800000L
#define SHOWN_STYLE 0x94800000L
#define MENU_EX_STYLE 0x00000189L
#define MENU_CLASS_STYLE 0x00000808UL

static void *window_m;
static void *file_menu;
static void *alone_menu;
static void *system_window;
static int in_bar;
static int in_alone;
static int bar_seen;
static int alone_seen;
static void *alone_window;

static void escape(void)
{
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
}

static int no_thread_here(void *hwnd)
{
    unsigned long pid = 0;
    unsigned long tid = GetWindowThreadProcessId(hwnd, &pid);

    return tid != GetCurrentThreadId() && pid != GetCurrentProcessId();
}

static int ours_shown(void *hwnd, void *owner, void *menu)
{
    unsigned long pid = 0;

    return IsWindowVisible(hwnd) && GetWindowThreadProcessId(hwnd, &pid) == GetCurrentThreadId() &&
           pid == GetCurrentProcessId() && GetWindow(hwnd, GW_OWNER) == owner &&
           GetWindowLongA(hwnd, GWL_STYLE) == SHOWN_STYLE &&
           GetWindowLongA(hwnd, GWL_EXSTYLE) == MENU_EX_STYLE &&
           (void *) SendMessageA(hwnd, MN_GETHMENU, 0, 0) == menu;
}

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE && in_bar) {
        if (!bar_seen) {
            bar_seen = (void *) lparam == system_window &&
                               ours_shown(system_window, window_m, file_menu)
                           ? 1
                           : -1;
            /* One Escape closes the popup, the second leaves the bar. */
            escape();
            escape();
        }
        return 0;
    }
    if (message == WM_ENTERIDLE && in_alone) {
        if (!alone_seen) {
            alone_window = FindWindowA("#32768", 0);
            alone_seen = lparam == 0 && alone_window != system_window &&
                                 ours_shown(alone_window, 0, alone_menu)
                             ? 1
                             : -1;
            escape();
        }
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int hidden_as_before(void)
{
    return system_window != 0 && !IsWindowVisible(system_window) &&
           no_thread_here(system_window) && GetWindow(system_window, GW_OWNER) == 0 &&
           GetWindowLongA(system_window, GWL_STYLE) == HIDDEN_STYLE &&
           GetWindowLongA(system_window, GWL_EXSTYLE) == MENU_EX_STYLE &&
           GetClassLongA(system_window, GCL_STYLE) == MENU_CLASS_STYLE;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;
    void *bar;

    system_window = FindWindowA("#32768", 0);
    if (hidden_as_before()) {
        checks |= APP_USER_MENU_LEVELS_SYSTEM;
    }

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) m_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MENU_LEVELS";
    RegisterClassA(&window_class);
    window_m = CreateWindowExA(0, "F95_MENU_LEVELS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               0, GetModuleHandleA(0), 0);
    bar = CreateMenu();
    file_menu = CreatePopupMenu();
    AppendMenuA(file_menu, MF_STRING, 101, "&Open");
    AppendMenuA(file_menu, MF_STRING, 102, "&Close");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file_menu, "&File");
    SetMenu(window_m, bar);
    ShowWindow(window_m, SW_SHOW);

    in_bar = 1;
    SendMessageA(window_m, WM_SYSCOMMAND, SC_KEYMENU, 'f');
    in_bar = 0;
    if (bar_seen == 1) {
        checks |= APP_USER_MENU_LEVELS_BAR;
    }
    if (hidden_as_before() && FindWindowA("#32768", 0) == system_window) {
        checks |= APP_USER_MENU_LEVELS_BACK;
    }

    alone_menu = CreatePopupMenu();
    AppendMenuA(alone_menu, MF_STRING, 201, "Alone");
    in_alone = 1;
    TrackPopupMenu(alone_menu, TPM_RETURNCMD, 100, 100, 0, window_m, 0);
    in_alone = 0;
    if (alone_seen == 1) {
        checks |= APP_USER_MENU_LEVELS_ALONE;
    }
    if (alone_window != 0 && !IsWindow(alone_window) && hidden_as_before()) {
        checks |= APP_USER_MENU_LEVELS_GONE;
    }

    {
        RECT item;
        RECT closed;
        RECT untouched = {1, 2, 3, 4};

        if (GetMenuItemRect(window_m, bar, 0, &item) && item.bottom - item.top == 18 &&
            item.right > item.left &&
            MenuItemFromPoint(window_m, bar, (item.left + item.right) / 2, item.top + 5) == 0 &&
            MenuItemFromPoint(window_m, bar, item.left - 100, item.top - 100) == -1 &&
            GetMenuItemRect(window_m, file_menu, 0, &closed) && closed.left == closed.right &&
            closed.top == closed.bottom && !GetMenuItemRect(window_m, bar, 9, &untouched) &&
            !GetMenuItemRect(0, bar, 0, &untouched) && untouched.left == 1 &&
            HiliteMenuItem(window_m, file_menu, 1, 0x0400 | 0x0080) &&
            (GetMenuState(file_menu, 1, 0x0400) & 0x0080) != 0 &&
            HiliteMenuItem(window_m, file_menu, 1, 0x0400) &&
            (GetMenuState(file_menu, 1, 0x0400) & 0x0080) == 0 &&
            HiliteMenuItem(window_m, file_menu, 9, 0x0400) && !HiliteMenuItem(0, bar, 0, 0x0400)) {
            checks |= APP_USER_MENU_LEVELS_RECTS;
        }
    }

    DestroyMenu(alone_menu);
    DestroyWindow(window_m);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
