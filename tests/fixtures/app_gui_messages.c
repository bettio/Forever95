/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Takes messages the ways Windows 95 was measured handing them out (Q04QUIT,
 * Q05TIMER): posted messages and a quit, timers and their ids, a TIMERPROC,
 * and a thread woken in GetMessageA by a message another thread posts. One
 * bit per rule that held, with the app_checks signature (ADR-029).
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
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);

#define WM_PAINT 0x000FU
#define WM_QUIT 0x0012U
#define WM_TIMER 0x0113U
#define WM_MARK 0x0501U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define INFINITE 0xFFFFFFFFUL

static void *window;
static int procedure_timers;
static int timer_proc_calls;
static unsigned long timer_proc_time;
static unsigned int timer_proc_id;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER) {
        procedure_timers++;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void __stdcall timer_proc(void *hwnd, unsigned int message, unsigned int id,
                                 unsigned long time)
{
    if (hwnd == window && message == WM_TIMER) {
        timer_proc_calls++;
        timer_proc_id = id;
        timer_proc_time = time;
    }
}

/* Posts only once the main thread has had every chance to be waiting. */
static unsigned long __stdcall poster(void *parameter)
{
    (void) parameter;
    PostMessageA(window, WM_MARK, 42, 0);
    return 0;
}

static unsigned long check_timer_ids(void)
{
    unsigned int thread_timer = SetTimer(0, 0, 1000, 0);

    if (SetTimer(window, 5, 1000, 0) == 5 && SetTimer(window, 5, 500, 0) == 5 &&
        SetTimer(window, 0, 1000, 0) == 1 && thread_timer != 0 && KillTimer(window, 5) &&
        !KillTimer(window, 5) && !KillTimer(window, 999) && KillTimer(window, 0) &&
        KillTimer(0, thread_timer) && !KillTimer(0, thread_timer)) {
        return APP_GUI_TIMER_IDS;
    }
    return 0;
}

/* Posted messages first, window and thread ones in order, then the quit. */
static unsigned long check_posted_then_quit(void)
{
    MSG message;
    int first;
    int second;
    int third;
    int quit;

    PostMessageA(window, WM_MARK, 1, 0);
    PostQuitMessage(7);
    PostQuitMessage(9);
    PostMessageA(0, WM_MARK, 2, 0);

    first = GetMessageA(&message, 0, 0, 0) == 1 && message.message == WM_MARK &&
            message.wParam == 1 && message.hwnd == window;
    second = GetMessageA(&message, 0, 0, 0) == 1 && message.message == WM_MARK &&
             message.wParam == 2 && message.hwnd == 0;
    quit = GetMessageA(&message, 0, 0, 0) == 0 && message.message == WM_QUIT &&
           message.wParam == 7 && message.hwnd == 0;
    PostMessageA(window, WM_MARK, 3, 0);
    third = GetMessageA(&message, 0, 0, 0) == 1 && message.wParam == 3;

    return first && second && quit && third ? APP_GUI_POSTED_THEN_QUIT : 0;
}

static unsigned long check_timers_fire(void)
{
    MSG message;
    unsigned long bits = 0;

    SetTimer(window, 3, 30, 0);
    if (GetMessageA(&message, 0, 0, 0) == 1 && message.message == WM_TIMER &&
        message.wParam == 3 && message.hwnd == window && message.lParam == 0) {
        DispatchMessageA(&message);
        if (procedure_timers == 1) {
            bits |= APP_GUI_TIMER_FIRES;
        }
    }
    KillTimer(window, 3);

    SetTimer(window, 4, 10, (void *) timer_proc);
    if (GetMessageA(&message, 0, 0, 0) == 1 && message.message == WM_TIMER &&
        message.lParam == (long) timer_proc) {
        DispatchMessageA(&message);
        if (timer_proc_calls == 1 && timer_proc_id == 4 && timer_proc_time == message.time &&
            procedure_timers == 1) {
            bits |= APP_GUI_TIMER_PROC;
        }
    }
    KillTimer(window, 4);

    return bits;
}

static unsigned long check_woken(void)
{
    MSG message;
    unsigned long id;
    void *thread = CreateThread(0, 0, poster, 0, 0, &id);

    if (thread == 0) {
        return 0;
    }
    if (GetMessageA(&message, 0, 0, 0) != 1 || message.message != WM_MARK ||
        message.wParam != 42) {
        return 0;
    }
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    return APP_GUI_WOKEN;
}

static unsigned long check_refusals(void)
{
    MSG message;
    void *stale = CreateWindowExA(0, "F95_MESSAGES", "gone", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100,
                                  0, 0, GetModuleHandleA(0), 0);

    DestroyWindow(stale);
    if (GetMessageA(&message, stale, 0, 0) == -1 && !PostMessageA(stale, WM_MARK, 0, 0) &&
        SetTimer(stale, 1, 10, 0) == 0 && !UpdateWindow(stale) && UpdateWindow(window)) {
        return APP_GUI_REFUSALS;
    }
    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_MESSAGES";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_MESSAGES", "messages", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0,
                             0, GetModuleHandleA(0), 0);
    if (window != 0) {
        bits |= check_timer_ids();
        bits |= check_posted_then_quit();
        bits |= check_timers_fire();
        bits |= check_woken();
        bits |= check_refusals();
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
