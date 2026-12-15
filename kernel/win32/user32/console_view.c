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
 * (PROVISIONAL: Windows 95's window took it "on its own time", Q57CON), and
 * a shell hears of it as of any window's new title (Q84HOOK's HSHELL_REDRAW
 * at SetWindowTextA), or a taskbar's button would keep the window's first
 * title (PROVISIONAL: no probe has retitled a console under a shell yet).
 * The other way, each key the view's window retrieves comes back here to
 * become the console's input. A view whose console has ended is told with a
 * registered message, and closes its window itself (ADR-322).
 */

#include "console.h"
#include "gui_keyboard.h"
#include "handle_table.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

static void mark_views(uint32_t view_pid, const char *title)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList woken;

    gui_window_list_start(windows, &woken);
    gui_lock();
    for (GuiWindow *window = gui_window_next_in_paint_order(windows, NULL); window != NULL;
         window = gui_window_next_in_paint_order(windows, window)) {
        if (window->owner_pid != view_pid || window->parent != 0) {
            continue;
        }
        if (title != NULL) {
            (void) gui_window_text_set(windows, window, title);
            window->frame_whole = true;
        }
        user32_invalidate_client(window, window->client, false, false);
        gui_window_list_add(windows, &woken, window);
    }
    gui_unlock();

    for (uint32_t index = 0; index < woken.count; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &woken, index);

        if (window != NULL) {
            user32_queue_changed(window->owner_tid);
            if (title != NULL && window->visible) {
                user32_shell_tell_listed(HSHELL_REDRAW, window);
            }
        }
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

/*
 * The message a view's windows are posted when its console has ended, by
 * the name CONSOLE.EXE registers too (programs/include/console_host.h). It
 * only asks the view to look: any program can post it, and the view asks
 * the console itself whether it has gone (0xF032).
 */
#define VIEW_ENDED_MESSAGE "Forever95ConsoleEnded"

/*
 * Every top-level window of the view is posted the message, which the
 * view's own class answers and any other leaves alone, being registered.
 * A view whose window holds the capture is told nothing: its thread is in
 * a menu's or a move's loop, which hands out no posted message, or follows
 * a drag for its program, and the view goes with its console as one always
 * did.
 */
static bool view_ended(uint32_t view_pid)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t message = user32_register_message(VIEW_ENDED_MESSAGE);
    GuiWindowList told;
    bool any = false;

    if (message == 0) {
        return false;
    }
    gui_window_list_start(windows, &told);
    gui_lock();

    const GuiWindow *holder = user32_window(user32_desktop()->capture);
    bool hears = holder == NULL || holder->owner_pid != view_pid;

    for (GuiWindow *window = gui_window_next_in_paint_order(windows, NULL); hears && window != NULL;
         window = gui_window_next_in_paint_order(windows, window)) {
        if (window->owner_pid == view_pid && window->parent == 0) {
            gui_window_list_add(windows, &told, window);
        }
    }
    gui_unlock();

    for (uint32_t index = 0; index < told.count; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &told, index);

        if (window != NULL && user32_post_window(window->hwnd, message, 0, 0)) {
            any = true;
        }
    }

    return any;
}

static const ConsoleViewHooks hooks = {view_changed, view_titled, view_ended};

void user32_console_view_init(void)
{
    consoles_set_view_hooks(&hooks);
}

/* dwControlKeyState's lock bits, from the key state the programs see. */
static uint32_t lock_bits(const uint8_t *state)
{
    return ((state[VK_NUMLOCK] & GUI_KEY_TOGGLED) != 0 ? CONSOLE_KEY_NUM_LOCK : 0U) |
           ((state[VK_SCROLL] & GUI_KEY_TOGGLED) != 0 ? CONSOLE_KEY_SCROLL_LOCK : 0U) |
           ((state[VK_CAPITAL] & GUI_KEY_TOGGLED) != 0 ? CONSOLE_KEY_CAPS_LOCK : 0U);
}

/*
 * The key is the one the view just retrieved, so the key state the programs
 * see is as it was for that key, and gives its character as TranslateMessage
 * would. A key is taken only from the console's own viewer, and only
 * WM_KEYDOWN and WM_KEYUP: the view's system keys stay its own, so that
 * Alt+Space opens its menu (K03). Ctrl+C and Ctrl+Break, in processed mode,
 * reach the console's programs as control events, and so does the view's
 * WM_CLOSE, as a close they hear only if they asked (ADR-272).
 */
uint32_t user32_console_key(uint32_t input, uint32_t msg_address)
{
    GuiCall call;
    MSG message;
    ConsoleKey key;
    uint32_t character = 0;

    gui_gateway_enter(&call, GuiOpConsoleKey);

    Console *console = handle_table_find_console_input(process_handles(), input);
    bool viewer =
        console != NULL && !console->ended && console->view_pid == call.context.pid &&
        process_copy_in(&message, (const void *) (uintptr_t) msg_address, sizeof(message));
    bool closing = viewer && message.message == WM_CLOSE;
    bool taken = viewer && (message.message == WM_KEYDOWN || message.message == WM_KEYUP);

    if (taken) {
        const uint8_t *state = user32_desktop()->key_state;

        memset(&key, 0, sizeof(key));
        key.vk = (uint16_t) (message.wParam & 0xFFU);
        key.scan = (uint16_t) ((message.lParam >> 16) & 0xFFU);
        key.down = message.message == WM_KEYDOWN;
        key.extended = (message.lParam & (1U << 24)) != 0;
        if (gui_keyboard_char(state, key.vk, &character) && character <= 0xFFU) {
            key.ch = (uint8_t) character;
        }
        key.locks = lock_bits(state);
    }

    gui_gateway_leave(&call);

    if (closing) {
        (void) process_ctrl_event(console, PROCESS_CTRL_CLOSE_EVENT, 0);
        return 1;
    }
    if (!taken) {
        return 0;
    }
    switch (console_key(console, &key)) {
    case ConsoleKeyCtrlC:
        (void) process_ctrl_event(console, PROCESS_CTRL_C_EVENT, 0);
        break;
    case ConsoleKeyBreak:
        (void) process_ctrl_event(console, PROCESS_CTRL_BREAK_EVENT, 0);
        break;
    case ConsoleKeyQueued:
    case ConsoleKeyNone:
        break;
    }

    return 1;
}
