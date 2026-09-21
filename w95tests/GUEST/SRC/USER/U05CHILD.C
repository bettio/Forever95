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

static int u05_ok;

static LRESULT u05_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *handled)
{
    HWND child;

    (void) wparam;
    (void) lparam;
    (void) handled;
    if (message == WM_CREATE) {
        child = CreateWindowExA(0, "STATIC", "child", WS_CHILD | WS_VISIBLE, 10, 10, 120, 30,
                                window, NULL, GetModuleHandleA(NULL), NULL);
        u05_ok = child != NULL;
    }
    return 0;
}

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U05";
    test.title = "U05CHILD";
    test.paint = NULL;
    test.on_message = u05_message;
    result = winutil_run(&test);
    if (winutil_is_auto()) {
        rawtest_begin("U05CHILD");
        rawtest_check(result >= 0, "window_ran");
        rawtest_check(u05_ok, "child_created");
        rawtest_finish();
    }
    ExitProcess((UINT) result);
}
