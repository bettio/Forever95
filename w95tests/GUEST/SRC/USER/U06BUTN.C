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

#define U06_BUTTON_ID 100

static int u06_button_ok;
static int u06_clicks;

static LRESULT u06_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *handled)
{
    HWND button;

    (void) lparam;
    (void) handled;
    if (message == WM_CREATE) {
        button = CreateWindowExA(0, "BUTTON", "Click me",
                                 WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 20, 140, 32, window,
                                 (HMENU) U06_BUTTON_ID, GetModuleHandleA(NULL), NULL);
        u06_button_ok = button != NULL;
    } else if (message == WM_COMMAND) {
        if (LOWORD(wparam) == U06_BUTTON_ID && HIWORD(wparam) == BN_CLICKED) {
            u06_clicks++;
        }
    }
    return 0;
}

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U06";
    test.title = "U06BUTN";
    test.paint = NULL;
    test.on_message = u06_message;
    result = winutil_run(&test);
    if (winutil_is_auto()) {
        rawtest_begin("U06BUTN");
        rawtest_check(result >= 0, "window_ran");
        rawtest_check(u06_button_ok, "button_created");
        rawtest_note_u32("clicks", (DWORD) u06_clicks);
        rawtest_finish();
    }
    ExitProcess(u06_clicks > 0 ? 0 : 1);
}
