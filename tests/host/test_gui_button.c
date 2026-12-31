/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gui_button.h"

/* MS Sans Serif 8's, in which Windows 95's dialogs are written. */
#define ZERO_WIDTH 6
#define FONT_HEIGHT 13

static GuiButton button_of(gui_button_kind_t kind, uint32_t style, int32_t width, int32_t height)
{
    return (GuiButton) {
        .kind = kind,
        .style = style,
        .client = {0, 0, width, height},
        .zero_width = ZERO_WIDTH,
        .zero_height = FONT_HEIGHT,
    };
}

static void expect_rect(const char *name, RECT rect, int32_t left, int32_t top, int32_t right,
                        int32_t bottom)
{
    host_expect(name, rect.left == left && rect.top == top && rect.right == right &&
                          rect.bottom == bottom);
}

/* A line of 30 by 13 in a push button of 75 by 23, and a pixel more down for its text's sake. */
static void test_push(void)
{
    GuiButton button = button_of(GuiButtonPush, 0, 75, 23);

    expect_rect("a push button's text is cut to inside its edges", gui_button_box(&button), 2, 2,
                73, 21);
    expect_rect("and lies in the middle, a row up", gui_button_place(&button, 30, 14), 22, 4, 52,
                18);
    expect_rect("the focus is a pixel further in", gui_button_focus(&button, (RECT) {0, 0, 0, 0}),
                3, 3, 72, 20);
    button.is_default = true;
    expect_rect("the default one's black frame moves both in", gui_button_box(&button), 3, 3, 72,
                20);
    expect_rect("its focus too", gui_button_focus(&button, (RECT) {0, 0, 0, 0}), 4, 4, 71, 19);
    expect_rect("but not a text in the middle", gui_button_place(&button, 30, 14), 22, 4, 52, 18);

    button = button_of(GuiButtonPush, GUI_BS_LEFT | GUI_BS_TOP, 75, 40);
    expect_rect("left and top: 2 and 1 inside the box", gui_button_place(&button, 30, 14), 4, 3, 34,
                17);
    button.style = GUI_BS_RIGHT | GUI_BS_BOTTOM;
    expect_rect("right and bottom, the same", gui_button_place(&button, 30, 14), 41, 23, 71, 37);
    button.style = GUI_BS_BOTTOM;
    expect_rect("either alone", gui_button_place(&button, 30, 14), 22, 23, 52, 37);
    button.style = GUI_BS_RIGHT;
    expect_rect("or the other", gui_button_place(&button, 30, 14), 41, 13, 71, 27);
    expect_rect("lines break 2 and 1 inside the box", gui_button_lines_box(&button), 4, 3, 71, 37);
    button.style = GUI_BS_LEFTTEXT;
    expect_rect("a push button has no mark to stand beside", gui_button_box(&button), 2, 2, 73, 38);
}

static void test_marked(void)
{
    GuiButton button = button_of(GuiButtonMarked, 0, 100, 16);

    expect_rect("a mark is at the left, half way down", gui_button_mark(&button), 0, 1, 13, 14);
    expect_rect("its text's box half a 0 further", gui_button_box(&button), 16, 0, 100, 16);
    expect_rect("where the text starts 18 in", gui_button_place(&button, 40, 14), 18, 1, 58, 15);
    expect_rect("the focus goes round the text, inside the client",
                gui_button_focus(&button, (RECT) {18, 1, 58, 15}), 17, 0, 59, 16);
    expect_rect("cut to it", gui_button_focus(&button, (RECT) {18, 0, 100, 16}), 17, 0, 100, 16);
    button.zero_width = 8;
    expect_rect("in a wider font it starts later", gui_button_place(&button, 40, 14), 19, 1, 59,
                15);

    button = button_of(GuiButtonMarked, GUI_BS_LEFTTEXT, 100, 16);
    expect_rect("with the text on the left the mark is at the right", gui_button_mark(&button), 87,
                1, 100, 14);
    expect_rect("the text's box ends before it", gui_button_box(&button), 0, 0, 84, 16);
    expect_rect("and the text starts at its left", gui_button_place(&button, 40, 14), 2, 1, 42, 15);
    button.style |= GUI_BS_RIGHT;
    expect_rect("or ends at its right", gui_button_place(&button, 40, 14), 42, 1, 82, 15);

    button = button_of(GuiButtonMarked, 0, 100, 16);
    button.before_95 = true;
    expect_rect("3.x: its text's box right behind the mark", gui_button_box(&button), 13, 0, 100,
                16);
    button.style = GUI_BS_LEFTTEXT;
    expect_rect("3.x: or up to it", gui_button_box(&button), 0, 0, 87, 16);

    button = button_of(GuiButtonMarked, GUI_BS_TOP | GUI_BS_MULTILINE, 100, 40);
    expect_rect("at the top, the mark is in the first line's middle", gui_button_mark(&button), 0,
                1, 13, 14);
    expect_rect("the text a pixel down", gui_button_place(&button, 60, 27), 18, 1, 78, 28);
    button.style = GUI_BS_BOTTOM | GUI_BS_MULTILINE;
    expect_rect("at the bottom, in the last one's", gui_button_mark(&button), 0, 25, 13, 38);
    expect_rect("the text a pixel up", gui_button_place(&button, 60, 27), 18, 12, 78, 39);
    button.zero_height = 24;
    expect_rect("a higher font takes the mark up", gui_button_mark(&button), 0, 18, 13, 31);
    button.style = GUI_BS_CENTER;
    expect_rect("in the middle of what the mark leaves", gui_button_place(&button, 40, 14), 38, 13,
                78, 27);
}

static void test_group(void)
{
    GuiButton button = button_of(GuiButtonGroup, 0, 200, 80);

    expect_rect("a group's label starts 9 in, at the top", gui_button_place(&button, 40, 14), 9, 0,
                49, 14);
    button.style = GUI_BS_RIGHT;
    expect_rect("or ends 9 before the end", gui_button_place(&button, 40, 14), 151, 0, 191, 14);
    button.style = GUI_BS_CENTER;
    expect_rect("or lies in the middle", gui_button_place(&button, 41, 14), 79, 0, 120, 14);
}

void test_gui_button(void)
{
    test_push();
    test_marked();
    test_group();
}
