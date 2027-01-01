/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "gui_metrics.h"
#include "gui_region.h"
#include "input_ring.h"
#include "input_system.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_startup.h"

/*
 * Input, from the machine's input ring to a window's procedure (ADR-083,
 * ADR-088). Routing happens only at a safe point, in normal kernel context
 * with interrupts off: the pointer moves or the keyboard's state changes,
 * and the event waits in the system's queue, becoming its message there.
 * Which window it is for is decided when it reaches the front: the one
 * under the pointer or holding the capture, or for a key the one with the
 * focus. The rest happens on that window's thread, in its own GetMessageA,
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
/* Introduced in Windows NT 4.0; not in Windows 95. */
#define MOUSEEVENTF_WHEEL 0x0800U
#define MOUSEEVENTF_ABSOLUTE 0x8000U

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

/*
 * A key is for the window with the focus. With none, it is for the active
 * window, as a system key whatever Alt is doing (Q13KEYS, no_focus).
 */
static const GuiWindow *key_target(uint32_t *message)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *target = user32_window(state->focus);

    if (target != NULL) {
        return target;
    }

    target = user32_window(state->active);
    if (*message == WM_KEYDOWN) {
        *message = WM_SYSKEYDOWN;
    } else if (*message == WM_KEYUP) {
        *message = WM_SYSKEYUP;
    }

    return target;
}

/*
 * Whether a record is told where the pointer is, to the window there or the
 * capture's holder: a move or a button. A key and the wheel go to the focus.
 */
static bool is_placed(uint32_t message)
{
    return message == WM_MOUSEMOVE || gui_pointer_is_button(message);
}

/* The system-modal window, or NULL for none: one that went is none (ADR-294). */
static const GuiWindow *system_modal(User32Desktop *state)
{
    const GuiWindow *window = user32_window(state->system_modal);

    if (window == NULL) {
        state->system_modal = 0;
    }

    return window;
}

/* Whether @p window is the system-modal window or one of its children's. */
static bool within(const GuiWindow *window, const GuiWindow *modal)
{
    for (const GuiWindow *at = window; at != NULL; at = user32_window(at->parent)) {
        if (at == modal) {
            return true;
        }
    }

    return false;
}

/*
 * The window a record is for, decided now: the capture's holder, or what is
 * under it, or for a key where the focus is. @p message receives the
 * message the window is to get. While a window is system-modal, a pointer
 * record outside it is no window's, so it is dropped, and a key outside it
 * goes to it (ADR-294).
 *
 * The wheel is for the window with the focus and for no other: whoever holds
 * the capture or is under the pointer, and the active window when nobody has
 * the focus, hear nothing of it (PROVISIONAL).
 */
static const GuiWindow *target_of(const GuiInputRecord *record, uint32_t *message)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *modal = system_modal(state);

    *message = record->message;
    if (gui_keyboard_is_key_message(record->message)) {
        const GuiWindow *keyed = key_target(message);

        return modal == NULL || within(keyed, modal) ? keyed : modal;
    }
    if (record->message == WM_MOUSEWHEEL) {
        const GuiWindow *focused = user32_window(state->focus);

        return modal == NULL || within(focused, modal) ? focused : NULL;
    }

    const GuiWindow *target = user32_window(state->capture);

    if (target == NULL) {
        state->capture = 0;
        target = gui_window_from_point(&state->windows, record->x, record->y);
    }

    return modal == NULL || within(target, modal) ? target : NULL;
}

/*
 * Whoever the front of the system's queue is for is woken to take it. A
 * record under no window, a click on the desktop, is still decided only when
 * a thread comes to take it, since a capture taken meanwhile would make it
 * that window's; so every waiting thread is woken, and the first to look
 * drops it if it is still no window's. Otherwise nothing would ever come for
 * it, and everything behind it would wait.
 */
static void wake_head_owner(void)
{
    const GuiInputRecord *head = gui_input_queue_peek(&user32_desktop()->input);
    uint32_t message = 0;
    const GuiWindow *target = head != NULL ? target_of(head, &message) : NULL;

    if (target != NULL) {
        user32_queue_changed(target->owner_tid);
    } else if (head != NULL) {
        user32_wake_all_queues();
    }
}

/* Shift and Ctrl as a mouse message's wParam has them, from the keyboard as it is now. */
static uint32_t modifier_keys(void)
{
    const uint8_t *keys = user32_desktop()->keyboard.state;
    uint32_t bits = 0;

    if ((keys[VK_SHIFT] & GUI_KEY_DOWN) != 0) {
        bits |= MK_SHIFT;
    }
    if ((keys[VK_CONTROL] & GUI_KEY_DOWN) != 0) {
        bits |= MK_CONTROL;
    }

    return bits;
}

/* The buttons as GetAsyncKeyState reads them, beside the keys. */
static void follow_buttons(User32Desktop *state)
{
    uint32_t keys = state->pointer.keys;

    gui_keyboard_button(&state->keyboard, VK_LBUTTON, (keys & MK_LBUTTON) != 0);
    gui_keyboard_button(&state->keyboard, VK_RBUTTON, (keys & MK_RBUTTON) != 0);
    gui_keyboard_button(&state->keyboard, VK_MBUTTON, (keys & MK_MBUTTON) != 0);
}

