/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Messages sent to another thread's window (ADR-202): answered by that
 * thread's procedure, on that thread, while the sender waits; within a time
 * or not at all, a message that timed out never delivered later (Q80SHL
 * smto); two threads sending to each other both answered, unless the first
 * asked SMTO_BLOCK; a receiver that ends answers 0; a destroyed window
 * answers 0 at once. It reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) void __stdcall ExitThread(unsigned long dwExitCode);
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
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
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
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                        unsigned int wParam, long lParam,
                                                        unsigned int fuFlags, unsigned int uTimeout,
                                                        unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall InSendMessage(void);

#define WM_DESTROY 0x0002U
#define WM_USER 0x0400U
#define WS_POPUP 0x80000000UL
#define COLOR_WINDOW 5
#define SMTO_NORMAL 0x0000U
#define SMTO_BLOCK 0x0001U

#define ASKED (WM_USER + 1)
#define NAP (WM_USER + 2)
#define LATE (WM_USER + 3)
#define CROSS (WM_USER + 4)
#define BACK (WM_USER + 5)
#define BLOCKED (WM_USER + 6)
#define END (WM_USER + 7)
#define QUIT (WM_USER + 8)
#define DEEPER (WM_USER + 9)

/* A last error nothing here sets, so a call that keeps it shows. */
#define SENTINEL 0x5A5AUL
#define NAP_MS 1200UL
#define SHORT_MS 300U
#define POLL_MS 10UL
/* WinRAR 2.00's installer nests fourteen deep when its last page's Ok is clicked. */
#define NESTED_DEPTH 20UL

