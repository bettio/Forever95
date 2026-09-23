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

void gui_pointer_init(GuiPointer *pointer, RECT screen)
{
    pointer->x = screen.left + (screen.right - screen.left) / 2;
    pointer->y = screen.top + (screen.bottom - screen.top) / 2;
    pointer->keys = 0;
    pointer->seen = false;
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
        int32_t x = clamp(pointer->x + event->u.move.dx, screen.left, screen.right - 1);
        int32_t y = clamp(pointer->y + event->u.move.dy, screen.top, screen.bottom - 1);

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

        pointer->seen = true;
        if (x == pointer->x && y == pointer->y) {
            return GuiPointerNothing;
        }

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
        if (!changed || key != MK_LBUTTON) {
            return GuiPointerNothing;
        }

        return event->u.button.pressed ? GuiPointerPressed : GuiPointerReleased;
    }

    default:
        return GuiPointerNothing;
    }
}

uint32_t gui_pointer_message(gui_pointer_change_t change)
{
    switch (change) {
    case GuiPointerMoved:
        return WM_MOUSEMOVE;
    case GuiPointerPressed:
        return WM_LBUTTONDOWN;
    case GuiPointerReleased:
        return WM_LBUTTONUP;
    default:
        return 0;
    }
}
