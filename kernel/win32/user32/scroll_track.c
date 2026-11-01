/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_scrollbar.h"
#include "scheduler.h"
#include "user32_internal.h"

/*
 * A press on a window's scroll bar, as Windows 95 tracks one (Q23SCROL): a
 * modal loop inside DefWindowProcA's SC_VSCROLL or SC_HSCROLL that holds
 * the capture and takes the pointer's records itself, so no WM_NCLBUTTONUP
 * follows it. An arrow or a page sends its code at once, again about 440 ms
 * later while the button is held and the pointer still on it, then every
 * 55 ms; a thumb sends SB_THUMBTRACK as it moves, SB_THUMBPOSITION at the
 * release. Each ends with WM_CAPTURECHANGED and SB_ENDSCROLL. While it
 * waits, the program's own timers are sent to their windows, as Windows
 * 95's loop sent them.
 */

/* Windows 95's repeat: 440 ms, then its 55 ms GetTickCount step, in 10 ms ticks rounded up. */
#define FIRST_REPEAT_TICKS 44U
#define NEXT_REPEAT_TICKS 6U

typedef struct ScrollPress
{
    const GuiCall *call;
    uint32_t hwnd;
    uint32_t bar;
    uint32_t message;
    gui_scroll_part_t part;
    /* The bar on the screen, and how long it is along its arrows. */
    RECT rect;
    int32_t length;
    /* Where the thumb was and where the pointer pressed it, along the bar. */
    int32_t thumb_start;
    int32_t pressed_at;
    int32_t thumb_value;
} ScrollPress;

static bool vertical(const ScrollPress *press)
{
    return press->bar == SB_VERT;
}

static int32_t along(const ScrollPress *press, POINT point)
{
    return vertical(press) ? point.y - press->rect.top : point.x - press->rect.left;
}

static POINT pointer_now(void)
{
    const GuiPointer *pointer = &user32_desktop()->pointer;
    POINT point = {pointer->x, pointer->y};

    return point;
}

static uint32_t pack(uint32_t low, int32_t high)
{
    return (low & 0xFFFFU) | ((uint32_t) high << 16);
}

static void tell(const ScrollPress *press, uint32_t code, int32_t pos)
{
    user32_send(press->call, press->hwnd, press->message, pack(code, pos), 0, NULL);
}

/* The window's bar as it is now, or NULL once the window has gone. */
static GuiWindow *window_of(const ScrollPress *press)
{
    return user32_window(press->hwnd);
}

static GuiScrollLayout layout_now(const ScrollPress *press)
{
    GuiWindow *window = window_of(press);

    if (window == NULL) {
        return (GuiScrollLayout) {0, 0, false, 0, 0};
    }

    return gui_scrollbar_layout(&window->scroll[press->bar], press->length);
}

/* The part the pointer is over now, with the thumb where it is now. */
static gui_scroll_part_t part_under_pointer(const ScrollPress *press)
{
    POINT point = pointer_now();
    GuiScrollLayout layout = layout_now(press);
    bool across = vertical(press) ? point.x >= press->rect.left && point.x < press->rect.right
                                  : point.y >= press->rect.top && point.y < press->rect.bottom;

    return across ? gui_scrollbar_part(&layout, along(press, point)) : GuiScrollPartNone;
}

static void show_held(const ScrollPress *press, gui_scroll_part_t held, int32_t thumb_top)
{
    GuiWindow *window = window_of(press);

    if (window == NULL) {
        return;
    }
    if (window->scroll_held == held && window->scroll_held_bar == press->bar &&
        (held != GuiScrollPartThumb || window->scroll_thumb_top == thumb_top)) {
        return;
    }

    window->scroll_held = held;
    window->scroll_held_bar = press->bar;
    window->scroll_thumb_top = thumb_top;
    user32_paint_scroll_bar(press->hwnd, press->bar);
}

/* Send the program the timers that came due while the loop waited. */
static void send_due_timers(const ScrollPress *press)
{
    MSG timer;

    /* A timer with no window has nowhere to be sent; it is dropped (PROVISIONAL). */
    while (user32_take_due_timer(press->call, &timer)) {
        if (timer.hwnd != 0) {
            user32_send(press->call, timer.hwnd, WM_TIMER, timer.wParam, timer.lParam, NULL);
        }
    }
}

/*
 * The next pointer record, or the deadline: true with a record, false at
 * the deadline or when the window has gone (then @p gone_out says which).
 */
static bool next_record(const ScrollPress *press, bool timed, uint32_t deadline,
                        GuiInputRecord *record, bool *escape, bool *gone_out)
{
    *gone_out = false;
    for (;;) {
        send_due_timers(press);
        if (window_of(press) == NULL) {
            *gone_out = true;
            return false;
        }
        if (user32_take_tracked_input(record, escape)) {
            return true;
        }
        if (timed && (int32_t) (deadline - scheduler_ticks()) <= 0) {
            return false;
        }
        if (timed) {
            user32_wait_for_input_until(press->call, deadline);
        } else {
            user32_wait_for_input(press->call);
        }
    }
}

