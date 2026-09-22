/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * The timer model: what SetTimer and KillTimer return, what WM_TIMER carries,
 * whether expirations missed while the program was busy pile up or coalesce,
 * where a due timer ranks against posted messages, paints and a quit, what a
 * TIMERPROC gets, whether a destroyed window's timer dies with it, and how
 * long a 200 ms timer really takes. Intervals depend on the machine, so they
 * are printed but carry no weight.
 */

/* STRICT gives TIMERPROC its real prototype; without it it is FARPROC. */
#define STRICT
#include "PROBE.H"

#define Q05_ORDER_LIMIT 20
#define Q05_INTERVALS 5
#define Q05_GUARD 3
#define Q05_GUARD_MS 3000

static HWND q05_window;
static int q05_depth;
static int q05_dispatching;
static DWORD q05_proc_calls;

static LRESULT CALLBACK q05_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    q05_depth++;
    probe_trace(q05_dispatching && q05_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else if (message == PROBE_MARK || message == WM_TIMER) {
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    q05_depth--;
    return result;
}

static VOID CALLBACK q05_timer_proc(HWND window, UINT message, UINT id, DWORD time)
{
    q05_proc_calls++;
    probe_start("timerproc");
    probe_window("window", window);
    probe_hex("message", message);
    probe_u32("id", id);
    probe_str("time", time != 0 ? "set" : "0");
    probe_end();
}

static void q05_dispatch(MSG *message)
{
    TranslateMessage(message);
    q05_dispatching = 1;
    DispatchMessageA(message);
    q05_dispatching = 0;
}

/* Take everything already retrievable, without blocking. */
static DWORD q05_pump(UINT only)
{
    MSG message;
    DWORD count = 0;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        probe_trace('P', message.hwnd, message.message, message.wParam, message.lParam);
        if (message.message == only) {
            count++;
        }
        if (message.message == WM_QUIT) {
            probe_start("peeked_quit");
            probe_u32("w", (DWORD) message.wParam);
            probe_end();
            continue;
        }
        q05_dispatch(&message);
    }
    return count;
}

static void q05_note_ret(const char *what, DWORD value)
{
    probe_start(what);
    probe_hex("ret", value);
    probe_u32("error", GetLastError());
    probe_end();
}

static void q05_api(void)
{
    UINT first;
    UINT second;

    probe_phase("api");
    SetLastError(0);
    q05_note_ret("set_5_100", SetTimer(q05_window, 5, 100, NULL));
    q05_note_ret("set_5_50", SetTimer(q05_window, 5, 50, NULL));
    q05_note_ret("set_0_100", SetTimer(q05_window, 0, 100, NULL));
    first = SetTimer(NULL, 0, 100, NULL);
    second = SetTimer(NULL, 77, 100, NULL);
    probe_start("thread_timers");
    probe_hex("first", first);
    probe_hex("second", second);
    probe_u32("distinct", (DWORD) (first != second));
    probe_end();
    SetLastError(0);
    q05_note_ret("kill_5", KillTimer(q05_window, 5));
    SetLastError(0);
    q05_note_ret("kill_5_again", KillTimer(q05_window, 5));
    SetLastError(0);
    q05_note_ret("kill_999", KillTimer(q05_window, 999));
    SetLastError(0);
    q05_note_ret("kill_0", KillTimer(q05_window, 0));
    SetLastError(0);
    q05_note_ret("kill_first", KillTimer(NULL, first));
    SetLastError(0);
    q05_note_ret("kill_second", KillTimer(NULL, second));
    SetLastError(0);
    q05_note_ret("kill_second_again", KillTimer(NULL, second));
    q05_pump(0);
}

static void q05_coalesce(void)
{
    DWORD timers;

    probe_phase("coalesce");
    SetTimer(q05_window, 1, 50, NULL);
    Sleep(600);
    timers = q05_pump(WM_TIMER);
    KillTimer(q05_window, 1);
    probe_start("coalesce");
    probe_u32("timers", timers);
    probe_end();
    q05_pump(0);
}

/* A due timer, two posted messages, a paint and a quit, all pending at once. */
static void q05_order(int with_quit, const char *phase)
{
    MSG message;
    int count;
    int seen_timer = 0;
    int seen_paint = 0;
    int seen_quit = !with_quit;

    probe_phase(phase);
    SetTimer(q05_window, 1, 50, NULL);
    Sleep(200);
    PostMessageA(q05_window, PROBE_MARK, 1, 0);
    InvalidateRect(q05_window, NULL, FALSE);
    PostMessageA(NULL, PROBE_MARK, 2, 0);
    if (with_quit) {
        PostQuitMessage(3);
    }
    for (count = 0; count < Q05_ORDER_LIMIT; count++) {
        BOOL got;

        if (seen_timer && seen_paint && seen_quit) {
            break;
        }
        got = GetMessageA(&message, NULL, 0, 0);
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        if (got == 0) {
            seen_quit = 1;
            continue;
        }
        if (message.message == WM_TIMER) {
            seen_timer = 1;
        }
        if (message.message == WM_PAINT) {
            seen_paint = 1;
        }
        q05_dispatch(&message);
    }
    KillTimer(q05_window, 1);
    q05_pump(0);
}

