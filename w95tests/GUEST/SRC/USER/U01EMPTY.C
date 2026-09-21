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

void w95t_entry(void)
{
    WinutilTest test;
    int result;

    test.class_name = "W95T_U01";
    test.title = "U01EMPTY";
    test.paint = NULL;
    test.on_message = NULL;
    result = winutil_run(&test);
    if (winutil_is_auto()) {
        rawtest_begin("U01EMPTY");
        rawtest_check(result >= 0, "window_ran");
        rawtest_finish();
    }
    ExitProcess((UINT) result);
}