/*
 * A key's message is decided as it happens, from the keyboard as it is then.
 * A hot key's press goes no further: not to the focus, nor to a switch
 * between windows (PROVISIONAL: Alt+Tab as a hot key was only registered).
 */
static void route_key(const InputEvent *event)
{
    User32Desktop *state = user32_desktop();
    GuiKeyStroke stroke;

    if (!gui_keyboard_apply(&state->keyboard, &event->u.key, &stroke)) {
        return;
    }
    if (event->u.key.pressed != 0 && user32_hot_key_pressed(stroke.vk)) {
        gui_keyboard_take(&state->keyboard, stroke.vk);
        user32_switch_hot_key();
        return;
    }

    GuiInputRecord record = {
        stroke.message,
        state->pointer.x,
        state->pointer.y,
        0,
        event->timestamp_ticks * MILLISECONDS_PER_TICK,
        stroke.vk,
        stroke.lparam,
        0,
    };

    (void) gui_input_queue_push(&state->input, &record);
}

/* The pointer moved inside ClipCursor's rectangle, while there is one. */
static void keep_inside_clip(User32Desktop *state)
{
    if (!state->cursor_clipped) {
        return;
    }
    if (state->pointer.x < state->cursor_clip.left) {
        state->pointer.x = state->cursor_clip.left;
    }
    if (state->pointer.x >= state->cursor_clip.right) {
        state->pointer.x = state->cursor_clip.right - 1;
    }
    if (state->pointer.y < state->cursor_clip.top) {
        state->pointer.y = state->cursor_clip.top;
    }
    if (state->pointer.y >= state->cursor_clip.bottom) {
        state->pointer.y = state->cursor_clip.bottom - 1;
    }
}

void user32_route_input(void)
{
    User32Desktop *state = user32_desktop();
    RECT screen = gui_screen_rect();
    InputEvent event;

    while (input_system_pop(&event)) {
        if (event.type == InputKey) {
            route_key(&event);
            continue;
        }

        /* A move stops at ClipCursor's edge; an absolute place is the screen's, then kept inside.
         */
        RECT bounds =
            state->cursor_clipped && event.type == InputPointerMove ? state->cursor_clip : screen;
        gui_pointer_change_t change = gui_pointer_apply(&state->pointer, &event, bounds);

        keep_inside_clip(state);
        uint32_t message = gui_pointer_message(change, state->pointer.button);

        follow_buttons(state);
        user32_move_cursor();
        if (message == 0) {
            continue;
        }

        GuiInputRecord record = {
            message,
            state->pointer.x,
            state->pointer.y,
            state->pointer.keys | modifier_keys(),
            event.timestamp_ticks * MILLISECONDS_PER_TICK,
            0,
            0,
            message == WM_MOUSEWHEEL ? event.u.wheel.turn : 0,
        };

        (void) gui_input_queue_push(&state->input, &record);
    }

    wake_head_owner();
    user32_caret_blink();
}

uint32_t user32_input_waiting_kinds(uint32_t tid)
{
    const GuiInputQueue *input = &user32_desktop()->input;
    const GuiInputRecord *record;
    uint32_t kinds = 0;

    for (uint32_t index = 0; (record = gui_input_queue_at(input, index)) != NULL; index++) {
        uint32_t message = 0;
        const GuiWindow *target = target_of(record, &message);

        if (target == NULL) {
            continue;
        }
        if (target->owner_tid != tid) {
            break;
        }
        kinds |= gui_queue_input_kind(message);
    }

    return kinds;
}

/*
 * A button's state as the program reads it with GetKeyState follows the
 * records it is given, as a key's does: down from its press, up from its
 * release, and its toggle bit flipped by each of its own presses (Q26RBTN).
 * A record a modal loop takes counts as given.
 */
static void button_state(uint8_t *key_state, uint32_t message)
{
    static const uint8_t vk_of[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON};

    if (!gui_pointer_is_button(message)) {
        return;
    }

    uint32_t button = (message - WM_LBUTTONDOWN) / 3U;
    uint8_t vk = vk_of[button];

    if (message == WM_LBUTTONUP + 3U * button) {
        key_state[vk] &= (uint8_t) ~GUI_KEY_DOWN;
    } else {
        key_state[vk] ^= GUI_KEY_TOGGLED;
        key_state[vk] |= GUI_KEY_DOWN;
    }
}

/*
 * A modal loop takes the pointer's records, past any key waiting before one,
 * as Windows 95's move loop reads the mouse first: a key typed before the
 * button was let go is left for afterwards (Q15NCWIN, move_escape). Only with
 * no pointer record waiting is a key looked at, and only Escape taken. The
 * wheel's turns are taken with the pointer's records, and the loops do nothing
 * with them, as Windows NT 4.0's (PROVISIONAL).
 */
