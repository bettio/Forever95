/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows 95's 0x0313, which Explorer sends the window of a task button
 * right-clicked (run 9's SHOTSA, A05): DefWindowProc opens the window's
 * system menu at the point, kept on the screen, with Maximize the default
 * where the keyboard's has Close. A second thread reads the menu while it is
 * open and presses Esc; the default is read once the menu has closed.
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetSystemMenu(void *hWnd, int bRevert);
__declspec(dllimport) unsigned int __stdcall GetMenuDefaultItem(void *hMenu, unsigned int fByPos,
                                                                unsigned int gmdiFlags);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_SYSCOMMAND 0x0112U
#define WM_POPUPSYSTEMMENU 0x0313U
#define SC_KEYMENU 0xF100U
#define SC_MAXIMIZE 0xF030U
#define SC_CLOSE 0xF060U
#define VK_ESCAPE 0x1BU
#define KEYEVENTF_KEYUP 0x0002UL

/* What the second thread saw of the open menu, and its default item once closed. */
static void *window;
static void *system_menu;
static volatile int menu_seen;
static unsigned int menu_default;
static RECT menu_rect;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Waits for the menu, reads it, and closes it with Esc. */
static unsigned long __stdcall reader(void *parameter)
{
    void *menu = 0;

    (void) parameter;
    for (int wait = 0; wait < 300 && (menu == 0 || !IsWindowVisible(menu)); wait++) {
        Sleep(10);
        menu = FindWindowA("#32768", 0);
    }
    if (menu != 0 && IsWindowVisible(menu)) {
        menu_seen = 1;
        GetWindowRect(menu, &menu_rect);
    }
    /* A keyboard's menu takes a second Esc to leave its menu mode (Q27KMENU). */
    for (int press = 0; press < 2; press++) {
        keybd_event(VK_ESCAPE, 0, 0, 0);
        keybd_event(VK_ESCAPE, 0, KEYEVENTF_KEYUP, 0);
        Sleep(50);
    }

    return 0;
}

/* @p message sent to the window while the reader looks on. */
static void opened_by(unsigned int message, unsigned int wparam, long lparam)
{
    unsigned long id;
    void *thread;

    menu_seen = 0;
    menu_default = 0;
    thread = CreateThread(0, 0, reader, 0, 0, &id);
    SendMessageA(window, message, wparam, lparam);
    WaitForSingleObject(thread, 10000);
    CloseHandle(thread);
    menu_default = GetMenuDefaultItem(system_menu, 0, 0);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_TASK_MENU";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_TASK_MENU", "task", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60,
                             60, 300, 200, 0, 0, GetModuleHandleA(0), 0);
    /* The window's own copy of the system menu, which each menu below opens with. */
    system_menu = GetSystemMenu(window, 0);

    /* At 100,470 the menu would leave the screen: it ends at 480 instead (A05). */
    opened_by(WM_POPUPSYSTEMMENU, 0, (470L << 16) | 100L);
    if (menu_seen && menu_rect.left == 100 && menu_rect.bottom == 480) {
        checks |= APP_TASK_MENU_PLACED;
    }
    if (menu_seen && menu_default == SC_MAXIMIZE) {
        checks |= APP_TASK_MENU_DEFAULT;
    }

    /*
     * The system menu readied from the keyboard has Close the default again,
     * Maximize no longer marked (its popup shows no window the reader finds,
     * so only the default is read).
     */
    opened_by(WM_SYSCOMMAND, SC_KEYMENU, ' ');
    if (menu_default == SC_CLOSE) {
        checks |= APP_TASK_MENU_KEYBOARD;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
