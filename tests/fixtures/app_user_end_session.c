/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ExitWindowsEx refused (ADR-203): the top window, a second thread's, is
 * asked WM_QUERYENDSESSION and agrees; the next, the main thread's, answers
 * 0. Both are then told WM_ENDSESSION with FALSE, the call answers FALSE and
 * nothing ends. A log off's lParam is ENDSESSION_LOGOFF, a shut down's 0. It
 * reports what it found in its exit status (ADR-029).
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
    long pt_x;
    long pt_y;
} MSG;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter,
                                                  unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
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
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ExitWindowsEx(unsigned int uFlags, unsigned long dwReserved);

#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define WM_QUERYENDSESSION 0x0011U
#define WM_ENDSESSION 0x0016U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define ENDSESSION_LOGOFF 0x80000000UL
#define EWX_LOGOFF 0U
#define EWX_SHUTDOWN 1U
#define WAIT_MS 5000UL
#define LOG_SIZE 8

/* What each window was told, in order: the message, its wParam and lParam. */
typedef struct
{
    unsigned int message[LOG_SIZE];
    unsigned int wparam[LOG_SIZE];
    unsigned long lparam[LOG_SIZE];
    int count;
} Told;

static Told told_agreeing;
static Told told_refusing;
static void *agreeing;
static void *ready;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void note(Told *told, unsigned int message, unsigned int wparam, long lparam)
{
    if (told->count < LOG_SIZE) {
        told->message[told->count] = message;
        told->wparam[told->count] = wparam;
        told->lparam[told->count] = (unsigned long) lparam;
    }
    told->count++;
}

static long __stdcall agreeing_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    if (message == WM_QUERYENDSESSION || message == WM_ENDSESSION) {
        note(&told_agreeing, message, wparam, lparam);
        return message == WM_QUERYENDSESSION ? 1 : 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall refusing_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    if (message == WM_QUERYENDSESSION || message == WM_ENDSESSION) {
        note(&told_refusing, message, wparam, lparam);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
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

/* The second thread's window, made last so that it is on top, and its loop. */
static unsigned long __stdcall agreeing_thread(void *parameter)
{
    MSG message;

    (void) parameter;
    agreeing = CreateWindowExA(0, "F95_AGREEING", "agreeing", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60,
                               60, 200, 100, 0, 0, GetModuleHandleA(0), 0);
    SetEvent(ready);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

/* Asked, then told the session goes on, with @p lparam each time. */
static int asked_then_kept(const Told *told, unsigned long lparam)
{
    return told->count == 2 && told->message[0] == WM_QUERYENDSESSION && told->wparam[0] == 0 &&
           told->lparam[0] == lparam && told->message[1] == WM_ENDSESSION &&
           told->wparam[1] == 0 && told->lparam[1] == lparam;
}

static void forget(Told *told)
{
    told->count = 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *refusing;
    void *thread;
    int answer;

    register_class("F95_AGREEING", agreeing_proc);
    register_class("F95_REFUSING", refusing_proc);
    refusing = CreateWindowExA(0, "F95_REFUSING", "refusing", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20,
                               20, 200, 100, 0, 0, GetModuleHandleA(0), 0);
    ready = CreateEventA(0, 1, 0, 0);
    thread = CreateThread(0, 0, agreeing_thread, 0, 0, 0);
    if (refusing == 0 || thread == 0 || WaitForSingleObject(ready, WAIT_MS) != 0 || agreeing == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    CALL(answer = ExitWindowsEx(EWX_LOGOFF, 0));
    if (answer == 0) {
        checks |= APP_END_SESSION_REFUSED;
    }
    if (asked_then_kept(&told_agreeing, ENDSESSION_LOGOFF) &&
        asked_then_kept(&told_refusing, ENDSESSION_LOGOFF)) {
        checks |= APP_END_SESSION_TOLD;
    }

    forget(&told_agreeing);
    forget(&told_refusing);
    CALL(answer = ExitWindowsEx(EWX_SHUTDOWN, 0));
    if (answer == 0 && asked_then_kept(&told_agreeing, 0) && asked_then_kept(&told_refusing, 0)) {
        checks |= APP_END_SESSION_SHUT_DOWN;
    }

    PostMessageA(agreeing, WM_CLOSE, 0, 0);
    if (WaitForSingleObject(thread, WAIT_MS) == 0) {
        checks |= APP_END_SESSION_GOES_ON;
    }
    CloseHandle(thread);
    CloseHandle(ready);
    DestroyWindow(refusing);
    if (stack_balanced) {
        checks |= APP_END_SESSION_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