bool user32_take_tracked_input(GuiInputRecord *record_out, bool *escape_out)
{
    GuiInputQueue *input = &user32_desktop()->input;

    *escape_out = false;
    user32_route_input();

    for (uint32_t index = 0; gui_input_queue_at(input, index) != NULL; index++) {
        const GuiInputRecord *record = gui_input_queue_at(input, index);

        if (!gui_keyboard_is_key_message(record->message)) {
            *record_out = *record;
            button_state(user32_desktop()->key_state, record->message);
            gui_input_queue_remove(input, index);
            return true;
        }
    }

    for (uint32_t index = 0; gui_input_queue_at(input, index) != NULL; index++) {
        const GuiInputRecord *record = gui_input_queue_at(input, index);

        if ((record->message == WM_KEYDOWN || record->message == WM_SYSKEYDOWN) &&
            record->vk == VK_ESCAPE) {
            *record_out = *record;
            gui_input_queue_remove(input, index);
            *escape_out = true;
            return true;
        }
    }

    return false;
}

/*
 * A menu's loop reads the system's queue in order, the mouse's records and the
 * keyboard's alike, as Windows 95's does (Q20MENU): it looks at the next one,
 * and takes it only if it is the menu's. A turn of the wheel is dropped
 * unseen, as Windows NT 4.0 drops it for a thread in a menu (PROVISIONAL): as
 * a record of the pointer's it would select what is under it.
 */
bool user32_peek_input(GuiInputRecord *record_out)
{
    GuiInputQueue *input = &user32_desktop()->input;
    const GuiInputRecord *record;

    user32_route_input();
    while ((record = gui_input_queue_at(input, 0)) != NULL && record->message == WM_MOUSEWHEEL) {
        gui_input_queue_remove(input, 0);
    }

    if (record == NULL) {
        return false;
    }

    *record_out = *record;

    return true;
}

uint32_t user32_buttons_queued(void)
{
    const GuiInputQueue *input = &user32_desktop()->input;
    uint32_t buttons = 0;
    const GuiInputRecord *record;

    for (uint32_t index = 0; (record = gui_input_queue_at(input, index)) != NULL; index++) {
        if (gui_pointer_is_button(record->message)) {
            buttons++;
        }
    }

    return buttons;
}

void user32_drop_input(void)
{
    User32Desktop *state = user32_desktop();
    const GuiInputRecord *record = gui_input_queue_at(&state->input, 0);

    if (record == NULL) {
        return;
    }

    /* A key the menu took was still pressed and let go, as GetKeyState tells it. */
    if (gui_keyboard_is_key_message(record->message)) {
        gui_keyboard_retrieve(state->key_state, record->message, record->vk, record->lparam);
    }
    button_state(state->key_state, record->message);
    gui_input_queue_remove(&state->input, 0);
}

/*
 * A press on a child is told to its parent and to every parent above it,
 * each given the point in its own client, unless the child pressed asks
 * not to; a parent between that asks not to for itself is told and passes
 * it on (Q33COMBO, simple: a press on CBS_SIMPLE's list reaches the box at
 * 22,42 and the dialog at 28,49, though the box has WS_EX_NOPARENTNOTIFY).
 */
static void notify_press(const GuiCall *call, uint32_t hwnd, uint32_t press, int32_t x, int32_t y)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->ex_style & WS_EX_NOPARENTNOTIFY) != 0) {
        return;
    }
    while (window != NULL && user32_child_style(window->style)) {
        const GuiWindow *parent = gui_window_parent(windows, window);

        if (parent == NULL) {
            return;
        }

        uint32_t parent_hwnd = parent->hwnd;

        user32_send(call, parent_hwnd, WM_PARENTNOTIFY, press,
                    pack(x - parent->client.left, y - parent->client.top), NULL);
        window = user32_window(parent_hwnd);
    }
}

/*
 * The window clicked asks its parents whether to activate; the top-level
 * window it belongs to becomes the foreground one unless the answer says
 * not to. The click itself is dropped when the answer says to eat it.
 */
static bool mouse_activate(const GuiCall *call, uint32_t hwnd, uint32_t hit, uint32_t press)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    uint32_t top = gui_window_root(windows, window)->hwnd;
    uint32_t answer = MA_ACTIVATE;

    user32_send(call, hwnd, WM_MOUSEACTIVATE, top, pack((int32_t) hit, press), &answer);
    /* Only a click in a client is WA_CLICKACTIVE; one on the frame is WA_ACTIVE (Q15NCWIN, close).
     */
    if (answer == MA_ACTIVATE || answer == MA_ACTIVATEANDEAT) {
        user32_activate(call, top, hit == HTCLIENT ? WA_CLICKACTIVE : WA_ACTIVE);
    }

    return answer != MA_ACTIVATEANDEAT && answer != MA_NOACTIVATEANDEAT;
}

/*
 * A size grip that answers HTBOTTOMRIGHT is its top-level window's corner:
 * the pointer is that window's, as on its own sizing border, and nothing more
 * is asked of the grip (Q32SBAR, grip_press; PROVISIONAL for a grip anywhere
 * but the corner of a sizable window). Any other child that answers it where
 * it meets a sizable window's client corner is that window's corner the same
 * way: the window is asked and sized as at its own border, and the child is
 * told nothing but the hit tests (Q48CCA, status_grip: COMCTL32's status bar
 * at its parent's client corner; PROVISIONAL for how near, and for a window
 * further up). A child's own size box is one such child (PROVISIONAL: only
 * its picture was measured, Windows 95 shot N01).
 */
