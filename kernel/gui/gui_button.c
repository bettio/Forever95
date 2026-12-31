/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_button.h"

/* SM_CXEDGE and SM_CYEDGE, SM_CXBORDER and SM_CYBORDER. */
#define EDGE 2
#define BORDER 1

/* Where a group box's label's box starts, a border less than a System character in. */
#define GROUP_INSET 7
/* How much wider and higher than the label that box is. */
#define GROUP_ROOM_ACROSS (2 * EDGE)
#define GROUP_ROOM_DOWN EDGE

typedef enum
{
    GuiDirectionAcross,
    GuiDirectionDown
} gui_direction_t;

typedef enum
{
    GuiAlignStart,
    GuiAlignCentre,
    GuiAlignEnd
} gui_align_t;

static gui_align_t gui_button_alignment(const GuiButton *button, gui_direction_t direction)
{
    uint32_t start_bit = GUI_BS_TOP;
    uint32_t end_bit = GUI_BS_BOTTOM;
    gui_align_t unstyled = GuiAlignCentre;

    if (direction == GuiDirectionAcross) {
        start_bit = GUI_BS_LEFT;
        end_bit = GUI_BS_RIGHT;
        if (button->kind != GuiButtonPush) {
            unstyled = GuiAlignStart;
        }
    }

    bool at_start = (button->style & start_bit) != 0U;
    bool at_end = (button->style & end_bit) != 0U;

    /* Both bits together are the style for centred, not a contradiction. */
    if (at_start && at_end) {
        return GuiAlignCentre;
    }
    if (at_start) {
        return GuiAlignStart;
    }
    if (at_end) {
        return GuiAlignEnd;
    }

    return unstyled;
}

static int32_t gui_aligned_start(gui_align_t align, int32_t low, int32_t high, int32_t length,
                                 int32_t gap)
{
    int32_t start = 0;

    switch (align) {
    case GuiAlignStart:
        start = low + gap;
        break;
    case GuiAlignEnd:
        start = high - gap - length;
        break;
    case GuiAlignCentre:
        /* The sum is halved as a whole, so that content longer than the room rounds right too. */
        start = (low + high - length) / 2;
        break;
    }

    return start;
}

static RECT gui_rect_sized(int32_t left, int32_t top, int32_t width, int32_t height)
{
    RECT rect = {left, top, left + width, top + height};

    return rect;
}

static RECT gui_rect_inset(RECT rect, int32_t across, int32_t down)
{
    RECT inner = {rect.left + across, rect.top + down, rect.right - across, rect.bottom - down};

    return inner;
}

RECT gui_button_mark(const GuiButton *button)
{
    RECT client = button->client;
    gui_align_t down = gui_button_alignment(button, GuiDirectionDown);
    int32_t top =
        gui_aligned_start(GuiAlignCentre, client.top, client.bottom, GUI_BUTTON_MARK_SIZE, 0);

    if (down != GuiAlignCentre) {
        int32_t line_height = button->zero_height + button->zero_height / 4;
        int32_t line_top = gui_aligned_start(down, client.top, client.bottom, line_height, 0);

        /* The spare height is halved by itself, so that the mark keeps the same distance from
           the line's top wherever the line lies, even above the client. */
        top = line_top + (line_height - GUI_BUTTON_MARK_SIZE) / 2;
    }

    bool text_at_left = (button->style & GUI_BS_LEFTTEXT) != 0U;
    int32_t left = text_at_left ? client.right - GUI_BUTTON_MARK_SIZE : client.left;

    return gui_rect_sized(left, top, GUI_BUTTON_MARK_SIZE, GUI_BUTTON_MARK_SIZE);
}

RECT gui_button_box(const GuiButton *button)
{
    RECT beside_mark = button->client;
    int32_t mark_room = GUI_BUTTON_MARK_SIZE + (button->before_95 ? 0 : button->zero_width / 2);

    if ((button->style & GUI_BS_LEFTTEXT) != 0U) {
        beside_mark.right -= mark_room;
    } else {
        beside_mark.left += mark_room;
    }

    /* Only a button with a mark has a side for its text, so the others start from the client. */
    if (button->kind == GuiButtonMarked) {
        return beside_mark;
    }
    if (button->kind == GuiButtonPush) {
        int32_t border = button->is_default ? EDGE + BORDER : EDGE;

        return gui_rect_inset(button->client, border, border);
    }

    return button->client;
}

RECT gui_button_lines_box(const GuiButton *button)
{
    return gui_rect_inset(gui_button_box(button), EDGE, BORDER);
}

RECT gui_button_place(const GuiButton *button, int32_t width, int32_t height)
{
    gui_align_t across = gui_button_alignment(button, GuiDirectionAcross);
    gui_align_t down = gui_button_alignment(button, GuiDirectionDown);
    RECT box = gui_button_box(button);

    if (button->kind == GuiButtonGroup) {
        /* The label sits on the frame's top line, so it gets a box just large enough for it. */
        int32_t label_width = width + GROUP_ROOM_ACROSS;
        int32_t label_left =
            gui_aligned_start(across, box.left, box.right, label_width, GROUP_INSET);

        box =
            gui_rect_sized(label_left, box.top, label_width, button->zero_height + GROUP_ROOM_DOWN);
    }

    int32_t left = gui_aligned_start(across, box.left, box.right, width, EDGE);
    int32_t top = gui_aligned_start(down, box.top, box.bottom, height, BORDER);

    return gui_rect_sized(left, top, width, height);
}

RECT gui_button_focus(const GuiButton *button, RECT place)
{
    if (button->kind == GuiButtonPush) {
        return gui_rect_inset(gui_button_box(button), BORDER, BORDER);
    }

    return gui_rect_intersect(gui_rect_inset(place, -BORDER, -BORDER), button->client);
}
