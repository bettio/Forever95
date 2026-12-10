/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Timers for a 16-bit program: one on its window, whose WM_TIMER reaches
 * the window's procedure; then one on no window with a MakeProcInstance'd
 * TIMERPROC, whose WM_TIMER comes out of GetMessage with that procedure in
 * lParam, as 16-bit code gave it, and which DispatchMessage calls; and
 * KillTimer, for each and for a timer never made.
 */
#include "kit.h"

const char w16_name[] = "W16TIMER";

static int window_ticks;
static int proc_ticks;
static UINT proc_id;
static HWND proc_hwnd = (HWND) 1;
static UINT proc_msg;
static UINT proc_event;
static DWORD first_time;
static DWORD last_time;
static FARPROC instance_proc;

void FAR PASCAL __export W16TimerProc(HWND hwnd, UINT msg, UINT event, DWORD time)
{
    proc_ticks++;
    proc_hwnd = hwnd;
    proc_msg = msg;
    proc_event = event;
    if (proc_ticks == 1) {
        first_time = time;
    }
    last_time = time;
    if (proc_ticks == 2) {
        KillTimer(NULL, event);
        PostQuitMessage(9);
    }
}

LRESULT FAR PASCAL __export W16TimerWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_TIMER && wp == 5) {
        if (++window_ticks == 3) {
            w16_line("window");
            w16_dec("ticks", window_ticks);
            w16_hex("lparam", lp, 8);
            w16_dec("killed", KillTimer(hwnd, 5));
            w16_dec("again", KillTimer(hwnd, 5));
            w16_flush();
            proc_id = SetTimer(NULL, 0, 10, (TIMERPROC) instance_proc);
        }
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    LPARAM seen_lparam = 0;
    WNDCLASS wc;
    HWND hwnd;
    MSG msg;

    wc.style = 0;
    wc.lpfnWndProc = W16TimerWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16TIMER";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16TIMER", "Timers", WS_OVERLAPPED, 0, 0, 100, 50, NULL, NULL, instance,
                        NULL);
    instance_proc = MakeProcInstance((FARPROC) W16TimerProc, instance);

    w16_line("set");
    w16_dec("window_timer", SetTimer(hwnd, 5, 10, NULL) != 0);
    w16_dec("never_made", KillTimer(hwnd, 6));
    w16_flush();
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_TIMER && msg.hwnd == NULL) {
            seen_lparam = msg.lParam;
        }
        DispatchMessage(&msg);
    }
    w16_line("proc");
    w16_dec("id_nonzero", proc_id != 0);
    w16_dec("ticks", proc_ticks);
    w16_dec("hwnd_null", proc_hwnd == NULL);
    w16_hex("msg", proc_msg, 4);
    w16_dec("event_is_id", proc_event == proc_id);
    w16_dec("time_on", last_time >= first_time);
    w16_dec("lparam_is_proc", seen_lparam == (LPARAM) instance_proc);
    w16_dec("quit", msg.wParam);
    w16_flush();
    FreeProcInstance(instance_proc);
    DestroyWindow(hwnd);
    return 16;
}
