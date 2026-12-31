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
 * Ending the session (ADR-203, ADR-828): ExitWindowsEx, which SHELL32's Shut
 * Down box calls too. Every top-level window but the calling thread's is asked
 * whether the session may end and told whether it does; then every process of
 * the session ends, and init learns how it ended: to start the shell again,
 * to shut down, or to restart the machine.
 */

#include "user32.h"

#include "gui_gateway.h"
#include "gui_window.h"
#include "init_services.h"
#include "process.h"
#include "thread.h"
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
 * A message answered by the window's own thread. A window gone, or whose
 * thread has ended, has no objection: it answers 1.
 */
static uint32_t ask(GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                    uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t result = 1;

    if (window == NULL || !user32_send_between(call, window, message, wparam, lparam, SMTO_NORMAL,
                                               false, 0, &result)) {
        return 1;
    }

    return result;
}

/* The top-level windows of every thread but the caller's, from the top down, hidden ones too. */
static void list_asked(const GuiCall *call, GuiWindows *windows, GuiWindowList *list)
{
    const GuiWindow *window;

    gui_window_list_start(windows, list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (window->owner_tid != call->context.tid) {
            gui_window_list_add(windows, list, window);
        }
    }
}

/* Where in the list the topmost window of that process is, which has one there. */
static uint32_t topmost_of(GuiWindows *windows, const GuiWindowList *list, uint32_t pid)
{
    uint32_t index = 0;

    while (gui_window_list_at(windows, list, index)->owner_pid != pid) {
        index++;
    }

    return index;
}

/* The same windows as they are told: one process after another, each where its topmost was. */
static void list_told(GuiWindows *windows, const GuiWindowList *asked, GuiWindowList *told)
{
    gui_window_list_start(windows, told);
    for (uint32_t first = 0; first < asked->count; first++) {
        uint32_t pid = gui_window_list_at(windows, asked, first)->owner_pid;

        if (topmost_of(windows, asked, pid) != first) {
            continue;
        }
        for (uint32_t index = first; index < asked->count; index++) {
            const GuiWindow *window = gui_window_list_at(windows, asked, index);

            if (window->owner_pid == pid) {
                gui_window_list_add(windows, told, window);
            }
        }
    }
}

/* The thread that asks, until every window has been told what came of it; 0 for none. */
static uint32_t asking_tid;

static bool being_asked(void)
{
    const Thread *asking = asking_tid != 0 ? thread_find(asking_tid) : NULL;

    return asking != NULL && asking->state != ThreadTerminated;
}

/*
 * The windows are asked WM_QUERYENDSESSION from the top down, each on its own
 * thread, its lParam ENDSESSION_LOGOFF for a log off and 0 for a shut down;
 * the first to answer 0 ends the asking. Then every one of them, asked or
 * not, is told WM_ENDSESSION with whether the session ends, process by
 * process, and the last error is 1 where it goes on (Q92END, Q97END2,
 * Q100END). The calling thread's own are neither asked nor told. EWX_FORCE
 * asks and tells nobody. The Shut Down box's MS-DOS mode asks as a restart
 * does, and tells init the machine restarts into DOS (ADR-450). While one
 * thread asks, another's call is refused at once (Q121SHD late).
 */
bool user32_exit_windows_as(uint32_t flags, uint32_t how)
{
    GuiCall call;
    bool refused = false;
    uint32_t lparam = how == INIT_SESSION_LOG_OFF ? ENDSESSION_LOGOFF : 0;

    if (being_asked()) {
        return false;
    }

    gui_gateway_enter(&call, GuiOpSendMessage);
    asking_tid = call.context.tid;

    if ((flags & EWX_FORCE) == 0) {
        GuiWindows *windows = &user32_desktop()->windows;
        GuiWindowList asked;
        GuiWindowList told;

        list_asked(&call, windows, &asked);
        list_told(windows, &asked, &told);
        for (uint32_t index = 0; index < asked.count && !refused; index++) {
            refused = ask(&call, gui_window_list_hwnd(windows, &asked, index), WM_QUERYENDSESSION,
                          0, lparam) == 0;
        }
        for (uint32_t index = 0; index < told.count; index++) {
            (void) ask(&call, gui_window_list_hwnd(windows, &told, index), WM_ENDSESSION,
                       refused ? FALSE : TRUE, lparam);
        }
    }

    asking_tid = 0;
    gui_gateway_leave(&call);

    if (refused) {
        thread_set_last_error(ERROR_INVALID_FUNCTION);
        return false;
    }

    init_services_end_session(how);
    if (!init_services_is_init()) {
        process_exit_with_session();
    }

    return true;
}

/*
 * The call comes back only where the session goes on (Q121END, a shut down).
 * dwReserved is not looked at.
 */
BOOL WINAPI u32_ExitWindowsEx(UINT uFlags, DWORD dwReserved)
{
    (void) dwReserved;

    return user32_exit_windows_as(uFlags, how_of(uFlags)) ? TRUE : FALSE;
}
