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

/*
 * Typed characters go into the window's title ('|' is left out, being the
 * result line's separator). Enter ends the program, with exit status 0 if
 * the title holds at least one character and every one came through the
 * expected sequence (every WM_CHAR arriving while its key is still down,
 * after a WM_KEYDOWN and before the matching WM_KEYUP) and 1 otherwise.
 * Backspace takes the last character back. With /auto it closes on its own
 * timer, having seen no keys.
 */

#include "RAWTEST.H"
#include "WINUTIL.H"

#define U10_TEXT_CAP 20

static char u10_text[U10_TEXT_CAP + 1];
static int u10_length;
static DWORD u10_downs;
static DWORD u10_ups;
static DWORD u10_chars;
static int u10_keys_held;
static int u10_order_ok = 1;

static void u10_show(HWND window)
{
    u10_text[u10_length] = '\0';
    SetWindowTextA(window, u10_length > 0 ? u10_text : "U10KEY");
}

static void u10_char(HWND window, WPARAM wparam)
{
    u10_chars++;
    if (u10_keys_held == 0) {
        u10_order_ok = 0;
    }
    if (wparam == '\r') {
        DestroyWindow(window);
    } else if (wparam == '\b') {
        if (u10_length > 0) {
            u10_length--;
            u10_show(window);
        }
    } else if (wparam >= 0x20 && wparam != '|' && u10_length < U10_TEXT_CAP) {
        u10_text[u10_length++] = (char) wparam;
        u10_show(window);
    }
}

static LRESULT u10_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *handled)
{
    if (message == WM_KEYDOWN) {
        u10_downs++;
        /* A repeat is a second press with no release between. */
        if ((lparam & 0x40000000L) == 0) {
            u10_keys_held++;
        }
    } else if (message == WM_KEYUP) {
        u10_ups++;
        if (u10_keys_held > 0) {
            u10_keys_held--;
        }
    } else if (message == WM_CHAR) {
        u10_char(window, wparam);
        *handled = 1;
    }
    return 0;
}

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U10";
    test.title = "U10KEY";
    test.paint = NULL;
    test.on_message = u10_message;
    result = winutil_run(&test);
    rawtest_begin("U10KEY");
    rawtest_check(result >= 0, "window_ran");
    if (!winutil_is_auto()) {
        rawtest_check(u10_length > 0, "typed");
        rawtest_check(u10_order_ok, "order");
    }
    rawtest_note_u32("downs", u10_downs);
    rawtest_note_u32("chars", u10_chars);
    rawtest_note_u32("ups", u10_ups);
    u10_text[u10_length] = '\0';
    rawtest_note_str("text", u10_length > 0 ? u10_text : "-");
    rawtest_finish();
}
