/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Multimedia timers: one that repeats and one that comes once, what their
 * function is told, a window that it wakes, timers killed, one twice, and one
 * that is due again and again while the program computes and calls nothing.
 */
#include "kit.h"

#include <mmsystem.h>

const char w16_name[] = "W16TICKS";

typedef struct
{
    int count;
    WORD id;
    WORD message;
    DWORD user;
    DWORD first;
    DWORD second;
} Told;

void FAR PASCAL W16Tick(UINT id, UINT message, DWORD user, DWORD first, DWORD second);
void FAR PASCAL W16TickTold(LPVOID out, HWND hwnd);

static int woken;
static WORD woken_id;

LRESULT FAR PASCAL __export window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_USER) {
        woken++;
        woken_id = wparam;
    }

    return DefWindowProc(hwnd, message, wparam, lparam);
}

/* So many milliseconds of a loop that looks for messages. */
static void wait(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG msg;

    while (GetTickCount() - start < ms) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessage(&msg);
        }
    }
}

/* The same work a turn, with no call in it. */
static void compute(DWORD turns)
{
    volatile WORD at;

    for (; turns != 0; turns--) {
        for (at = 0; at < 1000; at++) {
        }
    }
}

/* So many turns that they take a tenth of a second at least. */
static DWORD a_while(void)
{
    DWORD turns = 1;

    for (;;) {
        DWORD start = GetTickCount();

        compute(turns);
        if (GetTickCount() - start >= 100) {
            return turns;
        }
        turns += turns;
    }
}

static void show(const char *tag, UINT id, int least, int most)
{
    Told told;

    W16TickTold(&told, NULL);
    w16_line(tag);
    w16_dec("enough", told.count >= least && told.count <= most);
    w16_dec("id", told.count == 0 || told.id == id);
    w16_dec("message", told.message);
    w16_hex("user", told.user, 8);
    w16_dec("rest", told.first == 0 && told.second == 0);
    w16_flush();
}

int w16_main(void)
{
    WNDCLASS wc;
    HWND hwnd;
    Told told;
    MSG msg;
    UINT id, other;
    DWORD turns, start;
    WORD took;

    wc.style = 0;
    wc.lpfnWndProc = window_proc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16TICKS";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16TICKS", "ticks", WS_OVERLAPPEDWINDOW, 20, 20, 200, 100, NULL, NULL, wc.hInstance,
                        NULL);

    id = timeSetEvent(20, 5, W16Tick, 0x12345678L, TIME_PERIODIC);
    w16_line("periodic");
    w16_dec("set", id != 0);
    w16_flush();
    wait(500);
    show("ticked", id, 15, 30);
    w16_line("killed");
    w16_dec("kill", timeKillEvent(id));
    w16_flush();
    W16TickTold(&told, NULL);
    wait(100);
    show("quiet", id, 0, 0);
    w16_line("again");
    w16_dec("kill", timeKillEvent(id) != 0);
    w16_dec("nobody", timeKillEvent(0x7777) != 0);
    w16_flush();

    turns = a_while();
    id = timeSetEvent(10, 5, W16Tick, 0x55556666L, TIME_PERIODIC);
    start = GetTickCount();
    compute(turns);
    took = (WORD) (GetTickCount() - start);
    timeKillEvent(id);
    show("busy", id, took / 25, took / 10 + 3);

    id = timeSetEvent(30, 5, W16Tick, 0x9ABCDEF0L, TIME_ONESHOT);
    other = timeSetEvent(60, 5, W16Tick, 0x11112222L, TIME_ONESHOT);
    w16_line("once");
    w16_dec("set", id != 0 && other != 0 && id != other);
    w16_flush();
    wait(200);
    show("both", other, 2, 2);

    W16TickTold(&told, hwnd);
    id = timeSetEvent(40, 5, W16Tick, 0x33334444L, TIME_ONESHOT);
    while (woken == 0 && GetMessage(&msg, NULL, 0, 0)) {
        DispatchMessage(&msg);
    }
    w16_line("woken");
    w16_dec("times", woken);
    w16_dec("id", woken_id == id);
    w16_flush();
    w16_line("refused");
    w16_dec("nodelay", timeSetEvent(0, 5, W16Tick, 0, TIME_ONESHOT));
    w16_flush();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
