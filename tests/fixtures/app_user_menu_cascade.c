/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Menus by level, as Windows 95 opens them (Q82MENU): Right on a popup item
 * opens its menu beside it, 6 pixels inside its parent and 3 above its item,
 * with the first item selected, in a window of its own the bar's window
 * owns; Left closes it, its parent's item announced again; Enter on a
 * command in it ends the loop with the command posted. In a popup menu
 * alone a press on a popup item opens it at once with nothing selected, and
 * WM_ENTERIDLE names a level only from then on, the parent's while the new
 * level has nothing selected; a click on the new level's item chooses it, and the last error reads 0. The pointer resting on a
 * popup item opens its level by itself once 8 steps of 55 ms have passed
 * (82D:86-92), and so does one the keyboard had selected already: File
 * opened from the keyboard, Open first and selected, the pointer resting on
 * it (SHOTSW16). A TPMPARAMS of another size than its own is refused with no
 * loop and the last error kept (82:847-858). Each step is taken from the
 * owner's WM_ENTERIDLE. It reports what it found in its exit status
 * (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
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
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall SetMenu(void *hWnd, void *hMenu);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent, unsigned int uElapse,
                                                    void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                  int nReserved, void *hWnd,
                                                  const void *prcRect);
__declspec(dllimport) int __stdcall TrackPopupMenuEx(void *hMenu, unsigned int uFlags, int x, int y,
                                                    void *hWnd, const void *lptpm);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                unsigned long dy, unsigned long dwData,
                                                unsigned long dwExtraInfo);

#define KEYED_TIMER 7U
#define WM_TIMER 0x0113U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MF_STRING 0x0000
#define MF_POPUP 0x0010
#define MF_HILITE 0x0080
#define TPM_RETURNCMD 0x0100
#define PM_REMOVE 0x0001
#define WM_COMMAND 0x0111
#define WM_SYSCOMMAND 0x0112
#define WM_INITMENUPOPUP 0x0117
#define WM_MENUSELECT 0x011F
#define WM_ENTERIDLE 0x0121
#define SC_KEYMENU 0xF100
#define MN_GETHMENU 0x01E1
#define GW_OWNER 4
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define SCAN_RETURN 0x1C
#define SCAN_LEFT 0x4B
#define SCAN_RIGHT 0x4D
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define ITEM_ONE 301
#define ITEM_INNER 401
#define SENTINEL 0x5EED

static void *window_m;
static void *file_menu;
static void *open_menu;
static void *sub_menu;
static void *alone_menu;
static int keys_step;
static int mouse_step;
static unsigned long checks;
static void *level1;
static void *level2;
static int opened_open;
static int announced;
static int left_pressed;
static int hover_step = -1;
static int keyed_step = -1;
static void *keyed_file;
static unsigned long hover_start;
static void *hover_system;

static void tap(unsigned char vk, unsigned char scan, unsigned long flags)
{
    keybd_event(vk, scan, flags, 0);
    keybd_event(vk, scan, flags | KEYEVENTF_KEYUP, 0);
}

