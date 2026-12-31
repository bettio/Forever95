/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ExitWindowsEx refused (ADR-203, ADR-828): the top window is the calling
 * thread's own, and is neither asked nor told; the next, a second thread's,
 * is asked WM_QUERYENDSESSION and agrees; the third, a third thread's, answers
 * 0, and one behind it is not asked. All three are then told WM_ENDSESSION
 * with FALSE, the call answers FALSE with the last error 1, and nothing ends.
 * A log off's lParam is ENDSESSION_LOGOFF, a shut down's 0. A thread that is
 * ended while it asks stands in nobody's way: the next call asks again. It
 * reports what it found in its exit status (ADR-029); Windows 95 finds the
 * same.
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
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter,
                                                  unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) int __stdcall TerminateThread(void *hThread, unsigned long dwExitCode);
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
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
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
#define CREATE_SUSPENDED 4UL
#define WAIT_MS 5000UL
#define HWND_TOPMOST ((void *) -1)
/* SWP_NOSIZE, SWP_NOMOVE and SWP_NOACTIVATE. */
#define ONLY_RAISED 0x0013U
#define LOG_SIZE 8

/* What each window was told, in order: the message, its wParam and lParam. */
typedef struct
{
    unsigned int message[LOG_SIZE];
    unsigned int wparam[LOG_SIZE];
    unsigned long lparam[LOG_SIZE];
    int count;
} Told;

static Told told_own;
static Told told_agreeing;
static Told told_refusing;
static Told told_behind;
/* The windows of the threads that are asked, the lowest first. */
static void *asked[3];
static void *ready;
/* A thread that is to end as soon as it asks. */
static void *asker;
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

static Told *told_of(void *hwnd)
{
    return hwnd == asked[0]   ? &told_behind
           : hwnd == asked[1] ? &told_refusing
           : hwnd == asked[2] ? &told_agreeing
                              : &told_own;
}

/* Every window notes what it hears, and all but one agree. */
static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_QUERYENDSESSION && asker != 0) {
        TerminateThread(asker, 0);
        return 1;
    }
    if (message == WM_QUERYENDSESSION || message == WM_ENDSESSION) {
        note(told_of(hwnd), message, wparam, lparam);
        return message == WM_QUERYENDSESSION && hwnd != asked[1];
    }
    if (message == WM_DESTROY && told_of(hwnd) != &told_own) {
        PostQuitMessage(0);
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

static void *make_window(int at)
{
    return CreateWindowExA(0, "F95_ENDS", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20 + 40 * at,
                           20 + 40 * at, 200, 100, 0, 0, GetModuleHandleA(0), 0);
}

/* A thread with one window, and its loop. */
static unsigned long __stdcall asked_thread(void *parameter)
{
    MSG message;
    int at = (int) parameter;

    asked[at] = make_window(at);
    SetEvent(ready);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

static unsigned long __stdcall asking_thread(void *parameter)
{
    (void) parameter;
    (void) ExitWindowsEx(EWX_LOGOFF, 0);
    return 0;
}

/* Asked, then told the session goes on, with @p lparam each time. */
static int asked_then_kept(const Told *told, unsigned long lparam)
{
    return told->count == 2 && told->message[0] == WM_QUERYENDSESSION && told->wparam[0] == 0 &&
           told->lparam[0] == lparam && told->message[1] == WM_ENDSESSION &&
           told->wparam[1] == 0 && told->lparam[1] == lparam;
}

/* Only told, though it was never asked. */
static int kept_unasked(const Told *told, unsigned long lparam)
{
    return told->count == 1 && told->message[0] == WM_ENDSESSION && told->wparam[0] == 0 &&
           told->lparam[0] == lparam;
}

static int all_kept(unsigned long lparam)
{
    int kept = told_own.count == 0 && asked_then_kept(&told_agreeing, lparam) &&
               asked_then_kept(&told_refusing, lparam) && kept_unasked(&told_behind, lparam);

    told_agreeing.count = 0;
    told_refusing.count = 0;
    told_behind.count = 0;

    return kept;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long id;
    void *threads[3];
    void *own;
    int answer;
    int at;

    register_class("F95_ENDS", window_proc);
    ready = CreateEventA(0, 0, 0, 0);
    for (at = 0; at < 3; at++) {
        threads[at] = CreateThread(0, 0, asked_thread, (void *) at, 0, &id);
        if (threads[at] == 0 || WaitForSingleObject(ready, WAIT_MS) != 0 || asked[at] == 0) {
            ExitProcess(APP_CHECKS_STATUS(0));
        }
    }
    own = make_window(3);
    /* Which is above which is the test's to say: a window made in the background need not be on top. */
    for (at = 0; at < 3; at++) {
        (void) SetWindowPos(asked[at], HWND_TOPMOST, 0, 0, 0, 0, ONLY_RAISED);
    }
    (void) SetWindowPos(own, HWND_TOPMOST, 0, 0, 0, 0, ONLY_RAISED);

    SetLastError(777);
    CALL(answer = ExitWindowsEx(EWX_LOGOFF, 0));
    if (answer == 0 && GetLastError() == 1) {
        checks |= APP_END_SESSION_REFUSED;
    }
    if (all_kept(ENDSESSION_LOGOFF)) {
        checks |= APP_END_SESSION_TOLD;
    }

    CALL(answer = ExitWindowsEx(EWX_SHUTDOWN, 0));
    if (answer == 0 && all_kept(0)) {
        checks |= APP_END_SESSION_SHUT_DOWN;
    }

    /* The caller's own window would be asked first by another thread: it goes before that. */
    DestroyWindow(own);
    asker = CreateThread(0, 0, asking_thread, 0, CREATE_SUSPENDED, &id);
    ResumeThread(asker);
    answer = asker != 0 && WaitForSingleObject(asker, WAIT_MS) == 0;
    CloseHandle(asker);
    asker = 0;
    if (answer && ExitWindowsEx(EWX_SHUTDOWN, 0) == 0 && all_kept(0)) {
        checks |= APP_END_SESSION_ASKER_ENDED;
    }

    answer = 1;
    for (at = 0; at < 3; at++) {
        PostMessageA(asked[at], WM_CLOSE, 0, 0);
        answer = WaitForSingleObject(threads[at], WAIT_MS) == 0 && answer;
        CloseHandle(threads[at]);
    }
    if (answer) {
        checks |= APP_END_SESSION_GOES_ON;
    }
    CloseHandle(ready);
    if (stack_balanced) {
        checks |= APP_END_SESSION_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
