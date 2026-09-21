/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"
#include "WINUTIL.H"

static int u04_ok;

static LRESULT u04_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *handled)
{
    RECT client;
    RECT frame;

    (void) wparam;
    (void) lparam;
    (void) handled;
    if (message == WM_CREATE) {
        MoveWindow(window, 40, 40, 320, 240, FALSE);
        GetClientRect(window, &client);
        GetWindowRect(window, &frame);
        u04_ok = client.right > 0 && client.bottom > 0 &&
                 (frame.right - frame.left) >= client.right &&
                 (frame.bottom - frame.top) >= client.bottom;
    }
    return 0;
}

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U04";
    test.title = "U04GEOM";
    test.paint = NULL;
    test.on_message = u04_message;
    result = winutil_run(&test);
    if (winutil_is_auto()) {
        rawtest_begin("U04GEOM");
        rawtest_check(result >= 0, "window_ran");
        rawtest_check(u04_ok, "client_within_frame");
        rawtest_finish();
    }
    ExitProcess((UINT) result);
}