/* A click at a pixel, the absolute position scaled to 65536 across the screen. */
static void click(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, (unsigned long) (x * 65536L / 640L + 51),
                (unsigned long) (y * 65536L / 480L + 68), 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static int level_shown(void *hwnd, void *owner, void *menu)
{
    return hwnd != 0 && IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == owner &&
           (void *) SendMessageA(hwnd, MN_GETHMENU, 0, 0) == menu;
}

static void keys_idle(void *named)
{
    RECT first;
    RECT second;

    switch (keys_step++) {
    case 0:
        level1 = named;
        tap(VK_RIGHT, SCAN_RIGHT, KEYEVENTF_EXTENDEDKEY);
        break;
    case 1:
        level2 = named;
        if (level2 != level1 && level_shown(level2, window_m, open_menu) && opened_open &&
            GetWindowRect(level1, &first) && GetWindowRect(level2, &second) &&
            second.left == first.right - 6 && second.top == first.top) {
            checks |= APP_USER_MENU_CASCADE_KEYS_OPEN;
        }
        left_pressed = 1;
        tap(VK_LEFT, SCAN_LEFT, KEYEVENTF_EXTENDEDKEY);
        break;
    case 2:
        if (named == level1 && !IsWindow(level2) && announced) {
            checks |= APP_USER_MENU_CASCADE_KEYS_BACK;
        }
        tap(VK_RIGHT, SCAN_RIGHT, KEYEVENTF_EXTENDEDKEY);
        break;
    case 3:
        tap(VK_RETURN, SCAN_RETURN, 0);
        break;
    default:
        break;
    }
}

static void mouse_idle(void *named)
{
    RECT inner;

    switch (mouse_step++) {
    case 0:
        if (named == 0) {
            click(110, 110);
        }
        break;
    case 1:
        level2 = FindWindowA("#32768", 0);
        if (named != 0 && named != level2 &&
            (void *) SendMessageA(named, MN_GETHMENU, 0, 0) == alone_menu &&
            level_shown(level2, window_m, sub_menu)) {
            checks |= APP_USER_MENU_CASCADE_MOUSE_OPEN;
        }
        if (GetWindowRect(level2, &inner)) {
            click(inner.left + 10, inner.top + 11);
        }
        break;
    default:
        break;
    }
}

/* The pointer moved onto Sub and left there; its level opens with no click, after the delay. */
static void hover_idle(void)
{
    void *top = FindWindowA("#32768", 0);
    RECT first;

    if (hover_step == 0) {
        hover_step = 1;
        hover_start = GetTickCount();
        mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, 110UL * 65536UL / 640UL + 51,
                    110UL * 65536UL / 480UL + 68, 0, 0);
        return;
    }
    if (hover_step == 1 && level_shown(top, window_m, sub_menu) && top != hover_system &&
        GetWindowRect(top, &first)) {
        hover_step = 2;
        if (GetTickCount() - hover_start >= 6UL * 55UL) {
            checks |= APP_USER_MENU_CASCADE_HOVER;
        }
        tap(VK_ESCAPE, SCAN_ESCAPE, 0);
        tap(VK_ESCAPE, SCAN_ESCAPE, 0);
    }
}