static uint32_t size_grip_owner(uint32_t hwnd, uint32_t hit)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);

    if (hit != HTBOTTOMRIGHT || window == NULL || window->parent == 0) {
        return hwnd;
    }

    const GuiWindow *sized =
        window->class_atom == USER32_SCROLLBAR_ATOM && (window->style & SBS_SIZEGRIP) != 0
            ? gui_window_root(windows, window)
            : gui_window_corner_sizes(windows, window);

    return sized != NULL && sized != window && sized->owner_tid == window->owner_tid ? sized->hwnd
                                                                                     : hwnd;
}

/*
 * The window that has the pointer at a message's place, and its part there:
 * WM_NCHITTEST, passed on while a window answers HTTRANSPARENT. The answer is
 * whether anything is delivered.
 */
static bool ask_where(const GuiCall *call, const MSG *message, uint32_t *hwnd_out,
                      uint32_t *hit_out)
{
    User32Desktop *state = user32_desktop();
    uint32_t hwnd = message->hwnd;
    int32_t x = message->pt.x;
    int32_t y = message->pt.y;
    uint32_t hit;

    /*
     * A disabled top-level window is told only that the pointer is over it,
     * in error, and nothing is delivered (Q21MBOX, mb_owner_click).
     */
    const GuiWindow *root = gui_window_root(&state->windows, user32_window(hwnd));

    if (root != NULL && (root->style & WS_DISABLED) != 0) {
        user32_send(call, root->hwnd, WM_SETCURSOR, root->hwnd, pack(HTERROR, message->message),
                    NULL);
        return false;
    }

    for (;;) {
        hit = HTNOWHERE;
        user32_send(call, hwnd, WM_NCHITTEST, 0, pack(x, y), &hit);
        if (hit != HTTRANSPARENT) {
            break;
        }

        /*
         * A child that lets the pointer through hands it to what lies
         * under it there: a sibling below it, as deep as the point goes,
         * and failing one its parent (GALLERY: the tab control's display
         * area over the page under it; a group box over nothing, the
         * dialog).
         */
        const GuiWindow *window = user32_window(hwnd);
        const GuiWindow *under =
            window != NULL ? gui_window_below_at(&state->windows, window, x, y) : NULL;
        const GuiWindow *next =
            under != NULL ? under
                          : (window != NULL ? gui_window_parent(&state->windows, window) : NULL);

        if (next == NULL || next->owner_tid != call->context.tid) {
            return false;
        }
        hwnd = next->hwnd;
    }

    *hwnd_out = size_grip_owner(hwnd, hit);
    *hit_out = hit;

    return true;
}

/*
 * A mouse message as its window is given it. Only this one is the double
 * click: what was sent on the way still named the press (Q22MEMO dbl_third).
 * A client gets one only if its class asks for them; the frame always does
 * (bar_down2).
 */
static void give_pointer(MSG *message, const GuiWindow *window, uint32_t hit, bool second)
{
    uint32_t given = message->message;

    if (second && (hit != HTCLIENT || (window->class_style & CS_DBLCLKS) != 0)) {
        given += WM_LBUTTONDBLCLK - WM_LBUTTONDOWN;
    }
    message->hwnd = window->hwnd;
    if (hit != HTCLIENT) {
        message->message = given - WM_MOUSEMOVE + WM_NCMOUSEMOVE;
        message->wParam = hit;
        return;
    }

    message->message = given;
    message->lParam = pack(message->pt.x - window->client.left, message->pt.y - window->client.top);
}

/*
 * Where a record of the pointer's goes, the window and its part. It is known
 * before the record is taken where a filter had to have it (hold_to_filter).
 */
typedef struct PointerPlace
{
    bool known;
    uint32_t hwnd;
    uint32_t hit;
} PointerPlace;

static bool find_place(const GuiCall *call, const MSG *message, const PointerPlace *place,
                       uint32_t *hwnd_out, uint32_t *hit_out)
{
    if (!place->known) {
        return ask_where(call, message, hwnd_out, hit_out);
    }
    *hwnd_out = place->hwnd;
    *hit_out = place->hit;

    return true;
}

/*
 * What Windows 95 sends on the way to delivering a mouse message (Q11CLICK,
 * Q12BUTN): WM_NCHITTEST; for a press, WM_PARENTNOTIFY to a child's parents,
 * then WM_MOUSEACTIVATE and the activation it asks for; then WM_SETCURSOR. A
 * window holding the capture is asked none of it: the message is its
 * client's wherever the pointer is. Elsewhere than a client the message is
 * the non-client one, with the hit test in wParam and the point on the
 * screen.
 */