/* An arrow or a page: its code now, then again while it is held down. */
static void track_repeat(ScrollPress *press)
{
    uint32_t code = gui_scrollbar_part_code(press->part);
    uint32_t deadline = scheduler_ticks() + FIRST_REPEAT_TICKS;
    GuiInputRecord record;
    bool escape;
    bool gone;

    show_held(press, press->part, 0);
    tell(press, code, 0);

    for (;;) {
        if (next_record(press, true, deadline, &record, &escape, &gone)) {
            if (escape || record.message == WM_LBUTTONUP) {
                return;
            }
        } else if (gone) {
            return;
        } else {
            deadline = scheduler_ticks() + NEXT_REPEAT_TICKS;
            if (part_under_pointer(press) == press->part) {
                tell(press, code, 0);
            }
        }
        show_held(press, part_under_pointer(press) == press->part ? press->part : GuiScrollPartNone,
                  0);
    }
}

/*
 * Where the thumb is drawn for the pointer now: moved as far as the pointer
 * moved, within the track, or back where it started once the pointer strays
 * too far from the bar (Q23SCROL, thumb_drag).
 */
static int32_t dragged_top(const ScrollPress *press, const GuiScrollLayout *layout)
{
    POINT point = pointer_now();

    if (!gui_scrollbar_in_reach(press->rect, vertical(press), point.x, point.y)) {
        return press->thumb_start;
    }

    int32_t top = press->thumb_start + along(press, point) - press->pressed_at;
    int32_t last = press->length - layout->arrow - layout->thumb_size;

    if (top > last) {
        top = last;
    }
    if (top < layout->arrow) {
        top = layout->arrow;
    }

    return top;
}

static void track_thumb(ScrollPress *press)
{
    GuiInputRecord record;
    bool escape;
    bool gone;

    show_held(press, GuiScrollPartThumb, press->thumb_start);
    user32_scroll_track_pos(press->thumb_value);
    tell(press, GUI_SB_THUMBTRACK, press->thumb_value);
    /* Windows 95 takes the capture again here, and tells the window it changed to itself. */
    user32_send(press->call, press->hwnd, WM_CAPTURECHANGED, 0, press->hwnd, NULL);

    while (next_record(press, false, 0, &record, &escape, &gone)) {
        if (escape || record.message == WM_LBUTTONUP) {
            break;
        }

        GuiWindow *window = window_of(press);

        if (window == NULL) {
            return;
        }

        GuiScrollLayout layout = layout_now(press);
        int32_t top = dragged_top(press, &layout);
        int32_t value = gui_scrollbar_thumb_value(&window->scroll[press->bar], press->length, top);

        /* The window hears of the move before the thumb is drawn there (Q23SCROL, held_thumb). */
        if (value != press->thumb_value) {
            press->thumb_value = value;
            user32_scroll_track_pos(value);
            tell(press, GUI_SB_THUMBTRACK, value);
        }
        show_held(press, GuiScrollPartThumb, top);
    }
}

/* The press is over: the capture goes, then the window hears the last of it. */
static void finish(ScrollPress *press)
{
    GuiWindow *window = window_of(press);

    if (window != NULL) {
        window->scroll_held = GuiScrollPartNone;
        user32_paint_scroll_bar(press->hwnd, press->bar);
    }
    user32_release_capture(press->call);
    if (window_of(press) != NULL && press->part == GuiScrollPartThumb) {
        tell(press, GUI_SB_THUMBPOSITION, press->thumb_value);
    }
    if (window_of(press) != NULL) {
        tell(press, GUI_SB_ENDSCROLL, 0);
    }

    window = window_of(press);
    if (window != NULL) {
        gui_scrollbar_end_tracking(&window->scroll[press->bar]);
    }
    user32_scroll_tracking(press->hwnd, press->bar, false);
}

/* A disabled arrow, or a bar with both disabled, is pressed for nothing (Q23SCROL). */
static bool pressable(const GuiScrollBar *bar, gui_scroll_part_t part)
{
    switch (part) {
    case GuiScrollPartNone:
        return false;
    case GuiScrollPartLineUp:
        return (bar->disabled & GUI_ESB_DISABLE_LTUP) == 0;
    case GuiScrollPartLineDown:
        return (bar->disabled & GUI_ESB_DISABLE_RTDN) == 0;
    default:
        return bar->disabled != GUI_ESB_DISABLE_BOTH;
    }
}

bool user32_scroll_track(const GuiCall *call, uint32_t hwnd, uint32_t command, POINT start)
{
    ScrollPress press = {call,         hwnd, SB_VERT, WM_VSCROLL, GuiScrollPartNone,
                         {0, 0, 0, 0}, 0,    0,       0,          0};
    GuiWindow *window = user32_window(hwnd);

    if ((command & SC_COMMAND_MASK) == SC_HSCROLL) {
        press.bar = SB_HORZ;
        press.message = WM_HSCROLL;
    }
    if (!gui_op_may_block(call->op) || window == NULL ||
        !gui_window_scroll_rect(window, press.bar, &press.rect)) {
        return false;
    }

    press.length =
        vertical(&press) ? press.rect.bottom - press.rect.top : press.rect.right - press.rect.left;

    GuiScrollLayout layout = gui_scrollbar_layout(&window->scroll[press.bar], press.length);

    press.pressed_at = along(&press, start);
    press.part = gui_scrollbar_part(&layout, press.pressed_at);
    if (!pressable(&window->scroll[press.bar], press.part)) {
        return true;
    }

    press.thumb_start = layout.thumb_top;
    press.thumb_value =
        gui_scrollbar_thumb_value(&window->scroll[press.bar], press.length, layout.thumb_top);

    user32_desktop()->capture = hwnd;
    user32_scroll_tracking(hwnd, press.bar, true);
    if (press.part == GuiScrollPartThumb) {
        track_thumb(&press);
    } else {
        track_repeat(&press);
    }
    finish(&press);

    return true;
}
