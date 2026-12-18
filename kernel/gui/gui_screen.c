/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_screen.h"

static int32_t screen_width = GUI_SCREEN_BOOT_WIDTH;
static int32_t screen_height = GUI_SCREEN_BOOT_HEIGHT;

void gui_screen_set(int32_t width, int32_t height)
{
    if (width > 0 && height > 0) {
        screen_width = width;
        screen_height = height;
    }
}

int32_t gui_screen_width(void)
{
    return screen_width;
}

int32_t gui_screen_height(void)
{
    return screen_height;
}

RECT gui_screen_rect(void)
{
    RECT screen = {0, 0, screen_width, screen_height};

    return screen;
}