/* The pointer moved onto File's Open, which the keyboard selected; its level opens by itself. */
static void keyed_idle(void *named)
{
    RECT popup;
    void *top = FindWindowA("#32768", 0);

    if (keyed_step == 0 && named != 0 && GetWindowRect(named, &popup)) {
        keyed_step = 1;
        keyed_file = named;
        mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                    (unsigned long) (popup.left + 20) * 65536UL / 640UL + 51,
                    (unsigned long) (popup.top + 11) * 65536UL / 480UL + 68, 0, 0);
        return;
    }
    if (keyed_step == 1 && top != keyed_file && level_shown(top, window_m, open_menu)) {
        keyed_step = 2;
        checks |= APP_USER_MENU_CASCADE_KEYED_HOVER;
        tap(VK_ESCAPE, SCAN_ESCAPE, 0);
        tap(VK_ESCAPE, SCAN_ESCAPE, 0);
        tap(VK_ESCAPE, SCAN_ESCAPE, 0);
    }
}

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE && keyed_step >= 0) {
        keyed_idle((void *) lparam);
        return 0;
    }
    /* A level that never opens ends the step: the menu is closed for good. */
    if (message == WM_TIMER && wparam == KEYED_TIMER) {
        KillTimer(hwnd, KEYED_TIMER);
        if (keyed_step == 1) {
            keyed_step = 3;
            tap(VK_ESCAPE, SCAN_ESCAPE, 0);
            tap(VK_ESCAPE, SCAN_ESCAPE, 0);
            tap(VK_ESCAPE, SCAN_ESCAPE, 0);
        }
        return 0;
    }
    if (message == WM_ENTERIDLE && hover_step >= 0) {
        hover_idle();
        return 0;
    }
    if (message == WM_ENTERIDLE && keys_step >= 0 && mouse_step < 0) {
        keys_idle((void *) lparam);
        return 0;
    }
    if (message == WM_ENTERIDLE && mouse_step >= 0 && hover_step < 0) {
        mouse_idle((void *) lparam);
        return 0;
    }
    if (message == WM_INITMENUPOPUP && (void *) wparam == open_menu && lparam == 0) {
        opened_open = 1;
    }
    /* Left closes Open's level: File's item is announced again, still a selected popup item. */
    if (message == WM_MENUSELECT && left_pressed && (void *) lparam == file_menu &&
        wparam == (((unsigned int) (MF_POPUP | MF_HILITE)) << 16)) {
        announced = 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    void *bar;
    void *alone;
    void *system_window = FindWindowA("#32768", 0);
    int chosen;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) m_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MENU_CASCADE";
    RegisterClassA(&window_class);
    window_m = CreateWindowExA(0, "F95_MENU_CASCADE", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300,
                               0, 0, GetModuleHandleA(0), 0);
    bar = CreateMenu();
    file_menu = CreatePopupMenu();
    open_menu = CreatePopupMenu();
    AppendMenuA(open_menu, MF_STRING, ITEM_ONE, "&One");
    AppendMenuA(open_menu, MF_STRING, 302, "&Two");
    AppendMenuA(file_menu, MF_POPUP, (unsigned int) open_menu, "&Open");
    AppendMenuA(file_menu, MF_STRING, 102, "&Close");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file_menu, "&File");
    SetMenu(window_m, bar);
    ShowWindow(window_m, SW_SHOW);

    mouse_step = -1;
    SendMessageA(window_m, WM_SYSCOMMAND, SC_KEYMENU, 'f');
    keys_step = -1;
    if (PeekMessageA(&message, window_m, WM_COMMAND, WM_COMMAND, PM_REMOVE) &&
        message.wParam == ITEM_ONE && FindWindowA("#32768", 0) == system_window &&
        !IsWindowVisible(system_window) && !IsWindow(level2)) {
        checks |= APP_USER_MENU_CASCADE_KEYS_CHOOSE;
    }

    alone = CreatePopupMenu();
    alone_menu = alone;
    sub_menu = CreatePopupMenu();
    AppendMenuA(sub_menu, MF_STRING, ITEM_INNER, "Inner");
    AppendMenuA(sub_menu, MF_STRING, 402, "Inner2");
    AppendMenuA(alone, MF_POPUP, (unsigned int) sub_menu, "Sub");
    AppendMenuA(alone, MF_STRING, 403, "Plain");
    mouse_step = 0;
    SetLastError(SENTINEL);
    chosen = TrackPopupMenu(alone, TPM_RETURNCMD, 100, 100, 0, window_m, 0);
    if (chosen == ITEM_INNER && GetLastError() == 0) {
        checks |= APP_USER_MENU_CASCADE_MOUSE_CHOOSE;
    }

    mouse_step = -2;
    hover_system = system_window;
    hover_step = 0;
    TrackPopupMenu(alone, TPM_RETURNCMD, 100, 100, 0, window_m, 0);
    hover_step = -1;

    {
        unsigned long params[6] = {24, 0, 0, 10, 10, 0};

        SetLastError(SENTINEL);
        if (!TrackPopupMenuEx(alone, TPM_RETURNCMD, 100, 100, window_m, params) &&
            GetLastError() == SENTINEL) {
            checks |= APP_USER_MENU_CASCADE_PARAMS;
        }
    }

    /* File from the keyboard again, Open selected, and the pointer resting on it. */
    SetMenu(window_m, bar);
    keyed_step = 0;
    SetTimer(window_m, KEYED_TIMER, 2000, 0);
    SendMessageA(window_m, WM_SYSCOMMAND, SC_KEYMENU, 'f');
    keyed_step = -1;
    KillTimer(window_m, KEYED_TIMER);

    DestroyMenu(alone);
    DestroyWindow(window_m);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
