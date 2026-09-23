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
#include "scheduler.h"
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

/* mouse_event's flags. */
#define MOUSEEVENTF_MOVE 0x0001U
#define MOUSEEVENTF_LEFTDOWN 0x0002U
#define MOUSEEVENTF_LEFTUP 0x0004U
#define MOUSEEVENTF_RIGHTDOWN 0x0008U
#define MOUSEEVENTF_RIGHTUP 0x0010U
#define MOUSEEVENTF_MIDDLEDOWN 0x0020U
#define MOUSEEVENTF_MIDDLEUP 0x0040U
#define MOUSEEVENTF_ABSOLUTE 0x8000U

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

/* The window a record is for, decided now: the capture's holder, or what is under it. */
static const GuiWindow *target_of(const GuiInputRecord *record)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *target = user32_window(state->capture);

    if (target == NULL) {
        state->capture = 0;
        target = gui_window_from_point(&state->windows, record->x, record->y);
    }

    return target;
}

/* Whoever the front of the system's queue is for is woken to take it. */
static void wake_head_owner(void)
{
    const GuiInputRecord *head = gui_input_queue_peek(&user32_desktop()->input);
    const GuiWindow *target = head != NULL ? target_of(head) : NULL;

    if (target != NULL) {
        user32_queue_changed(target->owner_tid);
    }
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

        GuiInputRecord record = {
            message,
            state->pointer.x,
            state->pointer.y,
            state->pointer.keys,
            event.timestamp_ticks * MILLISECONDS_PER_TICK,
        };

        (void) gui_input_queue_push(&state->input, &record);
    }

    wake_head_owner();
}

/*
 * One record at a time, and only when it is for one of the caller's own
 * windows: a thread that takes its record and acts on it, taking the
 * capture say, has done so before the next one is placed (ADR-083). A
 * record for another thread's window waits for that thread, which is woken.
 */
void user32_claim_input(const GuiCall *call, GuiQueue *queue)
{
    GuiInputQueue *input = &user32_desktop()->input;

    if (queue->input_count != 0) {
        return;
    }

    for (const GuiInputRecord *head = gui_input_queue_peek(input); head != NULL;
         head = gui_input_queue_peek(input)) {
        const GuiWindow *target = target_of(head);

        if (target == NULL) {
            gui_input_queue_pop(input);
            continue;
        }
        if (target->owner_tid != call->context.tid) {
            user32_queue_changed(target->owner_tid);
            return;
        }

        MSG claimed = {
            target->hwnd,           head->message, head->keys,
            pack(head->x, head->y), head->time,    {head->x, head->y},
        };

        gui_lock();
        (void) gui_queue_input(queue, &claimed);
        gui_unlock();
        gui_input_queue_pop(input);
        wake_head_owner();
        return;
    }
}

/* A press in a child's client, told to its parents in theirs. */
static void notify_press(const GuiCall *call, uint32_t hwnd, int32_t x, int32_t y)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);
    const GuiWindow *parent = window != NULL ? gui_window_parent(windows, window) : NULL;

    if (parent != NULL) {
        user32_notify_parents(call, hwnd, WM_LBUTTONDOWN,
                              pack(x - parent->client.left, y - parent->client.top));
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
 * What Windows 95 sends on the way to delivering a mouse message (Q11CLICK,
 * Q12BUTN): WM_NCHITTEST, passed on to the parent while a window answers
 * HTTRANSPARENT; for a press, WM_PARENTNOTIFY to a child's parents, then
 * WM_MOUSEACTIVATE and the activation it asks for; then WM_SETCURSOR. A
 * window holding the capture is asked none of it: the message is its
 * client's wherever the pointer is. Elsewhere than a client the message is
 * the non-client one, with the hit test in wParam and the point on the
 * screen.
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

        if (raw == WM_LBUTTONDOWN && hit == HTCLIENT) {
            notify_press(call, hwnd, x, y);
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

    message->lParam = pack(x - window->client.left, y - window->client.top);

    return true;
}

/* A second producer beside the devices' top halves, with interrupts off, so never beside one. */
static void produce(InputEvent *event)
{
    event->timestamp_ticks = scheduler_ticks();
    (void) input_ring_push(input_system_ring(), event);
}

static void produce_button(uint8_t button, bool pressed)
{
    InputEvent event;

    memset(&event, 0, sizeof(event));
    event.type = InputPointerButton;
    event.u.button.button = button;
    event.u.button.pressed = pressed ? 1 : 0;
    produce(&event);
}

/*
 * What a program says the mouse did goes into the machine's input ring, as
 * the devices' own reports do, and comes out of it the same way: at the
 * caller's next GetMessageA, as Windows 95 has it wait in the system's queue.
 * A move comes first, then each button, in the order the flags are listed;
 * an absolute move places the pointer at a fraction of the screen, and a
 * relative one moves it with no acceleration (ADR-086).
 */
void WINAPI u32_mouse_event(DWORD dwFlags, DWORD dx, DWORD dy, DWORD cButtons, DWORD dwExtraInfo)
{
    GuiCall call;
    InputEvent event;

    (void) cButtons;
    (void) dwExtraInfo;
    gui_gateway_enter(&call, GuiOpMouseEvent);

    if ((dwFlags & MOUSEEVENTF_MOVE) != 0) {
        memset(&event, 0, sizeof(event));
        if ((dwFlags & MOUSEEVENTF_ABSOLUTE) != 0) {
            event.type = InputPointerAbsolute;
            event.u.absolute.x = (uint16_t) dx;
            event.u.absolute.y = (uint16_t) dy;
        } else {
            event.type = InputPointerMove;
            event.u.move.dx = (int32_t) dx;
            event.u.move.dy = (int32_t) dy;
        }
        produce(&event);
    }

    if ((dwFlags & MOUSEEVENTF_LEFTDOWN) != 0) {
        produce_button(InputButtonLeft, true);
    }
    if ((dwFlags & MOUSEEVENTF_LEFTUP) != 0) {
        produce_button(InputButtonLeft, false);
    }
    if ((dwFlags & MOUSEEVENTF_RIGHTDOWN) != 0) {
        produce_button(InputButtonRight, true);
    }
    if ((dwFlags & MOUSEEVENTF_RIGHTUP) != 0) {
        produce_button(InputButtonRight, false);
    }
    if ((dwFlags & MOUSEEVENTF_MIDDLEDOWN) != 0) {
        produce_button(InputButtonMiddle, true);
    }
    if ((dwFlags & MOUSEEVENTF_MIDDLEUP) != 0) {
        produce_button(InputButtonMiddle, false);
    }

    gui_gateway_leave(&call);
}

void user32_pointer_moved_under(void)
{
    User32Desktop *state = user32_desktop();
    const GuiPointer *pointer = &state->pointer;

    /* Before the pointer has been heard from there is no pointer to move. */
    if (!pointer->seen) {
        return;
    }

    GuiInputRecord record = {
        WM_MOUSEMOVE,
        pointer->x,
        pointer->y,
        pointer->keys,
        scheduler_ticks() * MILLISECONDS_PER_TICK,
    };

    (void) gui_input_queue_push(&state->input, &record);
    wake_head_owner();
}

void user32_release_capture(const GuiCall *call)
{
    User32Desktop *state = user32_desktop();
    uint32_t held = state->capture;

    if (held == 0) {
        return;
    }

    state->capture = 0;
    user32_send(call, held, WM_CAPTURECHANGED, 0, 0, NULL);
    user32_pointer_moved_under();
}
