/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EnumWindows: of this program's windows those without a parent, hidden and
 * owned ones too, in the order they lie, among every other program's; and how
 * a callback ends it.
 */
#include "kit.h"

const char w16_name[] = "W16EWINS";

static HTASK own;
static int seen;
static int last;
static LPARAM given;

BOOL FAR PASCAL __export W16EachWindow(HWND hwnd, LPARAM lp)
{
    char title[12];

    if (GetWindowTask(hwnd) != own) {
        return TRUE;
    }
    title[0] = 0;
    GetWindowText(hwnd, title, sizeof(title));
    w16_text("w", title);
    seen++;
    given = lp;

    return seen != last;
}

static void windows(const char *tag, int stop)
{
    BOOL answer;

    seen = 0;
    given = 0;
    last = stop;
    w16_line(tag);
    answer = EnumWindows(W16EachWindow, 0x12345678L);
    w16_dec("answer", answer);
    w16_dec("seen", seen);
    w16_hex("given", given, 8);
    w16_flush();
}

static HWND made(const char *title, DWORD style, HWND parent)
{
    return CreateWindow("STATIC", title, style, 10, 10, 50, 50, parent, NULL,
                        (HINSTANCE) w16_init[5], NULL);
}

int w16_main(void)
{
    HWND first;
    HWND second;

    own = GetCurrentTask();
    windows("none", 0);
    first = made("first", WS_POPUP, NULL);
    second = made("second", WS_POPUP | WS_VISIBLE, NULL);
    made("owned", WS_POPUP, first);
    made("child", WS_CHILD | WS_VISIBLE, second);
    windows("three", 0);
    windows("stopped", 2);
    DestroyWindow(second);
    DestroyWindow(first);
    windows("gone", 0);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