static bool cook_input(const GuiCall *call, MSG *message, const PointerPlace *place)
{
    User32Desktop *state = user32_desktop();
    uint32_t hwnd = message->hwnd;
    uint32_t raw = message->message;
    int32_t x = message->pt.x;
    int32_t y = message->pt.y;
    uint32_t hit = HTCLIENT;
    const GuiWindow *window = user32_window(hwnd);

    /*
     * A key message is the window's as it is; retrieving it is what moves
     * the key state the program reads (Q13KEYS).
     */
    if (gui_keyboard_is_key_message(raw)) {
        bool delivered = user32_switch_key(call, message);

        gui_keyboard_retrieve(state->key_state, message->message, message->wParam, message->lParam);
        return delivered && window != NULL && window->owner_tid == call->context.tid;
    }

    if (window == NULL || window->owner_tid != call->context.tid) {
        return false;
    }
    /* The wheel comes as it is too: nothing is asked of the window on its way. */
    if (raw == WM_MOUSEWHEEL) {
        return true;
    }
    button_state(state->key_state, raw);
    user32_pointer_taken(call);

    if (state->capture != hwnd) {
        if (!find_place(call, message, place, &hwnd, &hit)) {
            return false;
        }

        /*
         * A press on a child's own scroll bar is told as well (Q22MEMO,
         * bar_down), and every button's press is, by its own name (Q26RBTN).
         */
        if (gui_pointer_is_press(raw) && hit != HTNOWHERE && hit != (uint32_t) HTERROR) {
            notify_press(call, hwnd, raw, x, y);
        }
        /*
         * The active window itself is not asked, a child of it is (Q15NCWIN,
         * move; Q11CLICK, click_kid; Q26RBTN, child_r).
         */
        if (gui_pointer_is_press(raw) && hwnd != state->active &&
            !mouse_activate(call, hwnd, hit, raw)) {
            return false;
        }

        user32_send(call, hwnd, WM_SETCURSOR, hwnd, pack((int32_t) hit, raw), NULL);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return false;
    }

    bool second = gui_pointer_is_press(raw) &&
                  gui_double_click(&state->double_click, raw, hwnd, hit, message->time, x, y,
                                   gui_metric(GUI_SM_CXDOUBLECLK), gui_metric(GUI_SM_CYDOUBLECLK));

    state->pointer_window = hwnd;
    give_pointer(message, window, hit, second);

    return true;
}

/* A record of the pointer's that nobody is told of goes, and counts as given. */
static void drop_pointer(const GuiCall *call, uint32_t index)
{
    User32Desktop *state = user32_desktop();

    button_state(state->key_state, gui_input_queue_at(&state->input, index)->message);
    gui_input_queue_remove(&state->input, index);
    user32_pointer_taken(call);
}

/* Whether a press is the second of a double click there, while it is only looked at. */
static bool second_ahead(const MSG *message, uint32_t hwnd, uint32_t hit)
{
    return gui_pointer_is_press(message->message) &&
           gui_double_click_ahead(&user32_desktop()->double_click, message->message, hwnd, hit,
                                  message->time, message->pt.x, message->pt.y,
                                  gui_metric(GUI_SM_CXDOUBLECLK), gui_metric(GUI_SM_CYDOUBLECLK));
}

/* Whether a filter lets through whatever the pointer's records become. */
static bool takes_any_pointer(const GuiFilter *filter)
{
    return filter->hwnd == 0 &&
           ((filter->first == 0 && filter->last == 0) ||
            (filter->first <= WM_NCMOUSEMOVE && filter->last >= WM_MBUTTONDBLCLK));
}

/* Whether input of a kind the filter asks for waits for the caller, wherever it is. */
static bool wanted_waits(const GuiCall *call, const GuiFilter *filter)
{
    const GuiInputQueue *input = &user32_desktop()->input;
    const GuiInputRecord *record;
    uint32_t kinds = gui_filter_input_kinds(filter);

    for (uint32_t index = 0; kinds != 0 && (record = gui_input_queue_at(input, index)) != NULL;
         index++) {
        uint32_t message = 0;
        const GuiWindow *target = target_of(record, &message);

        if (target != NULL && target->owner_tid == call->context.tid &&
            (kinds & gui_queue_input_kind(message)) != 0) {
            return true;
        }
    }

    return false;
}

/*
 * What a filter says to the record @p index places behind the front, claimed
 * as @p claimed. Whether it is the client's message or the frame's, and which
 * window's, only the window under the pointer can say, so it is asked, each
 * time; with the capture held it is the holder's client's. A press that is the
 * second of two is a double click and no press. What it is then is held to the
 * filter (user.mouse_filter). InputLookNothing is a refusal: the record stays.
 */
static input_look_t hold_to_filter(const GuiCall *call, const GuiFilter *filter, uint32_t index,
                                   const MSG *claimed, PointerPlace *place_out)
{
    User32Desktop *state = user32_desktop();
    const GuiInputRecord *record = gui_input_queue_at(&state->input, index);
    GuiInputRecord asked = *record;
    uint32_t capture = state->capture;
    PointerPlace place = {.known = true, .hwnd = claimed->hwnd, .hit = HTCLIENT};
    MSG given = *claimed;

    if (capture != claimed->hwnd) {
        bool told = ask_where(call, claimed, &place.hwnd, &place.hit);

        /* The window may have taken the record itself, or the capture. */
        record = gui_input_queue_at(&state->input, index);
        if (record == NULL || memcmp(record, &asked, sizeof(asked)) != 0 ||
            state->capture != capture) {
            return InputLookAgain;
        }
        if (!told) {
            drop_pointer(call, index);
            return InputLookAgain;
        }
    }

    const GuiWindow *window = user32_window(place.hwnd);

    if (window == NULL) {
        return InputLookAgain;
    }
    give_pointer(&given, window, place.hit, second_ahead(claimed, place.hwnd, place.hit));
    if (!gui_filter_allows(&state->windows, filter, given.hwnd, given.message)) {
        return InputLookNothing;
    }
    *place_out = place;

    return InputLookFound;
}

