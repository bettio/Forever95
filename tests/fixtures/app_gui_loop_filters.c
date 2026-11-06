/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The window system's own loops hand what they take to the message filters,
 * each with its MSGF_ code: a popup menu's, a message box's, a keyboard
 * move's, and IsDialogMessageA's, where a filter that takes the message
 * answers for it. A filter that takes nothing changes nothing. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const void *prcRect);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall IsDialogMessageA(void *hDlg, MSG *lpMsg);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hMod,
                                                       unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);

#define WM_KEYDOWN 0x0100U
#define WM_SYSCOMMAND 0x0112U
#define WM_USER 0x0400U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MF_STRING 0x0000U
#define TPM_RETURNCMD 0x0100U
#define MB_OK 0x0000U
#define IDOK 1
#define SC_MOVE 0xF010U
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define WH_MSGFILTER (-1)
#define MSGF_DIALOGBOX 0
#define MSGF_MESSAGEBOX 1
#define MSGF_MENU 2
#define MSGF_MOVE 3

static unsigned long codes_seen;
static unsigned int last_message;
static int take_dialog;

/* Notes each loop's code; takes only IsDialogMessageA's message when told to. */
static long __stdcall filter(int code, unsigned int wparam, long lparam)
{
    (void) wparam;
    if (code >= 0 && code < 32) {
        codes_seen |= 1UL << code;
    }
    last_message = lparam != 0 ? ((const MSG *) lparam)->message : 0;
    return code == MSGF_DIALOGBOX && take_dialog ? 1 : 0;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void tap(unsigned char vk, unsigned char scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    unsigned long checks = 0;
    void *window;
    void *hook;
    void *menu;
    int answer;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_LOOPS";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_LOOPS", "loops", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0, 0,
                             GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);
    hook = SetWindowsHookExA(WH_MSGFILTER, (void *) filter, 0, GetCurrentThreadId());

    menu = CreatePopupMenu();
    AppendMenuA(menu, MF_STRING, 301, "&One");
    tap(VK_ESCAPE, 0x01);
    codes_seen = 0;
    answer = TrackPopupMenu(menu, TPM_RETURNCMD, 100, 100, 0, window, 0);
    if (answer == 0 && (codes_seen & (1UL << MSGF_MENU)) != 0) {
        checks |= APP_GUI_LOOPS_MENU;
    }
    DestroyMenu(menu);

    tap(VK_RETURN, 0x1C);
    codes_seen = 0;
    answer = MessageBoxA(window, "filtered", "box", MB_OK);
    if (answer == IDOK && (codes_seen & (1UL << MSGF_MESSAGEBOX)) != 0) {
        checks |= APP_GUI_LOOPS_MESSAGE_BOX;
    }

    tap(VK_ESCAPE, 0x01);
    codes_seen = 0;
    SendMessageA(window, WM_SYSCOMMAND, SC_MOVE, 0);
    if ((codes_seen & (1UL << MSGF_MOVE)) != 0) {
        checks |= APP_GUI_LOOPS_MOVE;
    }

    message.hwnd = window;
    message.message = WM_USER + 9;
    message.wParam = 0;
    message.lParam = 0;
    message.time = 0;
    message.x = 0;
    message.y = 0;
    codes_seen = 0;
    take_dialog = 1;
    answer = IsDialogMessageA(window, &message);
    if (answer != 0 && codes_seen == (1UL << MSGF_DIALOGBOX) && last_message == WM_USER + 9) {
        checks |= APP_GUI_LOOPS_DIALOG;
    }

    if (hook != 0 && UnhookWindowsHookEx(hook)) {
        checks |= APP_GUI_LOOPS_UNHOOKED;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
