/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * Ending the session (ADR-203): ExitWindowsEx, which SHELL32's Shut Down box
 * calls too. Every top-level window is asked whether the session may end and
 * told whether it does; then every process of the session ends, and init
 * learns how it ended: to start the shell again, to shut down, or to restart
 * the machine.
 */

#include "user32.h"

#include "gui_gateway.h"
#include "gui_window.h"
#include "init_services.h"
#include "process.h"
#include "user32_internal.h"
#include "user_startup.h"

#define EWX_SHUTDOWN 0x0001U
#define EWX_REBOOT 0x0002U
#define EWX_FORCE 0x0004U
#define EWX_POWEROFF 0x0008U
#define ENDSESSION_LOGOFF 0x80000000U

/* A restart asked for together with a shut down restarts (PROVISIONAL). */
static uint32_t how_of(uint32_t flags)
{
    if ((flags & EWX_REBOOT) != 0) {
        return INIT_SESSION_RESTART;
    }
    if ((flags & (EWX_SHUTDOWN | EWX_POWEROFF)) != 0) {
        return INIT_SESSION_SHUT_DOWN;
    }

    return INIT_SESSION_LOG_OFF;
}

/*
 * A message answered by the window's own thread, whatever thread that is.
 * A window gone, or whose thread has ended, has no objection: it answers 1.
 */
static uint32_t ask(GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                    uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t result = 1;

    if (window == NULL) {
        return result;
    }
    if (window->owner_tid != call->context.tid) {
        if (!user32_send_between(call, window, message, wparam, lparam, SMTO_NORMAL, false, 0,
                                 &result)) {
            result = 1;
        }
    } else if (!user32_send(call, hwnd, message, wparam, lparam, &result)) {
        result = 1;
    }

    return result;
}

/*
 * The top-level windows are asked WM_QUERYENDSESSION from the top down,
 * each on its own thread, its lParam ENDSESSION_LOGOFF for a log off. The
 * first to answer 0 stops it: those asked are told WM_ENDSESSION with FALSE,
 * itself included, and nothing ends. Otherwise each is told WM_ENDSESSION
 * with TRUE, and the session ends. EWX_FORCE asks and tells nobody. The
 * order, the refuser's own WM_ENDSESSION and the lParam of a shut down are
 * the documented ones (PROVISIONAL: B5). The Shut Down box's MS-DOS mode
 * asks as a restart does, and tells init the machine restarts into DOS
 * (ADR-450).
 */
bool user32_exit_windows_as(uint32_t flags, uint32_t how)
{
    GuiCall call;
    GuiWindowList list;
    uint32_t asked = 0;
    bool refused = false;
    uint32_t lparam = how == INIT_SESSION_LOG_OFF ? ENDSESSION_LOGOFF : 0;

    gui_gateway_enter(&call, GuiOpSendMessage);

    GuiWindows *windows = &user32_desktop()->windows;

    gui_window_list_start(windows, &list);
    for (const GuiWindow *window = gui_window_at_depth(windows, 0); window != NULL;
         window = gui_window_at_depth(windows, list.count)) {
        gui_window_list_add(windows, &list, window);
    }

    if ((flags & EWX_FORCE) == 0) {
        while (asked < list.count && !refused) {
            refused = ask(&call, gui_window_list_hwnd(windows, &list, asked), WM_QUERYENDSESSION, 0,
                          lparam) == 0;
            asked++;
        }
        for (uint32_t index = 0; index < asked; index++) {
            (void) ask(&call, gui_window_list_hwnd(windows, &list, index), WM_ENDSESSION,
                       refused ? FALSE : TRUE, lparam);
        }
    }

    gui_gateway_leave(&call);

    if (refused) {
        return false;
    }

    init_services_end_session(how);
    if (!init_services_is_init()) {
        process_exit(0);
    }

    return true;
}

bool user32_exit_windows(uint32_t flags)
{
    return user32_exit_windows_as(flags, how_of(flags));
}

/*
 * The caller's process ends with the others, as ExitProcess would end it,
 * once the call has answered TRUE; a refusal answers FALSE with the last
 * error left alone (PROVISIONAL). dwReserved is not looked at.
 */
BOOL WINAPI u32_ExitWindowsEx(UINT uFlags, DWORD dwReserved)
{
    (void) dwReserved;

    return user32_exit_windows(uFlags) ? TRUE : FALSE;
}