static void *window_m;
static void *volatile window_o;
static void *volatile window_e;
static volatile unsigned long o_tid;
static volatile unsigned long asked_tid;
static volatile int asked_in_send;
static volatile int napping;
static volatile unsigned long late_got;
static volatile long inner_answer = -1;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == BACK) {
        return 41;
    }
    if (message == ASKED) {
        asked_in_send = InSendMessage();
        return 0;
    }
    if (message == DEEPER) {
        /* Each level answers how many lie below it, itself included. */
        return wparam == 0 ? 0 : SendMessageA(hwnd, DEEPER, wparam - 1, 0) + 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall o_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    unsigned long inner = 1;

    switch (message) {
    case ASKED:
        asked_tid = GetCurrentThreadId();
        asked_in_send = InSendMessage();
        return (long) (wparam * 16 + (unsigned long) lparam);
    case NAP:
        napping = 1;
        Sleep(NAP_MS);
        napping = 0;
        return 0;
    case LATE:
        late_got++;
        return 0;
    case CROSS:
        return SendMessageA(window_m, BACK, 0, 0) + 1;
    case BLOCKED:
        inner_answer = SendMessageTimeoutA(window_m, BACK, 0, 0, SMTO_NORMAL, SHORT_MS, &inner);
        return inner_answer == 0 && inner == 0 ? 7 : 8;
    case QUIT:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static long __stdcall e_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == END) {
        ExitThread(0);
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void loop(void)
{
    MSG message;

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
}

static unsigned long __stdcall o_thread(void *unused)
{
    (void) unused;
    o_tid = GetCurrentThreadId();
    window_o = CreateWindowExA(0, "F95_SEND_O", "o", WS_POPUP, 500, 400, 40, 40, 0, 0,
                               GetModuleHandleA(0), 0);
    loop();
    return 0;
}

static unsigned long __stdcall e_thread(void *unused)
{
    (void) unused;
    window_e = CreateWindowExA(0, "F95_SEND_E", "e", WS_POPUP, 550, 400, 40, 40, 0, 0,
                               GetModuleHandleA(0), 0);
    loop();
    return 0;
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

static void *start(unsigned long(__stdcall *entry)(void *), void *volatile *window)
{
    void *thread = CreateThread(0, 0, entry, 0, 0, 0);
    int waited;

    for (waited = 0; waited < 300 && *window == 0; waited++) {
        Sleep(POLL_MS);
    }
    return thread;
}

/* A send to an idle thread: answered there, InSendMessage TRUE there and FALSE at home. */
static unsigned long check_idle(void)
{
    unsigned long checks = 0;
    unsigned long result = 0;
    long answer;
    long timed;

    CALL(answer = SendMessageA(window_o, ASKED, 5, 7));
    if (answer == 87 && asked_tid == o_tid && asked_tid != GetCurrentThreadId() && asked_in_send) {
        CALL(SendMessageA(window_m, ASKED, 0, 0));
        if (!asked_in_send) {
            checks |= APP_SEND_IDLE;
        }
    }

    SetLastError(SENTINEL);
    CALL(timed = SendMessageTimeoutA(window_o, ASKED, 2, 3, SMTO_NORMAL, 1000, &result));
    if (timed == 1 && result == 35 && GetLastError() == SENTINEL) {
        checks |= APP_SEND_TIMEOUT_IDLE;
    }

    CALL(timed = SendMessageTimeoutA(window_o, ASKED, 1, 1, SMTO_NORMAL, 1000, 0));
    if (timed != 0) {
        checks |= APP_SEND_NULL_RESULT;
    }

    return checks;
}

/*
 * A thread busy inside a message: the whole time waited, 0 with 0 in the
 * result, and the message dropped, never delivered once the thread is free.
 */
static unsigned long check_busy(void)
{
    unsigned long result = 99;
    unsigned long start_tick;
    unsigned long elapsed;
    long timed;
    int waited;

    PostMessageA(window_o, NAP, 0, 0);
    for (waited = 0; waited < 300 && !napping; waited++) {
        Sleep(POLL_MS);
    }
    SetLastError(SENTINEL);
    start_tick = GetTickCount();
    CALL(timed = SendMessageTimeoutA(window_o, LATE, 0, 0, SMTO_NORMAL, SHORT_MS, &result));
    elapsed = GetTickCount() - start_tick;
    if (timed != 0 || result != 0 || GetLastError() != SENTINEL || elapsed < SHORT_MS - 20) {
        return 0;
    }

    /* Once it is free, an answered send proves it has looked at its queue since. */
    for (waited = 0; waited < 300 && napping; waited++) {
        Sleep(POLL_MS);
    }
    CALL(SendMessageA(window_o, ASKED, 0, 0));

    return late_got == 0 ? APP_SEND_BUSY : 0;
}

/* Two threads sending to each other: the first answers the second while it waits. */
static unsigned long check_crossed(void)
{
    unsigned long checks = 0;
    unsigned long result = 0;
    long answer;
    long timed;

    CALL(answer = SendMessageA(window_o, CROSS, 0, 0));
    if (answer == 42) {
        checks |= APP_SEND_CROSSED;
    }

    /* SMTO_BLOCK: the first does not answer, so the second's own send times out. */
    CALL(timed = SendMessageTimeoutA(window_o, BLOCKED, 0, 0, SMTO_BLOCK, 3000, &result));
    if (timed == 1 && result == 7 && inner_answer == 0) {
        checks |= APP_SEND_BLOCK;
    }

    return checks;
}

/* A receiver that ends inside the message answers 0, and its window answers 0 after. */
static unsigned long check_ended(void *thread)
{
    unsigned long result = 99;
    long answer;
    long again;
    long timed;

    CALL(answer = SendMessageA(window_e, END, 0, 0));
    WaitForSingleObject(thread, 2000);
    CALL(again = SendMessageA(window_e, END, 0, 0));
    CALL(timed = SendMessageTimeoutA(window_e, END, 0, 0, SMTO_NORMAL, 1000, &result));

    return answer == 0 && again == 0 && timed == 0 ? APP_SEND_ENDED : 0;
}

/* A destroyed window: 0 at once, the result written, the error kept (Q80SHL dead). */
static unsigned long check_dead(void)
{
    void *dead = CreateWindowExA(0, "F95_SEND_E", "dead", WS_POPUP, 0, 0, 10, 10, 0, 0,
                                 GetModuleHandleA(0), 0);
    unsigned long result = 0;
    long timed;

    DestroyWindow(dead);
    SetLastError(SENTINEL);
    CALL(timed = SendMessageTimeoutA(dead, ASKED, 0, 0, SMTO_NORMAL, 1000, &result));

    return timed == 0 && result != 0 && GetLastError() == SENTINEL ? APP_SEND_DEAD : 0;
}

/* Sends nested twenty deep on the thread, each a call into the program. */
static unsigned long check_nested(void)
{
    long reached;

    CALL(reached = SendMessageA(window_m, DEEPER, NESTED_DEPTH, 0));

    return reached == (long) NESTED_DEPTH ? APP_SEND_NESTED : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *o;
    void *e;

    register_class("F95_SEND_M", m_proc);
    register_class("F95_SEND_O", o_proc);
    register_class("F95_SEND_E", e_proc);
    window_m = CreateWindowExA(0, "F95_SEND_M", "m", WS_POPUP, 450, 400, 40, 40, 0, 0,
                               GetModuleHandleA(0), 0);
    o = start(o_thread, &window_o);
    e = start(e_thread, &window_e);

    checks |= check_idle();
    checks |= check_busy();
    checks |= check_crossed();
    checks |= check_ended(e);
    checks |= check_dead();
    checks |= check_nested();

    PostMessageA(window_o, QUIT, 0, 0);
    WaitForSingleObject(o, 2000);
    CloseHandle(o);
    CloseHandle(e);
    DestroyWindow(window_m);

    if (stack_balanced) {
        checks |= APP_SEND_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
