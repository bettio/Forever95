/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EnumTaskWindows: the windows of the task that have no parent, hidden and
 * owned ones too, in the order they lie; how a callback ends it, and tasks
 * that are none.
 */
#include "kit.h"

const char w16_name[] = "W16TWINS";

static int calls;
static int last;
static LPARAM given;

BOOL FAR PASCAL __export W16TaskWindow(HWND hwnd, LPARAM lp)
{
    char title[12];

    title[0] = 0;
    GetWindowText(hwnd, title, sizeof(title));
    if (calls < 6) {
        w16_text("w", title);
    }
    calls++;
    given = lp;

    return calls != last;
}

static void windows(const char *tag, HTASK task, int stop)
{
    BOOL answer;

    calls = 0;
    given = 0;
    last = stop;
    w16_line(tag);
    answer = EnumTaskWindows(task, W16TaskWindow, 0x12345678L);
    w16_dec("answer", answer);
    w16_dec("calls", calls);
    if (calls != 0) {
        w16_hex("given", given, 8);
    }
    w16_flush();
}

static HWND made(const char *title, DWORD style, HWND parent)
{
    return CreateWindow("STATIC", title, style, 10, 10, 50, 50, parent, NULL,
                        (HINSTANCE) w16_init[5], NULL);
}

int w16_main(void)
{
    HTASK task = GetCurrentTask();
    HWND first;
    HWND second;

    windows("none", task, 0);
    first = made("first", WS_POPUP, NULL);
    second = made("second", WS_POPUP | WS_VISIBLE, NULL);
    made("owned", WS_POPUP, first);
    made("child", WS_CHILD | WS_VISIBLE, second);
    windows("three", task, 0);
    windows("stopped", task, 2);
    SetWindowPos(first, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    windows("raised", task, 0);
    windows("no_task", NULL, 1);
    windows("wild", (HTASK) 0x1234, 1);
    w16_line("task");
    w16_dec("same", GetWindowTask(first) == task);
    w16_flush();
    DestroyWindow(second);
    DestroyWindow(first);
    windows("gone", task, 0);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
