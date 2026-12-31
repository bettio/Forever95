/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window made while a menu bar's menu is open, owned by the window that menu
 * is shown in, which every menu bar and system menu shares and the menu's
 * window owns. It stays when the menu closes, and then its own system menu is
 * opened. Each line says what is looked at, and 1 where it is so. Windows 95
 * says the same up to there, and ends the program with an illegal operation.
 */

#include "app_support.h"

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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
/* WS_POPUP, WS_CAPTION and WS_SYSMENU. */
#define WITH_SYSTEM_MENU 0x80C80000UL
#define WM_SYSCOMMAND 0x0112U
#define WM_ENTERIDLE 0x0121U
#define MSGF_MENU 2U
#define SC_KEYMENU 0xF100U
#define MF_POPUP 0x0010U
#define GW_OWNER 4U
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define VK_ESCAPE 0x1BU
#define ESCAPE_KEY 0x01U
#define KEYEVENTF_KEYUP 2UL
#define PM_REMOVE 1U
#define SW_SHOW 5

static void *bar_owner;
static void *made;
static void *shared;
static void *menu_shown;

static void say(const char *what, int so)
{
    static const char end[2][4] = {" 0\r\n", " 1\r\n"};
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), what, app_strlen(what), &written, 0);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), end[so != 0], sizeof(end[0]), &written, 0);
}

static void *make(const char *title, unsigned long style, int at, void *owner, void *menu)
{
    return CreateWindowExA(0, "MenuOwner", title, style, at, at, 200, 120, owner, menu,
                           GetModuleHandleA(0), 0);
}

static void *owner_of(void *hwnd)
{
    return GetWindow(hwnd, GW_OWNER);
}

/* The first menu is @p hwnd's, and the second the window's that was made while that showed. */
static void menu_is_open(void *hwnd, void *shown)
{
    menu_shown = shown;
    if (hwnd == bar_owner) {
        say("its menu shows in the window that all share", shown == shared);
        made = make("made", WITH_SYSTEM_MENU, 120, shown, 0);
        say("which it owns, and which owns another now",
            owner_of(shown) == hwnd && made != 0 && owner_of(made) == shown);
    } else {
        say("its own menu shows in one of its own", shown != shared && owner_of(shown) == made);
        SetActiveWindow(bar_owner);
        say("the owner goes to the front meanwhile",
            SetWindowPos(made, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE) &&
                GetActiveWindow() == made);
    }
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE && wparam == MSGF_MENU) {
        if (menu_shown == 0) {
            menu_is_open(hwnd, (void *) lparam);
        }
        keybd_event(VK_ESCAPE, ESCAPE_KEY, 0, 0);
        keybd_event(VK_ESCAPE, ESCAPE_KEY, KEYEVENTF_KEYUP, 0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* A window's menu opened by its letter, and left by the Esc typed at each WM_ENTERIDLE. */
static void open_menu(void *hwnd, char letter)
{
    MSG message;

    menu_shown = 0;
    SendMessageA(hwnd, WM_SYSCOMMAND, SC_KEYMENU, letter);
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    void *bar = CreateMenu();
    void *menu = CreatePopupMenu();

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "MenuOwner";
    (void) RegisterClassA(&wc);
    AppendMenuA(menu, 0, 1, "One");
    AppendMenuA(bar, MF_POPUP, (unsigned int) menu, "&Menu");
    bar_owner = make("bar", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 0, bar);

    shared = FindWindowA("#32768", 0);
    open_menu(bar_owner, 'm');
    say("closed, that one stays and is still owned by it",
        !IsWindowVisible(shared) && owner_of(shared) == 0 && IsWindow(made) &&
            owner_of(made) == shared);

    /* Windows 95 opens the active window's, so the one made is that. */
    ShowWindow(made, SW_SHOW);
    open_menu(made, ' ');
    say("which goes as the menu closes", !IsWindow(menu_shown) && IsWindow(made));
    say("and the owner goes", DestroyWindow(made) && !IsWindow(made));
    ExitProcess(0);
}
