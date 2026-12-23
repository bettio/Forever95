/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_input.h"

static int32_t clamp(int32_t value, int32_t low, int32_t high)
{
    if (value < low) {
        return low;
    }

    return value > high ? high : value;
}

/*
 * How far @p counts take the pointer along one axis, worked in 16 bits, as on
 * Windows 95: counts past them lose their high bits, and so does a distance
 * doubled past them (Q112MOVE big).
 */
static int16_t accelerated(const GuiPointerSpeed *speed, int32_t counts)
{
    uint16_t distance = (uint16_t) counts;
    uint16_t size = (distance & 0x8000U) != 0 ? (uint16_t) (0U - distance) : distance;

    if (speed->speed == 0 || size <= speed->thresholds[0]) {
        return (int16_t) distance;
    }

    distance = (uint16_t) (distance << 1);
    if (speed->speed == 2 && size > speed->thresholds[1]) {
        distance = (uint16_t) (distance << 1);
    }

    return (int16_t) distance;
}

void gui_pointer_init(GuiPointer *pointer, RECT screen)
{
    pointer->x = screen.left + (screen.right - screen.left) / 2;
    pointer->y = screen.top + (screen.bottom - screen.top) / 2;
    pointer->keys = 0;
    pointer->button = 0;
    pointer->seen = false;
    pointer->speed.thresholds[0] = GUI_POINTER_THRESHOLD;
    pointer->speed.thresholds[1] = 0;
    pointer->speed.speed = GUI_POINTER_SPEED;
}

static uint32_t key_of(uint8_t button)
{
    switch (button) {
    case InputButtonLeft:
        return MK_LBUTTON;
    case InputButtonRight:
        return MK_RBUTTON;
    case InputButtonMiddle:
        return MK_MBUTTON;
    default:
        return 0;
    }
}

gui_pointer_change_t gui_pointer_apply(GuiPointer *pointer, const InputEvent *event, RECT screen)
{
    switch (event->type) {
    case InputPointerMove: {
        int16_t right = (int16_t) (pointer->x + accelerated(&pointer->speed, event->u.move.dx));
        int16_t down = (int16_t) (pointer->y + accelerated(&pointer->speed, event->u.move.dy));
        int32_t x = clamp(right, screen.left, screen.right - 1);
        int32_t y = clamp(down, screen.top, screen.bottom - 1);

        pointer->seen = true;
        if (x == pointer->x && y == pointer->y) {
            return GuiPointerNothing;
        }

        pointer->x = x;
        pointer->y = y;
        return GuiPointerMoved;
    }

    case InputPointerAbsolute: {
        int32_t width = screen.right - screen.left;
        int32_t height = screen.bottom - screen.top;
        int32_t x =
            screen.left + (int32_t) (((uint32_t) event->u.absolute.x * (uint32_t) width) >> 16);
        int32_t y =
            screen.top + (int32_t) (((uint32_t) event->u.absolute.y * (uint32_t) height) >> 16);

        /* Placed where it already is, it still moves (Q11CLICK, click_a). */
        pointer->seen = true;
        pointer->x = x;
        pointer->y = y;
        return GuiPointerMoved;
    }

    case InputPointerButton: {
        uint32_t key = key_of(event->u.button.button);
        uint32_t keys = event->u.button.pressed ? pointer->keys | key : pointer->keys & ~key;
        bool changed = keys != pointer->keys;

        pointer->seen = true;
        pointer->keys = keys;
        if (!changed) {
            return GuiPointerNothing;
        }

        pointer->button = key;

        return event->u.button.pressed ? GuiPointerPressed : GuiPointerReleased;
    }

    /* The cursor waits for a move or a button: no window has been asked for its shape yet. */
    case InputPointerWheel:
        return event->u.wheel.turn != 0 ? GuiPointerTurned : GuiPointerNothing;

    default:
        return GuiPointerNothing;
    }
}

void gui_input_queue_init(GuiInputQueue *queue)
{
    queue->head = 0;
    queue->count = 0;
    queue->dropped = 0;
}

static bool is_key_press(uint32_t message)
{
    return message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
}

