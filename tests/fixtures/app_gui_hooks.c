/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The message filters. Q43USER's own steps first, with the answers Windows 95
 * gave: CallMsgFilterA with no filter, then with one that takes the message,
 * and the hook taken off. Then the chains: the most recent filter called
 * first and passing on to the one before, the system's filters before the
 * thread's, the end of a chain, handles that name nothing, and types
 * Windows 95 does not number. One filter is left installed, for the reap to
 * take away. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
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

typedef long(__stdcall *HOOKPROC)(int code, unsigned int wParam, long lParam);

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, HOOKPROC lpfn, void *hMod,
                                                       unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) long __stdcall CallNextHookEx(void *hhk, int nCode, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) int __stdcall CallMsgFilterA(MSG *lpMsg, int nCode);

#define WH_MSGFILTER (-1)
#define WH_SYSMSGFILTER 6
#define WM_USER 0x0400U
#define ERROR_INVALID_HOOK_HANDLE 1404UL
#define ERROR_INVALID_HOOK_FILTER 1426UL
#define ERROR_INVALID_FILTER_PROC 1427UL

static int seen_code;
static unsigned int seen_message;
static unsigned int seen_wparam;
static char order[8];
static int order_length;
static void *hook_first;
static void *hook_second;
static long system_answer;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void note(char who)
{
    if (order_length < (int) sizeof(order) - 1) {
        order[order_length++] = who;
        order[order_length] = '\0';
    }
}

/* Q43USER's filter: it takes every message. */
static long __stdcall taking(int code, unsigned int wparam, long lparam)
{
    seen_code = code;
    seen_wparam = wparam;
    seen_message = lparam != 0 ? ((const MSG *) lparam)->message : 0;
    note('t');
    return 1;
}

static long __stdcall first(int code, unsigned int wparam, long lparam)
{
    (void) code;
    (void) wparam;
    (void) lparam;
    note('1');
    return 0;
}

/* The more recent: it passes on, and answers what the one before answered. */
static long __stdcall second(int code, unsigned int wparam, long lparam)
{
    note('2');
    return CallNextHookEx(hook_second, code, wparam, lparam);
}

static long __stdcall systemwide(int code, unsigned int wparam, long lparam)
{
    (void) code;
    (void) wparam;
    (void) lparam;
    note('s');
    return system_answer;
}

static void restart(void)
{
    order_length = 0;
    order[0] = '\0';
}

/* Q43USER msgfilter. */
static unsigned long check_measured(MSG *message)
{
    void *hook;
    int before;
    int with;
    int after;

    CALL(before = CallMsgFilterA(message, 0x1234));
    CALL(hook = SetWindowsHookExA(WH_MSGFILTER, taking, 0, GetCurrentThreadId()));
    seen_code = -1;
    CALL(with = CallMsgFilterA(message, 0x1234));
    CALL(after = hook != 0 ? UnhookWindowsHookEx(hook) : 0);
    if (before == 0 && hook != 0 && with == 1 && seen_code == 0x1234 &&
        seen_message == WM_USER + 7 && seen_wparam == 0 && after == 1) {
        return APP_GUI_HOOKS_MEASURED;
    }

    return 0;
}

static unsigned long check_chain(MSG *message)
{
    unsigned long checks = 0;
    int answer;
    long past;

    CALL(hook_first = SetWindowsHookExA(WH_MSGFILTER, first, 0, GetCurrentThreadId()));
    CALL(hook_second = SetWindowsHookExA(WH_MSGFILTER, second, 0, GetCurrentThreadId()));
    restart();
    CALL(answer = CallMsgFilterA(message, 5));
    if (answer == 0 && app_text_equal(order, "21")) {
        checks |= APP_GUI_HOOKS_CHAIN;
    }

    restart();
    CALL(past = CallNextHookEx(hook_first, 5, 0, (long) message));
    if (past == 0 && order_length == 0) {
        checks |= APP_GUI_HOOKS_CHAIN_END;
    }

    void *system_hook = SetWindowsHookExA(WH_SYSMSGFILTER, systemwide, 0, 0);

    system_answer = 1;
    restart();
    answer = CallMsgFilterA(message, 5);
    if (system_hook != 0 && answer == 1 && app_text_equal(order, "s")) {
        system_answer = 0;
        restart();
        answer = CallMsgFilterA(message, 5);
        if (answer == 0 && app_text_equal(order, "s21")) {
            checks |= APP_GUI_HOOKS_SYSTEM_FIRST;
        }
    }
    UnhookWindowsHookEx(system_hook);
    UnhookWindowsHookEx(hook_second);

    return checks;
}

static unsigned long check_refused(MSG *message)
{
    unsigned long refused = 0;
    void *hook = SetWindowsHookExA(WH_MSGFILTER, first, 0, GetCurrentThreadId());

    UnhookWindowsHookEx(hook);
    SetLastError(0);
    if (UnhookWindowsHookEx(hook) == 0 && GetLastError() == ERROR_INVALID_HOOK_HANDLE) {
        refused++;
    }
    restart();
    if (CallNextHookEx(hook, 5, 0, (long) message) == 0 && order_length == 0) {
        refused++;
    }
    SetLastError(0);
    if (SetWindowsHookExA(13, first, 0, 0) == 0 && GetLastError() == ERROR_INVALID_HOOK_FILTER) {
        refused++;
    }
    SetLastError(0);
    if (SetWindowsHookExA(-2, first, 0, 0) == 0 && GetLastError() == ERROR_INVALID_HOOK_FILTER) {
        refused++;
    }
    SetLastError(0);
    if (SetWindowsHookExA(WH_MSGFILTER, 0, 0, GetCurrentThreadId()) == 0 &&
        GetLastError() == ERROR_INVALID_FILTER_PROC) {
        refused++;
    }

    return refused == 5 ? APP_GUI_HOOKS_REFUSED : 0;
}

void mainCRTStartup(void)
{
    MSG message;
    unsigned long checks = 0;

    app_fill(&message, 0, sizeof(message));
    message.message = WM_USER + 7;

    checks |= check_measured(&message);
    checks |= check_chain(&message);
    checks |= check_refused(&message);
    if (stack_balanced) {
        checks |= APP_GUI_HOOKS_STACK_BALANCE;
    }

    /* hook_first is still installed: the reap takes it. */
    ExitProcess(APP_CHECKS_STATUS(checks));
}
