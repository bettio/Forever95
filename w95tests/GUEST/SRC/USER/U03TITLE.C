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

static int u03_ok;

static int u03_same(const char *left, const char *right)
{
    int index;

    for (index = 0; index < 64; index++) {
        if (left[index] != right[index]) {
            return 0;
        }
        if (left[index] == '\0') {
            return 1;
        }
    }
    return 0;
}

static LRESULT u03_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *handled)
{
    char buffer[64];

    (void) wparam;
    (void) lparam;
    (void) handled;
    if (message == WM_CREATE) {
        SetWindowTextA(window, "W95T-U03-TITLE");
        GetWindowTextA(window, buffer, sizeof(buffer));
        u03_ok = u03_same(buffer, "W95T-U03-TITLE");
    }
    return 0;
}

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U03";
    test.title = "U03TITLE";
    test.paint = NULL;
    test.on_message = u03_message;
    result = winutil_run(&test);
    if (winutil_is_auto()) {
        rawtest_begin("U03TITLE");
        rawtest_check(result >= 0, "window_ran");
        rawtest_check(u03_ok, "title_roundtrip");
        rawtest_finish();
    }
    ExitProcess((UINT) result);
}