static MSG claim(const GuiInputRecord *record, uint32_t hwnd, uint32_t message)
{
    MSG claimed = {
        hwnd,         message,
        record->keys, pack(record->x, record->y),
        record->time, {record->x, record->y},
    };

    if (gui_keyboard_is_key_message(message)) {
        claimed.wParam = record->vk;
        claimed.lParam = record->lparam;
    } else if (message == WM_MOUSEWHEEL) {
        claimed.wParam = pack((int32_t) record->keys, record->turn);
    }

    return claimed;
}

/*
 * The oldest of the system's input that the filter lets through, as the
 * message it is claimed as, when it is for one of the caller's own windows;
 * @p index_out receives its place. What the filter refuses stays where it is
 * for a look that asks for it, and what is behind it is looked at
 * (user.mouse_filter): a program that asks for keys alone has them, whatever
 * moves of the pointer came before. Each record of the pointer's on the way is
 * asked for what it is, unless nothing waits of a kind the filter asks for.
 *
 * One let through that is under no window is dropped on the way; one refused is
 * not, since a press in front of it may yet take the capture and make it a
 * window's. One let through that is another thread's waits for that thread,
 * which is woken when nothing is in front of it. Both of these are held to the
 * filter as a client's message (PROVISIONAL).
 *
 * InputLookAgain says that a window asked has changed what waits.
 */
static input_look_t next_for_caller(const GuiCall *call, const GuiFilter *filter,
                                    uint32_t *index_out, MSG *claimed_out, PointerPlace *place_out)
{
    User32Desktop *state = user32_desktop();
    GuiInputQueue *input = &state->input;
    const GuiInputRecord *record;
    bool any_pointer = takes_any_pointer(filter);
    bool asks = !any_pointer && wanted_waits(call, filter);
    uint32_t index = 0;

    *place_out = (PointerPlace) {.known = false};
    while ((record = gui_input_queue_at(input, index)) != NULL) {
        uint32_t message = 0;
        const GuiWindow *target = target_of(record, &message);

        bool own = target != NULL && target->owner_tid == call->context.tid;
        bool undecided = own && !any_pointer && is_placed(message);

        if (target != NULL && !own && index == 0) {
            user32_queue_changed(target->owner_tid);
        }
        if (undecided ? !asks
                      : !gui_filter_allows(&state->windows, filter,
                                           target != NULL ? target->hwnd : 0, message)) {
            index++;
            continue;
        }
        if (target == NULL) {
            /* The pointer over the bare desktop shows the desktop's arrow. */
            if (is_placed(message)) {
                user32_pointer_on_desktop();
            }
            gui_input_queue_remove(input, index);
            continue;
        }
        if (!own) {
            return InputLookNothing;
        }

        *claimed_out = claim(record, target->hwnd, message);
        *index_out = index;

        input_look_t held = undecided ? hold_to_filter(call, filter, index, claimed_out, place_out)
                                      : InputLookFound;

        if (held != InputLookNothing) {
            return held;
        }
        index++;
    }

    return InputLookNothing;
}

/*
 * One record at a time: a thread that takes its record and acts on it, taking
 * the capture say, has done so before the next one is placed (ADR-083).
 */
input_look_t user32_take_input(const GuiCall *call, const GuiFilter *filter, MSG *out)
{
    PointerPlace place;
    uint32_t index;
    input_look_t seen = next_for_caller(call, filter, &index, out, &place);

    if (seen != InputLookFound) {
        return seen;
    }
    gui_input_queue_remove(&user32_desktop()->input, index);
    wake_head_owner();

    return cook_input(call, out, &place) ? InputLookFound : InputLookAgain;
}

static bool look_at_key(const GuiCall *call, MSG *message)
{
    const GuiWindow *window = user32_window(message->hwnd);

    return user32_switch_look(message) && window != NULL && window->owner_tid == call->context.tid;
}

/* The MK_ bits before what a button's message tells of: that counts once it is taken. */
static uint32_t keys_before(uint32_t message, uint32_t keys)
{
    static const uint32_t key_of[] = {MK_LBUTTON, MK_RBUTTON, MK_MBUTTON};

    return gui_pointer_is_button(message) ? keys ^ key_of[(message - WM_LBUTTONDOWN) / 3U] : keys;
}

static bool look_at_pointer(const GuiCall *call, MSG *message, const PointerPlace *place)
{
    const User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(message->hwnd);
    uint32_t hwnd = message->hwnd;
    uint32_t hit = HTCLIENT;

    if (window == NULL || window->owner_tid != call->context.tid ||
        (state->capture != hwnd && !find_place(call, message, place, &hwnd, &hit))) {
        return false;
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return false;
    }

    bool second = second_ahead(message, hwnd, hit);

    message->wParam = keys_before(message->message, message->wParam);
    give_pointer(message, window, hit, second);

    return true;
}

/*
 * PeekMessageA without PM_REMOVE is told of a key as it is (Q100WORD, peek),
 * and of the pointer as on Windows 95 (user.mouse_filter): the window is asked
 * where the pointer is, and nothing more happens until the message is taken. No
 * parent hears of a press, nothing is activated, no cursor is set, and the
 * message's keys, GetKeyState and the next double click do not count it yet.
 * The record stays in the system's queue, its window decided again as it is
 * taken, since what is done meanwhile may move the capture or the focus.
 *
 * What would come to nothing is taken at once, or it would hide what is
 * behind it: a key that switches windows, the pointer over a disabled window.
 */