bool gui_input_queue_push(GuiInputQueue *queue, const GuiInputRecord *record)
{
    if (queue->count != 0) {
        GuiInputRecord *tail =
            &queue->records[(queue->head + queue->count - 1) % GUI_INPUT_QUEUE_CAPACITY];

        if (record->message == WM_MOUSEMOVE && tail->message == WM_MOUSEMOVE) {
            *tail = *record;
            return true;
        }
        if (record->message == WM_MOUSEWHEEL && tail->message == WM_MOUSEWHEEL) {
            int16_t turn = (int16_t) (tail->turn + record->turn);

            *tail = *record;
            tail->turn = turn;
            return true;
        }
        if (is_key_press(record->message) && tail->message == record->message &&
            tail->vk == record->vk && (tail->lparam & 0xFFFFU) != 0xFFFFU) {
            tail->lparam++;
            return true;
        }
    }

    if (queue->count == GUI_INPUT_QUEUE_CAPACITY) {
        queue->dropped++;
        return false;
    }

    queue->records[(queue->head + queue->count) % GUI_INPUT_QUEUE_CAPACITY] = *record;
    queue->count++;

    return true;
}

const GuiInputRecord *gui_input_queue_peek(const GuiInputQueue *queue)
{
    return queue->count != 0 ? &queue->records[queue->head] : NULL;
}

const GuiInputRecord *gui_input_queue_at(const GuiInputQueue *queue, uint32_t index)
{
    if (index >= queue->count) {
        return NULL;
    }

    return &queue->records[(queue->head + index) % GUI_INPUT_QUEUE_CAPACITY];
}

void gui_input_queue_remove(GuiInputQueue *queue, uint32_t index)
{
    if (index >= queue->count) {
        return;
    }

    for (uint32_t later = index + 1; later < queue->count; later++) {
        queue->records[(queue->head + later - 1) % GUI_INPUT_QUEUE_CAPACITY] =
            queue->records[(queue->head + later) % GUI_INPUT_QUEUE_CAPACITY];
    }
    queue->count--;
}

int32_t gui_wheel_notches(int32_t *left, int32_t turn)
{
    int32_t sum = *left - turn;

    *left = sum % INPUT_WHEEL_NOTCH;

    return sum / INPUT_WHEEL_NOTCH;
}

int32_t gui_wheel_steps(uint32_t lines, int32_t page, int32_t notches)
{
    uint32_t most = page > 2 ? (uint32_t) page - 1U : 1U;

    return (int32_t) (lines < most ? lines : most) * notches;
}

static uint32_t double_click_ms = GUI_DOUBLE_CLICK_MS;

uint32_t gui_double_click_time(void)
{
    return double_click_ms;
}

void gui_set_double_click_time(uint32_t milliseconds)
{
    double_click_ms = milliseconds;
}

bool gui_double_click_ahead(const GuiDoubleClick *last, uint32_t message, uint32_t hwnd,
                            uint32_t hit, uint32_t time, int32_t x, int32_t y, int32_t width,
                            int32_t height)
{
    return last->hwnd != 0 && last->message == message && last->hwnd == hwnd && last->hit == hit &&
           time - last->time < double_click_ms && x >= last->x - width / 2 &&
           x < last->x + width / 2 && y >= last->y - height / 2 && y < last->y + height / 2;
}

bool gui_double_click(GuiDoubleClick *last, uint32_t message, uint32_t hwnd, uint32_t hit,
                      uint32_t time, int32_t x, int32_t y, int32_t width, int32_t height)
{
    bool second = gui_double_click_ahead(last, message, hwnd, hit, time, x, y, width, height);

    if (second) {
        last->hwnd = 0;
    } else {
        last->hwnd = hwnd;
        last->message = message;
        last->hit = hit;
        last->time = time;
        last->x = x;
        last->y = y;
    }

    return second;
}

/* Each button's messages are a run of three, the press first. */
static uint32_t press_of(uint32_t button)
{
    switch (button) {
    case MK_LBUTTON:
        return WM_LBUTTONDOWN;
    case MK_RBUTTON:
        return WM_RBUTTONDOWN;
    case MK_MBUTTON:
        return WM_MBUTTONDOWN;
    default:
        return 0;
    }
}

uint32_t gui_pointer_message(gui_pointer_change_t change, uint32_t button)
{
    uint32_t press = press_of(button);

    switch (change) {
    case GuiPointerMoved:
        return WM_MOUSEMOVE;
    case GuiPointerPressed:
        return press;
    case GuiPointerReleased:
        return press != 0 ? press + 1U : 0;
    case GuiPointerTurned:
        return WM_MOUSEWHEEL;
    default:
        return 0;
    }
}

bool gui_pointer_is_press(uint32_t message)
{
    return message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN;
}

bool gui_pointer_is_button(uint32_t message)
{
    return message >= WM_LBUTTONDOWN && message <= WM_MBUTTONDBLCLK;
}
