/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "input_ring.h"
#include "input_system.h"
#include "libk.h"
#include "user32_internal.h"

/*
 * Pointer input, from the machine's input ring to a window's procedure
 * (ADR-083). Routing happens only at a safe point, in normal kernel context
 * with interrupts off: the pointer moves, the window under it or the one
 * holding the capture is found, and the event waits in that window's
 * thread's queue. The rest happens on that thread, in its own GetMessageA,
 * because everything the window is asked on the way is a message to its
 * procedure: the hit test, the activation and the cursor. The router itself
 * never calls a program (documents/11 §8).
 */

#define MILLISECONDS_PER_TICK 10U

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

void user32_route_input(void)
{
    User32Desktop *state = user32_desktop();
    RECT screen = {0, 0, GUI_SCREEN_WIDTH, GUI_SCREEN_HEIGHT};
    InputEvent event;

    while (input_ring_pop(input_system_ring(), &event)) {
        uint32_t message = gui_pointer_message(gui_pointer_apply(&state->pointer, &event, screen));

        user32_move_cursor();
        if (message == 0) {
            continue;
        }

        int32_t x = state->pointer.x;
        int32_t y = state->pointer.y;
        const GuiWindow *target = user32_window(state->capture);

        if (target == NULL) {
            state->capture = 0;
            target = gui_window_from_point(&state->windows, x, y);
        }
        if (target == NULL) {
            continue;
        }

        MSG input = {
            target->hwnd,
            message,
            state->pointer.keys,
            pack(x, y),
            event.timestamp_ticks * MILLISECONDS_PER_TICK,
            {x, y},
        };

        user32_queue_input(target, &input);
    }
}

/*
 * The window clicked asks its parents whether to activate; the top-level
 * window it belongs to becomes the foreground one unless the answer says
 * not to. The click itself is dropped when the answer says to eat it.
 */
static bool mouse_activate(const GuiCall *call, uint32_t hwnd, uint32_t hit)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    uint32_t top = gui_window_root(windows, window)->hwnd;
    uint32_t answer = MA_ACTIVATE;

    user32_send(call, hwnd, WM_MOUSEACTIVATE, top, pack((int32_t) hit, WM_LBUTTONDOWN), &answer);
    if (answer == MA_ACTIVATE || answer == MA_ACTIVATEANDEAT) {
        user32_activate(call, top);
    }

    return answer != MA_ACTIVATEANDEAT && answer != MA_NOACTIVATEANDEAT;
}

/*
 * What Windows sends on the way to delivering a mouse message: WM_NCHITTEST,
 * passed on to the parent while a window answers HTTRANSPARENT; for a press,
 * WM_MOUSEACTIVATE and the activation it asks for; then WM_SETCURSOR. A
 * window holding the capture is asked none of it: the message is its client's
 * wherever the pointer is. A press in a child's client tells its parents
 * with WM_PARENTNOTIFY. Elsewhere than a client the message is the
 * non-client one, with the hit test in wParam and the point on the screen
 * (PROVISIONAL until measured).
 */
bool user32_cook_input(const GuiCall *call, MSG *message)
{
    User32Desktop *state = user32_desktop();
    uint32_t hwnd = message->hwnd;
    uint32_t raw = message->message;
    int32_t x = message->pt.x;
    int32_t y = message->pt.y;
    uint32_t hit = HTCLIENT;
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->owner_tid != call->context.tid) {
        return false;
    }

    if (state->capture != hwnd) {
        for (;;) {
            hit = HTNOWHERE;
            user32_send(call, hwnd, WM_NCHITTEST, 0, pack(x, y), &hit);
            if (hit != HTTRANSPARENT) {
                break;
            }

            window = user32_window(hwnd);
            const GuiWindow *parent =
                window != NULL ? gui_window_parent(&state->windows, window) : NULL;

            if (parent == NULL || parent->owner_tid != call->context.tid) {
                return false;
            }
            hwnd = parent->hwnd;
        }

        if (raw == WM_LBUTTONDOWN && !mouse_activate(call, hwnd, hit)) {
            return false;
        }

        user32_send(call, hwnd, WM_SETCURSOR, hwnd, pack((int32_t) hit, raw), NULL);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return false;
    }

    message->hwnd = hwnd;
    if (hit != HTCLIENT) {
        message->message = raw - WM_MOUSEMOVE + WM_NCMOUSEMOVE;
        message->wParam = hit;
        return true;
    }

    int32_t client_x = x - window->client.left;
    int32_t client_y = y - window->client.top;

    message->lParam = pack(client_x, client_y);

    if (raw == WM_LBUTTONDOWN && window->parent != 0) {
        const GuiWindow *parent = gui_window_parent(&state->windows, window);

        if (parent != NULL) {
            user32_notify_parents(call, hwnd, WM_LBUTTONDOWN,
                                  pack(x - parent->client.left, y - parent->client.top));
        }
    }

    return user32_window(hwnd) != NULL;
}
