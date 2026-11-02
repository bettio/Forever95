/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_caret.h"

static bool answers(const GuiCaret *caret, uint32_t hwnd)
{
    return caret->owner != 0 && (hwnd == 0 || hwnd == caret->owner);
}

void gui_caret_create(GuiCaret *caret, uint32_t owner, int32_t width, int32_t height,
                      gui_caret_kind_t kind, uint32_t now)
{
    caret->owner = owner;
    caret->width = width;
    caret->height = height;
    caret->kind = kind;
    caret->hidden = 1;
    caret->lit = true;
    caret->changed_at = now;
}

bool gui_caret_destroy(GuiCaret *caret)
{
    if (caret->owner == 0) {
        return false;
    }

    caret->owner = 0;
    caret->hidden = 0;
    caret->lit = false;

    return true;
}

/* A caret shown or moved comes up lit, so it is seen at once wherever the blink was. */
bool gui_caret_show(GuiCaret *caret, uint32_t hwnd, uint32_t now)
{
    if (!answers(caret, hwnd)) {
        return false;
    }

    if (caret->hidden != 0) {
        caret->hidden--;
    }
    caret->lit = true;
    caret->changed_at = now;

    return true;
}

bool gui_caret_hide(GuiCaret *caret, uint32_t hwnd)
{
    if (!answers(caret, hwnd)) {
        return false;
    }

    caret->hidden++;

    return true;
}

/*
 * With no caret the position is left as it is: GetCaretPos still answers
 * where the last caret was (Q30DRAW, none_set and destroyed).
 */
bool gui_caret_set_position(GuiCaret *caret, int32_t x, int32_t y, uint32_t now)
{
    if (caret->owner == 0) {
        return false;
    }

    caret->position.x = x;
    caret->position.y = y;
    caret->lit = true;
    caret->changed_at = now;

    return true;
}

bool gui_caret_drawn(const GuiCaret *caret)
{
    return caret->owner != 0 && caret->hidden == 0 && caret->lit;
}

bool gui_caret_blink(GuiCaret *caret, uint32_t now, uint32_t period)
{
    if (caret->owner == 0 || caret->hidden != 0 || now - caret->changed_at < period) {
        return false;
    }

    caret->lit = !caret->lit;
    caret->changed_at = now;

    return true;
}
