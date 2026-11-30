/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gui_combo.h"

static void expect_rect(const char *what, RECT got, RECT want)
{
    host_expect(what, got.left == want.left && got.top == want.top && got.right == want.right &&
                          got.bottom == want.bottom);
}

/*
 * The selection field is the font's height and two more; with its frame, a
 * drop-down box is six taller (Q33COMBO, ht: 15 and 21 in the dialog, 18 and
 * 24 with the system font).
 */
static void test_field_height(void)
{
    host_expect_u32("a dialog's field", (uint32_t) gui_combo_field_height(13), 15);
    host_expect_u32("the system font's field", (uint32_t) gui_combo_field_height(16), 18);
    host_expect_u32("a dialog's box", (uint32_t) gui_combo_closed_height(15), 21);
    host_expect_u32("the system font's box", (uint32_t) gui_combo_closed_height(18), 24);
}

/*
 * The edit three pixels in, left of the button, which sits inside the
 * field's edge at the right; CBS_SIMPLE has none (Q33COMBO, kid rc=: cd's
 * edit 3,3,71,18 and cs's 3,3,87,18 in a 90-pixel box).
 */
static void test_layout(void)
{
    GuiComboLayout drop = gui_combo_layout(GUI_CBS_DROPDOWN, 90, 15);
    GuiComboLayout simple = gui_combo_layout(GUI_CBS_SIMPLE, 90, 15);
    GuiComboLayout system = gui_combo_layout(GUI_CBS_DROPDOWN, 76, 18);

    expect_rect("a drop-down's field", drop.field, (RECT) {0, 0, 90, 21});
    expect_rect("its text, left of the button", drop.text, (RECT) {2, 2, 72, 19});
    expect_rect("its edit", drop.edit, (RECT) {3, 3, 71, 18});
    expect_rect("its button", drop.button, (RECT) {72, 2, 88, 19});
    expect_rect("a simple box's text, the field's width", simple.text, (RECT) {2, 2, 88, 19});
    expect_rect("its edit", simple.edit, (RECT) {3, 3, 87, 18});
    expect_rect("no button", simple.button, (RECT) {0, 0, 0, 0});
    expect_rect("the system font's edit", system.edit, (RECT) {3, 3, 57, 21});
}

/* Under the box while it fits above the bottom; above it otherwise, unless that leaves the top. */
static void test_drop_rect(void)
{
    RECT box = {10, 300, 100, 321};
    bool above = true;

    expect_rect("below", gui_combo_drop_rect(box, 104, 480, &above), (RECT) {10, 321, 100, 425});
    host_expect("not above", !above);
    expect_rect("above where the screen ends", gui_combo_drop_rect(box, 200, 480, &above),
                (RECT) {10, 100, 100, 300});
    host_expect("above", above);
    box = (RECT) {10, 50, 100, 71};
    expect_rect("below when above would leave the top", gui_combo_drop_rect(box, 450, 480, &above),
                (RECT) {10, 71, 100, 521});
}

static void test_keys(void)
{
    host_expect("F4 drops the list", gui_combo_list_key(VK_F4, false, false) == GuiComboKeyFlip);
    host_expect("and puts it up", gui_combo_list_key(VK_F4, true, false) == GuiComboKeyFlip);
    host_expect("Down moves the selection",
                gui_combo_list_key(VK_DOWN, false, false) == GuiComboKeyMove);
    host_expect("the extended interface drops instead",
                gui_combo_list_key(VK_DOWN, false, true) == GuiComboKeyFlip);
    host_expect("but moves it while down",
                gui_combo_list_key(VK_DOWN, true, true) == GuiComboKeyMove);
    host_expect("the extended interface's Up does nothing while the list is not down",
                gui_combo_list_key(VK_UP, false, true) == GuiComboKeyNone);
    host_expect("and moves the selection once it is down",
                gui_combo_list_key(VK_UP, true, true) == GuiComboKeyMove);
    host_expect("End moves it too", gui_combo_list_key(VK_END, false, false) == GuiComboKeyMove);
    host_expect("a letter is not a key", gui_combo_list_key('B', false, false) == GuiComboKeyPass);
    host_expect("nor is Enter", gui_combo_list_key(VK_RETURN, true, false) == GuiComboKeyPass);
}

void test_gui_combo(void)
{
    test_field_height();
    test_layout();
    test_drop_rect();
    test_keys();
}