input_look_t user32_look_at_input(const GuiCall *call, const GuiFilter *filter, MSG *out)
{
    MSG next;
    MSG still;
    PointerPlace place;
    PointerPlace place_still;
    uint32_t index;
    bool key;
    bool found;
    input_look_t seen = next_for_caller(call, filter, &index, &next, &place);

    if (seen != InputLookFound) {
        return seen;
    }

    *out = next;
    if (next.message == WM_MOUSEWHEEL) {
        return InputLookFound;
    }
    key = gui_keyboard_is_key_message(next.message);
    found = key ? look_at_key(call, out) : look_at_pointer(call, out, &place);

    /* The window asked just now may have taken the record itself, or moved things about. */
    if (!key && !place.known &&
        (next_for_caller(call, filter, &index, &still, &place_still) != InputLookFound ||
         memcmp(&next, &still, sizeof(next)) != 0)) {
        return InputLookAgain;
    }
    if (found) {
        return InputLookFound;
    }

    if (key) {
        gui_input_queue_remove(&user32_desktop()->input, index);
        (void) cook_input(call, &next, &place);
    } else {
        drop_pointer(call, index);
    }

    return InputLookAgain;
}

/* A second producer beside the devices' top halves, each push one step against them. */
static void produce(InputEvent *event)
{
    event->timestamp_ticks = scheduler_ticks();
    (void) input_system_push(event);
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
 * the devices' own reports do, and is routed at once: the pointer is where
 * it was sent before the call returns, so a message posted next carries
 * that position (Q29BASE msgpos), while what each record means is still
 * decided at the caller's next GetMessageA, as Windows 95 has it wait in
 * the system's queue.
 * Each button comes first, in the order the flags are listed, where the
 * pointer is before the call moves it (Q112MOVE call); an absolute move then
 * places the pointer at a fraction of the screen, and a relative one takes
 * it as far as the mouse's own counts would (Q112MOVE mv, ADR-630).
 * MOUSEEVENTF_WHEEL turns the wheel by cButtons, 16 bits of it, between the
 * two (PROVISIONAL).
 */
void WINAPI u32_mouse_event(DWORD dwFlags, DWORD dx, DWORD dy, DWORD cButtons, DWORD dwExtraInfo)
{
    GuiCall call;
    InputEvent event;

    (void) dwExtraInfo;
    gui_gateway_enter(&call, GuiOpMouseEvent);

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

    if ((dwFlags & MOUSEEVENTF_WHEEL) != 0) {
        memset(&event, 0, sizeof(event));
        event.type = InputPointerWheel;
        event.u.wheel.turn = (int16_t) cButtons;
        produce(&event);
    }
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
    user32_route_input();

    gui_gateway_leave(&call);
}

/* keybd_event's flags. */
#define KEYEVENTF_EXTENDEDKEY 0x0001U
#define KEYEVENTF_KEYUP 0x0002U

/*
 * What a program says a key did goes into the machine's input ring, as the
 * keyboard's own reports do, and is routed at once, as mouse_event's
 * records are: the thread whose window is to take it is woken then, though
 * the caller goes on to wait for something else, as Q57CON waits for its
 * reader thread while the keys it typed reach its console's window. Which
 * window takes the key is still decided when a thread takes it (ADR-083).
 * The key is the one its virtual key names; the scan code the program gave,
 * extended if it said so, is what the message's lParam carries, as Windows
 * 95's did (Q13KEYS). A virtual key no key on the keyboard gives is dropped.
 */
void WINAPI u32_keybd_event(DWORD bVk, DWORD bScan, DWORD dwFlags, DWORD dwExtraInfo)
{
    GuiCall call;
    InputEvent event;

    (void) dwExtraInfo;
    gui_gateway_enter(&call, GuiOpKeybdEvent);

    uint16_t usage = gui_keyboard_usage(bVk & 0xFFU);

    if (usage != 0) {
        memset(&event, 0, sizeof(event));
        event.type = InputKey;
        event.u.key.usage = usage;
        event.u.key.scan = (uint16_t) (bScan & 0xFFU);
        if ((dwFlags & KEYEVENTF_EXTENDEDKEY) != 0) {
            event.u.key.scan |= 0xE000U;
        }
        event.u.key.pressed = (dwFlags & KEYEVENTF_KEYUP) != 0 ? 0 : 1;
        produce(&event);
        user32_route_input();
    }

    gui_gateway_leave(&call);
}

/*
 * A key as the caller has seen it, from the messages it has retrieved: the
 * top bit while it is down, the low bit its toggle, as a SHORT (Q13KEYS).
 */
LONG WINAPI u32_GetKeyState(LONG nVirtKey)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGetKeyState);

    uint8_t state = user32_desktop()->key_state[(uint32_t) nVirtKey & 0xFFU];
    LONG answer = (LONG) (int8_t) state;

    gui_gateway_leave(&call);

    return answer;
}

