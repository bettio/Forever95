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

#define U07_BUTTON_ID 101

static int u07_button_ok;
static int u07_count;

static void u07_set_title(HWND window, int count)
{
    char title[24];
    char digits[8];
    const char *prefix = "Clicks: ";
    int length = 0;
    int number = 0;

    while (prefix[length] != '\0') {
        title[length] = prefix[length];
        length++;
    }
    if (count == 0) {
        title[length++] = '0';
    } else {
        int value = count;

        while (value != 0) {
            digits[number++] = (char) ('0' + (value % 10));
            value /= 10;
        }
        while (number > 0) {
            title[length++] = digits[--number];
        }
    }
    title[length] = '\0';
    SetWindowTextA(window, title);
}

static LRESULT u07_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *handled)
{
    HWND button;

    (void) lparam;
    (void) handled;
    if (message == WM_CREATE) {
        button = CreateWindowExA(0, "BUTTON", "Count", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20,
                                 20, 140, 32, window, (HMENU) U07_BUTTON_ID, GetModuleHandleA(NULL),
                                 NULL);
        u07_button_ok = button != NULL;
        u07_set_title(window, 0);
    } else if (message == WM_COMMAND) {
        if (LOWORD(wparam) == U07_BUTTON_ID && HIWORD(wparam) == BN_CLICKED) {
            u07_count++;
            u07_set_title(window, u07_count);
        }
    }
    return 0;
}

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U07";
    test.title = "U07BCMD";
    test.paint = NULL;
    test.on_message = u07_message;
    result = winutil_run(&test);
    if (winutil_is_auto()) {
        rawtest_begin("U07BCMD");
        rawtest_check(result >= 0, "window_ran");
        rawtest_check(u07_button_ok, "button_created");
        rawtest_note_u32("count", (DWORD) u07_count);
        rawtest_finish();
    }
    ExitProcess((UINT) result);
}
