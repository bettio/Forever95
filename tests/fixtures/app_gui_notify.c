/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Three small USER32 calls COMCTL32 imports, with the answers Q43USER saw
 * Windows 95 give. SendNotifyMessageA sends to a window of the caller's own
 * thread at once and leaves another thread's window to that thread;
 * SetLastErrorEx keeps the code alone; and TrackPopupMenu answers TRUE for
 * a popup Esc closes as for one whose choice it posts. It reports what it
 * found in its exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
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
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const void *prcRect);
__declspec(dllimport) int __stdcall SendNotifyMessageA(void *hWnd, unsigned int Msg,
                                                       unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall SetLastErrorEx(unsigned long dwErrCode,
                                                    unsigned long dwType);

#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define WM_TIMER 0x0113U
#define WM_COMMAND 0x0111U
#define WM_USER 0x0400U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MF_STRING 0x0000U
#define TPM_LEFTALIGN 0x0000U
#define TPM_RETURNCMD 0x0100U
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define VK_DOWN 0x28
#define SCAN_RETURN 0x1C
#define SCAN_ESCAPE 0x01
#define SCAN_DOWN 0x50

#define NOTICE (WM_USER + 0x10)
#define PUMP_TIMER 7U
#define PUMP_MS 50U

static void *window_m;
static void *volatile window_o;
static volatile unsigned long o_got;
static volatile unsigned long o_w;
static volatile long o_l;
static unsigned long m_got;
static unsigned long m_w;
static long m_l;
static unsigned long commands;
static unsigned long command_id;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == NOTICE) {
        m_got++;
        m_w = wparam;
        m_l = lparam;
        return 0;
    }
    if (message == WM_COMMAND) {
        commands++;
        command_id = wparam & 0xFFFFU;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall o_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == NOTICE) {
        o_w = wparam;
        o_l = lparam;
        o_got++;
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall o_thread(void *unused)
{
    MSG message;

    (void) unused;
    window_o = CreateWindowExA(0, "F95_NOTIFY_O", "o", WS_POPUP, 500, 400, 40, 40, 0, 0,
                               GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

/* Everything queued so far is handled before the timer comes round. */
static void pump(void)
{
    MSG message;

    SetTimer(window_m, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window_m) {
            break;
        }
        DispatchMessageA(&message);
    }
    KillTimer(window_m, PUMP_TIMER);
}

static void tap(unsigned char vk, unsigned char scan, unsigned long extended)
{
    keybd_event(vk, scan, extended, 0);
    keybd_event(vk, scan, extended | KEYEVENTF_KEYUP, 0);
}

static void register_class(const char *name, void *procedure)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/* Q43USER notify and notified. */
static unsigned long check_notify(void)
{
    unsigned long checks = 0;
    int own;
    int other;
    int nothing;
    int waited;

    CALL(own = SendNotifyMessageA(window_m, NOTICE, 1, 2));
    if (own == 1 && m_got == 1 && m_w == 1 && m_l == 2) {
        checks |= APP_GUI_NOTIFY_OWN;
    }
    CALL(other = SendNotifyMessageA(window_o, NOTICE, 3, 4));
    for (waited = 0; waited < 100 && o_got == 0; waited++) {
        Sleep(10);
    }
    if (other == 1 && o_got == 1 && o_w == 3 && o_l == 4) {
        checks |= APP_GUI_NOTIFY_OTHER;
    }
    CALL(nothing = SendNotifyMessageA((void *) 0x1234, NOTICE, 0, 0));
    if (nothing == 0 && m_got == 1) {
        checks |= APP_GUI_NOTIFY_NOT_A_WINDOW;
    }

    return checks;
}

/* Q43USER lasterror. */
static unsigned long check_last_error(void)
{
    unsigned long five;
    unsigned long six;

    SetLastError(0);
    CALL(SetLastErrorEx(5, 1));
    five = GetLastError();
    CALL(SetLastErrorEx(6, 0));
    six = GetLastError();

    return five == 5 && six == 6 ? APP_GUI_NOTIFY_LAST_ERROR : 0;
}

/* Q43USER track: a choice posted, Esc answered TRUE, and TPM_RETURNCMD's 0 for Esc. */
static unsigned long check_track(void)
{
    void *menu = CreatePopupMenu();
    unsigned long checks = 0;
    int chosen;
    int cancelled;
    int returned;

    AppendMenuA(menu, MF_STRING, 301, "&One");
    AppendMenuA(menu, MF_STRING, 302, "&Two");
    AppendMenuA(menu, MF_STRING, 303, "Th&ree");

    tap(VK_DOWN, SCAN_DOWN, KEYEVENTF_EXTENDEDKEY);
    tap(VK_DOWN, SCAN_DOWN, KEYEVENTF_EXTENDEDKEY);
    tap(VK_RETURN, SCAN_RETURN, 0);
    CALL(chosen = TrackPopupMenu(menu, TPM_LEFTALIGN, 100, 100, 0, window_m, 0));
    pump();
    if (chosen == 1 && commands == 1 && command_id == 302) {
        checks |= APP_GUI_NOTIFY_TRACK_CHOSEN;
    }

    tap(VK_ESCAPE, SCAN_ESCAPE, 0);
    CALL(cancelled = TrackPopupMenu(menu, TPM_LEFTALIGN, 630, 470, 0, window_m, 0));
    pump();
    if (cancelled == 1 && commands == 1) {
        checks |= APP_GUI_NOTIFY_TRACK_CANCELLED;
    }

    tap(VK_ESCAPE, SCAN_ESCAPE, 0);
    CALL(returned = TrackPopupMenu(menu, TPM_RETURNCMD, 300, 300, 0, window_m, 0));
    pump();
    if (returned == 0 && commands == 1) {
        checks |= APP_GUI_NOTIFY_TRACK_RETURNED;
    }

    DestroyMenu(menu);

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long id;
    void *thread;
    int waited;

    register_class("F95_NOTIFY_M", (void *) m_proc);
    register_class("F95_NOTIFY_O", (void *) o_proc);
    thread = CreateThread(0, 0, o_thread, 0, 0, &id);
    for (waited = 0; waited < 100 && window_o == 0; waited++) {
        Sleep(10);
    }
    window_m = CreateWindowExA(0, "F95_NOTIFY_M", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               0, GetModuleHandleA(0), 0);
    if (thread == 0 || window_o == 0 || window_m == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window_m, SW_SHOW);
    pump();

    checks |= check_notify();
    checks |= check_last_error();
    checks |= check_track();
    if (stack_balanced) {
        checks |= APP_GUI_NOTIFY_STACK_BALANCE;
    }

    PostMessageA(window_o, WM_CLOSE, 0, 0);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    DestroyWindow(window_m);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