static void q05_timer_proc_case(void)
{
    probe_phase("timerproc");
    q05_proc_calls = 0;
    q05_note_ret("set_proc", SetTimer(q05_window, 9, 50, q05_timer_proc));
    Sleep(120);
    q05_pump(0);
    KillTimer(q05_window, 9);
    probe_start("timerproc_calls");
    probe_u32("n", q05_proc_calls);
    probe_end();
}

static void q05_thread_timer(void)
{
    UINT id;
    MSG message;
    DWORD count;

    probe_phase("thread_timer");
    id = SetTimer(NULL, 0, 50, NULL);
    Sleep(120);
    count = 0;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if (message.message == WM_TIMER) {
            probe_start("thread_wm_timer");
            probe_window("window", message.hwnd);
            probe_u32("same_id", (DWORD) (message.wParam == id));
            probe_set("proc", (const void *) message.lParam);
            probe_str("time", message.time != 0 ? "set" : "0");
            probe_end();
            count++;
        } else {
            q05_dispatch(&message);
        }
    }
    KillTimer(NULL, id);
    probe_start("thread_timer");
    probe_u32("n", count);
    probe_end();
}

static void q05_intervals(UINT elapse, const char *phase)
{
    MSG message;
    DWORD last = GetTickCount();
    DWORD seen = 0;
    DWORD limit = elapse == 0 ? 1 : Q05_INTERVALS;

    probe_phase(phase);
    SetTimer(q05_window, 2, elapse, NULL);
    SetTimer(q05_window, Q05_GUARD, Q05_GUARD_MS, NULL);
    while (seen < limit && GetMessageA(&message, NULL, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == q05_window &&
            message.wParam == Q05_GUARD) {
            probe_start("guard");
            probe_u32("elapse", elapse);
            probe_u32("seen", seen);
            probe_end();
            break;
        }
        if (message.message == WM_TIMER && message.hwnd == q05_window && message.wParam == 2) {
            DWORD now = GetTickCount();

            probe_start("interval");
            probe_u32("elapse", elapse);
            probe_u32("ms", now - last);
            probe_end();
            last = now;
            seen++;
            continue;
        }
        q05_dispatch(&message);
    }
    KillTimer(q05_window, 2);
    KillTimer(q05_window, Q05_GUARD);
}

static void q05_destroyed(HWND other)
{
    MSG message;
    DWORD timers = 0;

    probe_phase("destroyed");
    SetTimer(other, 1, 50, NULL);
    DestroyWindow(other);
    Sleep(150);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if (message.message == WM_TIMER && message.hwnd == other) {
            timers++;
        }
        q05_dispatch(&message);
    }
    SetLastError(0);
    q05_note_ret("kill_destroyed", KillTimer(other, 1));
    probe_start("destroyed");
    probe_u32("timers", timers);
    probe_end();
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND other;

    probe_begin("Q05TIMER");
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q05_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q05";
    RegisterClassA(&window_class);

    probe_phase("setup");
    q05_window = CreateWindowExA(0, "W95T_Q05", "Q05TIMER", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                                 NULL, NULL, instance, NULL);
    other = CreateWindowExA(0, "W95T_Q05", "Q05OTHER", WS_OVERLAPPEDWINDOW, 60, 60, 200, 100, NULL,
                            NULL, instance, NULL);
    probe_check(q05_window != NULL && other != NULL, "created");
    if (q05_window == NULL || other == NULL) {
        probe_finish();
    }
    probe_name_window(q05_window, "self");
    probe_name_window(other, "other_window");
    ShowWindow(q05_window, SW_SHOW);
    UpdateWindow(q05_window);
    q05_pump(0);

    q05_api();
    q05_coalesce();
    q05_order(0, "order");
    q05_order(1, "order_quit");
    q05_timer_proc_case();
    q05_thread_timer();
    q05_intervals(200, "intervals");
    q05_intervals(0, "elapse_zero");
    q05_destroyed(other);

    probe_phase("destroy");
    DestroyWindow(q05_window);
    q05_pump(0);
    probe_finish();
}
