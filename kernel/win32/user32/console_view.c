/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The window system's side of a console's view (ADR-171). The kernel tells
 * a view when what its console shows has changed, or its title has; here
 * the view's top-level windows are marked for painting, and its thread is
 * told to look, as an uncovered window of another thread is (ADR-077). The
 * view reads the console again when it paints. A new title is stored at
 * once, so that FindWindowA finds it as soon as SetConsoleTitleA returns
 * (PROVISIONAL: Windows 95's window took it "on its own time", Q57CON).
 */

#include "console.h"
#include "libk.h"
#include "user32_internal.h"

static void mark_views(uint32_t view_pid, const char *title)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t woken[GUI_WINDOW_CAPACITY];
    uint32_t woken_count = 0;

    gui_lock();
    for (GuiWindow *window = gui_window_next_in_paint_order(windows, NULL); window != NULL;
         window = gui_window_next_in_paint_order(windows, window)) {
        if (window->owner_pid != view_pid || window->parent != 0) {
            continue;
        }
        if (title != NULL) {
            size_t length = strlen(title);

            if (length >= sizeof(window->title)) {
                length = sizeof(window->title) - 1U;
            }
            memcpy(window->title, title, length);
            window->title[length] = '\0';
            window->frame_whole = true;
        }
        user32_invalidate_client(window, window->client, false, false);
        woken[woken_count++] = window->owner_tid;
    }
    gui_unlock();

    for (uint32_t index = 0; index < woken_count; index++) {
        user32_queue_changed(woken[index]);
    }
}

static void view_changed(uint32_t view_pid)
{
    mark_views(view_pid, NULL);
}

static void view_titled(uint32_t view_pid, const char *title)
{
    mark_views(view_pid, title);
}

static const ConsoleViewHooks hooks = {view_changed, view_titled};

void user32_console_view_init(void)
{
    consoles_set_view_hooks(&hooks);
}
