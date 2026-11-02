/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * BeginDeferWindowPos, DeferWindowPos and EndDeferWindowPos: placements
 * gathered for one thread's windows and made together. Gathering sends
 * nothing; EndDeferWindowPos makes them in Windows 95's phases, each window
 * asked, then all made, then each told (ADR-133).
 */

#include "user32.h"

#include "gui_defer.h"
#include "gui_gateway.h"
#include "user32_internal.h"

/*
 * The count is only a hint, a negative one included (Q31DLGX, begin_neg):
 * the entries are kept in a fixed table.
 */
DWORD WINAPI u32_BeginDeferWindowPos(LONG nNumWindows)
{
    GuiCall call;
    DWORD handle = 0;

    (void) nNumWindows;

    gui_gateway_enter(&call, GuiOpDeferWindowPos);

    GuiDefer *defer =
        gui_defer_begin(&user32_desktop()->defers, call.context.pid, call.context.tid);

    handle = defer != NULL ? defer->handle : 0;

    gui_gateway_leave(&call);

    return handle;
}

/*
 * A window of the caller's own is added after the others. A window that is
 * not, a destroyed one say, is answered with NULL (Q31DLGX, defer_dead), and
 * so is a deferral that is full. Either ends the deferral, which then names
 * nothing (PROVISIONAL: the probe never ended the old handle, and a program
 * that stores the answer has lost the handle anyway).
 */
DWORD WINAPI u32_DeferWindowPos(DWORD hWinPosInfo, DWORD hWnd, DWORD hWndInsertAfter, LONG x,
                                LONG y, LONG cx, LONG cy, DWORD uFlags)
{
    GuiCall call;
    DWORD handle = 0;

    gui_gateway_enter(&call, GuiOpDeferWindowPos);

    User32Desktop *state = user32_desktop();
    GuiDefer *defer = gui_defer_find(&state->defers, hWinPosInfo);
    const GuiWindow *window = user32_window(hWnd);

    if (defer != NULL && defer->owner_tid == call.context.tid) {
        GuiDeferEntry entry = {hWnd, hWndInsertAfter, x, y, cx, cy, uFlags};

        if (window != NULL && window->owner_tid == call.context.tid &&
            gui_defer_add(defer, &entry)) {
            handle = defer->handle;
        } else if (!defer->ending) {
            gui_defer_free(&state->defers, defer);
        }
    }

    gui_gateway_leave(&call);

    return handle;
}

BOOL WINAPI u32_EndDeferWindowPos(DWORD hWinPosInfo)
{
    GuiCall call;
    BOOL ended = FALSE;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    User32Desktop *state = user32_desktop();
    GuiDefer *defer = gui_defer_find(&state->defers, hWinPosInfo);

    if (defer != NULL && defer->owner_tid == call.context.tid && !defer->ending) {
        defer->ending = true;
        user32_place_deferred(&call, gui_defer_index(&state->defers, defer), defer->entries,
                              defer->count);
        defer = gui_defer_find(&state->defers, hWinPosInfo);
        if (defer != NULL) {
            gui_defer_free(&state->defers, defer);
        }
        ended = TRUE;
    }

    gui_gateway_leave(&call);

    return ended;
}
