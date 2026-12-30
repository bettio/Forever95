/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* DragAcceptFiles: what a window is to files dropped on it, told by its extended style. */
#include "kit.h"
#include <shellapi.h>

const char w16_name[] = "W16DROPS";

int w16_main(void)
{
    HWND hwnd = CreateWindow("STATIC", "", WS_POPUP, 10, 10, 50, 50, NULL, NULL,
                             (HINSTANCE) w16_init[5], NULL);

    w16_line("accepts");
    w16_hex("first", GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_ACCEPTFILES, 8);
    DragAcceptFiles(hwnd, TRUE);
    w16_hex("yes", GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_ACCEPTFILES, 8);
    DragAcceptFiles(hwnd, TRUE);
    w16_hex("again", GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_ACCEPTFILES, 8);
    DragAcceptFiles(hwnd, FALSE);
    w16_hex("no", GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_ACCEPTFILES, 8);
    DragAcceptFiles(NULL, TRUE);
    w16_flush();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