void user32_pointer_moved_under(void)
{
    User32Desktop *state = user32_desktop();
    const GuiPointer *pointer = &state->pointer;

    /*
     * Before the pointer has been heard from there is no pointer to move;
     * over the bare desktop there is no window to move it over, even with
     * one holding the capture (Q33COMBO, f4_d1: the list dropped by a key
     * takes the capture with the pointer away from every window, and is told
     * no move; btn_click: over the box, the list that took it is told one).
     */
    if (!pointer->seen || gui_window_from_point(&state->windows, pointer->x, pointer->y) == NULL) {
        return;
    }

    GuiInputRecord record = {
        WM_MOUSEMOVE,
        pointer->x,
        pointer->y,
        pointer->keys | modifier_keys(),
        scheduler_ticks() * MILLISECONDS_PER_TICK,
        0,
        0,
        0,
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

/*
 * Every pointer message goes to the window until the capture is let go.
 * A window that held it is told it went, naming the one that took it; the
 * answer is the window that held it.
 */
uint32_t user32_set_capture(const GuiCall *call, uint32_t hwnd)
{
    User32Desktop *state = user32_desktop();
    uint32_t previous = user32_window(state->capture) != NULL ? state->capture : 0;

    state->capture = hwnd;
    if (previous != 0 && previous != hwnd) {
        user32_send(call, previous, WM_CAPTURECHANGED, 0, hwnd, NULL);
    }

    return previous;
}

/* Only the caller's own windows can take it (PROVISIONAL: nothing measured asks for another's). */
DWORD WINAPI u32_SetCapture(DWORD hWnd)
{
    GuiCall call;
    DWORD previous = 0;

    gui_gateway_enter(&call, GuiOpCapture);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid) {
        previous = user32_set_capture(&call, hWnd);
    }

    gui_gateway_leave(&call);

    return previous;
}

uint32_t user32_system_modal_serve(uint32_t hwnd)
{
    GuiCall call;
    User32Desktop *state;
    uint32_t previous;

    gui_gateway_enter(&call, GuiOpSystemModal);
    state = user32_desktop();
    previous = system_modal(state) != NULL ? state->system_modal : 0;
    if (hwnd != SYSTEM_MODAL_ASK) {
        const GuiWindow *window = user32_window(hwnd);

        if (hwnd == 0 || (window != NULL && window->owner_pid == call.context.pid)) {
            state->system_modal = hwnd;
            if (hwnd != 0 && state->capture != 0 &&
                !within(user32_window(state->capture), window)) {
                user32_release_capture(&call);
            }
        } else {
            previous = 0;
        }
    }
    gui_gateway_leave(&call);

    return previous;
}

BOOL WINAPI u32_ReleaseCapture(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCapture);
    user32_release_capture(&call);
    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * The pointer put where the program says, as an absolute move mouse_event
 * would make, and routed at once, so that GetCursorPos reads it back as soon
 * as the call returns (Q31DLGX, cursor).
 */
void user32_set_pointer(int32_t X, int32_t Y)
{
    InputEvent event;
    LONG width = gui_screen_width();
    LONG height = gui_screen_height();
    LONG x = X < 0 ? 0 : (X >= width ? width - 1 : X);
    LONG y = Y < 0 ? 0 : (Y >= height ? height - 1 : Y);

    memset(&event, 0, sizeof(event));
    event.type = InputPointerAbsolute;
    event.u.absolute.x = (uint16_t) (((uint32_t) x * 65536U + 32768U) / (uint32_t) width);
    event.u.absolute.y = (uint16_t) (((uint32_t) y * 65536U + 32768U) / (uint32_t) height);
    produce(&event);
    user32_route_input();
}

BOOL WINAPI u32_SetCursorPos(LONG X, LONG Y)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMouseEvent);
    user32_set_pointer(X, Y);
    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * The pointer kept inside a rectangle of the screen, and moved into it at
 * once; NULL lets it go anywhere again. A rectangle that is not readable
 * answers FALSE (PROVISIONAL: Q100USR).
 */
BOOL WINAPI u32_ClipCursor(const RECT *lpRect)
{
    GuiCall call;
    RECT asked;
    BOOL done = TRUE;

    gui_gateway_enter(&call, GuiOpMouseEvent);

    User32Desktop *state = user32_desktop();

    if (lpRect == NULL) {
        state->cursor_clipped = false;
    } else if (!process_copy_in(&asked, lpRect, sizeof(asked))) {
        done = FALSE;
    } else {
        RECT screen = gui_screen_rect();

        state->cursor_clip = gui_rect_intersect(asked, screen);
        if (state->cursor_clip.right <= state->cursor_clip.left ||
            state->cursor_clip.bottom <= state->cursor_clip.top) {
            state->cursor_clip = gui_screen_rect();
        }
        state->cursor_clipped = true;
        keep_inside_clip(state);
        user32_move_cursor();
    }

    gui_gateway_leave(&call);

    return done;
}

/* Where the pointer is now, in screen coordinates, as the devices last moved it. */
BOOL WINAPI u32_GetCursorPos(POINT *lpPoint)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    POINT point = {user32_desktop()->pointer.x, user32_desktop()->pointer.y};
    BOOL answered = process_copy_out(lpPoint, &point, sizeof(point)) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    if (!answered) {
        thread_set_last_error(ERROR_NOACCESS);
    }

    return answered;
}
