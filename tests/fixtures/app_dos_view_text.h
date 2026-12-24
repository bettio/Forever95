/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the tests of DOS pictures share once app_dos_view.h's is there: the
 * screen's own size, and a program's last words in its console's window.
 */

#ifndef _APP_DOS_VIEW_TEXT_H_
#define _APP_DOS_VIEW_TEXT_H_

#include "app_dos_view.h"

__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define WM_CLOSE 0x0010U
#define DESKTOP_WIDTH 640
#define DESKTOP_HEIGHT 480

/* The console's window with the text of a program that has ended, closed by its box. */
static int text_stays(void *process, const char *title)
{
    void *window = 0;
    unsigned long waited;
    char now[64] = "";

    for (unsigned long tries = 0; tries < TRIES; tries++) {
        int visible = 0;

        CALL(window = FindWindowA("tty", 0));
        if (window != 0) {
            CALL(visible = IsWindowVisible(window));
            CALL(GetWindowTextA(window, now, sizeof(now)));
        }
        if (visible && app_text_equal(now, title)) {
            break;
        }
        rest();
    }
    if (!app_text_equal(now, title) || !screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT)) {
        return 0;
    }
    CALL(PostMessageA(window, WM_CLOSE, 0, 0));
    CALL(waited = WaitForSingleObject(process, END_WAIT));

    return waited == WAIT_OBJECT_0;
}

#endif /* _APP_DOS_VIEW_TEXT_H_ */
