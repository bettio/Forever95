/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_menu_cascade.h"

static RECT sized(int32_t left, int32_t top, int32_t width, int32_t height)
{
    RECT rect = {left, top, left + width, top + height};

    return rect;
}

RECT gui_menu_cascade_place(RECT parent, RECT item, int32_t width, int32_t height, RECT screen,
                            bool *leftward)
{
    int32_t left = parent.right - GUI_MENU_CASCADE_OVERLAP;
    int32_t top = item.top - GUI_MENU_CASCADE_RISE;

    if (*leftward || left + width > screen.right) {
        left = parent.left + GUI_MENU_CASCADE_LEFT_OVERLAP - width;
        *leftward = true;
    }
    if (top + height > screen.bottom) {
        top = item.bottom + GUI_MENU_CASCADE_RISE - height;
    }

    return sized(left, top, width, height);
}

RECT gui_menu_cascade_track(RECT rect, const RECT *exclude, bool vertical, RECT screen)
{
    int32_t width = rect.right - rect.left;
    int32_t height = rect.bottom - rect.top;
    int32_t left = rect.left;
    int32_t top = rect.top;

    if (exclude != NULL && vertical && top + height > screen.bottom) {
        top = exclude->top - height;
    } else if (exclude != NULL && !vertical && left + width > screen.right) {
        left = exclude->left - width;
    }
    left = left + width > screen.right ? screen.right - width : left;
    top = top + height > screen.bottom ? screen.bottom - height : top;
    left = left < screen.left ? screen.left : left;
    top = top < screen.top ? screen.top : top;

    return sized(left, top, width, height);
}

RECT gui_menu_cascade_drop(RECT item, int32_t width, int32_t height, RECT screen)
{
    int32_t left = item.left;
    int32_t top = item.bottom;

    if (top + height > screen.bottom) {
        top = item.top - height;
    }
    if (top < screen.top) {
        top = screen.top;
    }
    if (left + width > screen.right) {
        left = screen.right - width;
    }
    if (left < screen.left) {
        left = screen.left;
    }

    return sized(left, top, width, height);
}
