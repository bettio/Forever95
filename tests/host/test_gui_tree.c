/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdio.h>
#include <string.h>

#include "gui_tree.h"
#include "host_test.h"

static GuiTree tree;

static uint32_t add(uint32_t parent, uint32_t after, const char *text)
{
    GuiTreeNew item = {
        .text = text, .text_length = (uint32_t) strlen(text), .image = 3, .selected_image = 4};

    return gui_tree_insert(&tree, parent, after, &item);
}

static int text_is(uint32_t handle, const char *expected)
{
    uint32_t length = 0;
    const char *text = gui_tree_text(&tree, handle, &length);

    return text != NULL && length == strlen(expected) && memcmp(text, expected, length) == 0;
}

/*
 * The folder form's chain as Q98BFF reads it up from the caret: Desktop >
 * My Computer > (C:) > W95t, each expanded on the way (0x60), the caret's
 * own item selected too (0x62).
 */
static void test_tree_chain(void)
{
    gui_tree_init(&tree);

    uint32_t desktop = add(GUI_TVI_ROOT, GUI_TVI_LAST, "Desktop");
    uint32_t computer = add(desktop, GUI_TVI_LAST, "My Computer");
    uint32_t drive = add(computer, GUI_TVI_LAST, " (C:)");
    uint32_t bin = add(desktop, GUI_TVI_LAST, "Recycle Bin");
    uint32_t folder = add(drive, GUI_TVI_SORT, "W95t");

    (void) add(drive, GUI_TVI_SORT, "Windows");
    (void) add(drive, GUI_TVI_SORT, "Gallery");

    host_expect("handles are not indexes", desktop > 0xFFFFU && computer != desktop);
    host_expect("the root is the Desktop", gui_tree_next(&tree, 0, GUI_TVGN_ROOT) == desktop);
    host_expect("its children in order",
                gui_tree_next(&tree, desktop, GUI_TVGN_CHILD) == computer &&
                    gui_tree_next(&tree, computer, GUI_TVGN_NEXT) == bin &&
                    gui_tree_next(&tree, bin, GUI_TVGN_PREVIOUS) == computer &&
                    gui_tree_next(&tree, bin, GUI_TVGN_NEXT) == 0);
    host_expect("TVI_SORT keeps the names in order, capitals or not",
                text_is(gui_tree_next(&tree, drive, GUI_TVGN_CHILD), "Gallery") &&
                    gui_tree_next(&tree, gui_tree_next(&tree, drive, GUI_TVGN_CHILD),
                                  GUI_TVGN_NEXT) == folder);
    host_expect_u32("a folder's depth", (uint32_t) gui_tree_depth(&tree, folder), 3);

    host_expect("nothing shows under a collapsed root",
                gui_tree_rows(&tree, NULL, 0) == 1 && gui_tree_row_of(&tree, computer) == -1);

    host_expect("ensure_visible opens the way", gui_tree_ensure_visible(&tree, folder, 12));
    host_expect("and selects nothing by itself", gui_tree_next(&tree, 0, GUI_TVGN_CARET) == 0);
    (void) gui_tree_select(&tree, folder);
    host_expect_u32("the caret's state", gui_tree_item(&tree, folder)->state, 0x02);
    host_expect_u32("an expanded ancestor's", gui_tree_item(&tree, computer)->state, 0x60);
    host_expect("the parents up to the root",
                gui_tree_next(&tree, folder, GUI_TVGN_PARENT) == drive &&
                    gui_tree_next(&tree, drive, GUI_TVGN_PARENT) == computer &&
                    gui_tree_next(&tree, desktop, GUI_TVGN_PARENT) == 0);
    host_expect_u32("the rows: Desktop, My Computer, (C:), three folders, Recycle Bin",
                    gui_tree_rows(&tree, NULL, 0), 7);
    host_expect_u32("W95t's row", (uint32_t) gui_tree_row_of(&tree, folder), 4);
    host_expect("the next visible past the folders is the bin",
                gui_tree_next(&tree, add(drive, GUI_TVI_LAST, "Zed"), GUI_TVGN_NEXTVISIBLE) == bin);

    (void) gui_tree_expand(&tree, computer, GUI_TVE_COLLAPSE);
    host_expect("collapsing over the caret takes it up",
                gui_tree_next(&tree, 0, GUI_TVGN_CARET) == computer &&
                    gui_tree_item(&tree, folder)->state == 0 &&
                    gui_tree_item(&tree, computer)->state == 0x42);
}

/* REGEDIT's Browse... under NoNetHood (R47): one root with nothing under it, expanded once. */
static void test_tree_lone_root(void)
{
    gui_tree_init(&tree);

    uint32_t network = add(GUI_TVI_ROOT, GUI_TVI_LAST, "");

    host_expect("expanding nothing changes nothing shown",
                !gui_tree_expand(&tree, network, GUI_TVE_EXPAND));
    (void) gui_tree_select(&tree, network);
    host_expect_u32("selected and expanded once", gui_tree_item(&tree, network)->state, 0x42);
    host_expect("an empty label", text_is(network, ""));
}

static void test_tree_texts(void)
{
    gui_tree_init(&tree);

    uint32_t one = add(GUI_TVI_ROOT, GUI_TVI_LAST, "One");
    uint32_t two = add(GUI_TVI_ROOT, GUI_TVI_LAST, "Two");
    uint32_t three = add(two, GUI_TVI_LAST, "Three");
    uint32_t four = add(GUI_TVI_ROOT, GUI_TVI_LAST, "Four");

    host_expect("a renamed item keeps the others' texts",
                gui_tree_set_text(&tree, one, "Uno", 3) && text_is(one, "Uno") &&
                    text_is(two, "Two") && text_is(three, "Three") && text_is(four, "Four"));
    (void) gui_tree_select(&tree, three);
    host_expect("a deleted item takes its children", gui_tree_delete(&tree, two));
    host_expect("and the caret on them", gui_tree_next(&tree, 0, GUI_TVGN_CARET) == 0 &&
                                             gui_tree_item(&tree, three) == NULL);
    host_expect("the texts that stay are whole", text_is(one, "Uno") && text_is(four, "Four"));
    host_expect("the siblings close up", gui_tree_next(&tree, one, GUI_TVGN_NEXT) == four);
    host_expect("a handle no longer names anything", gui_tree_item(&tree, two) == NULL);

    uint32_t five = add(four, GUI_TVI_LAST, "Five");

    (void) gui_tree_expand(&tree, four, GUI_TVE_EXPAND);
    host_expect("COLLAPSERESET drops the children and the once",
                gui_tree_expand(&tree, four, GUI_TVE_COLLAPSE | GUI_TVE_COLLAPSERESET) &&
                    gui_tree_item(&tree, five) == NULL && gui_tree_item(&tree, four)->state == 0 &&
                    gui_tree_next(&tree, four, GUI_TVGN_CHILD) == 0);
}

/*
 * Where things are, with a 16-pixel picture, rows of 16 and an indent of 19,
 * and the root's lines and buttons: a root's label at 38 (SHOTSR7, "My
 * Computer" 38,0,104,16 with its 62 pixels of text; R47, an empty label
 * 38,0,42,16).
 */
static void test_tree_places(void)
{
    GuiTreeMetrics metrics = {.row_height = 16, .indent = 19, .image_width = 16};
    uint32_t style = GUI_TVS_HASBUTTONS | GUI_TVS_HASLINES | GUI_TVS_LINESATROOT;
    RECT client = {0, 0, 296, 206};
    int32_t widths[3] = {62, 40, 30};
    RECT label;
    uint32_t flags = 0;

    gui_tree_init(&tree);

    uint32_t computer = add(GUI_TVI_ROOT, GUI_TVI_LAST, "My Computer");
    uint32_t drive = add(computer, GUI_TVI_LAST, "(C:)");
    uint32_t bin = add(GUI_TVI_ROOT, GUI_TVI_LAST, "Bin");

    (void) gui_tree_expand(&tree, computer, GUI_TVE_EXPAND);
    host_expect("the root's label",
                gui_tree_label_rect(&tree, &metrics, style, computer, 62, &label) &&
                    label.left == 38 && label.top == 0 && label.right == 104 && label.bottom == 16);
    host_expect("an empty one", gui_tree_label_rect(&tree, &metrics, style, computer, 0, &label) &&
                                    label.left == 38 && label.right == 42);
    host_expect("a level deeper, a row lower",
                gui_tree_label_rect(&tree, &metrics, style, drive, 40, &label) &&
                    label.left == 57 && label.top == 16);
    host_expect("the button",
                gui_tree_hit(&tree, &metrics, style, widths, 3, 9, 8, client, &flags) == computer &&
                    flags == GUI_TVHT_ONITEMBUTTON);
    host_expect("the picture", gui_tree_hit(&tree, &metrics, style, widths, 3, 20, 8, client,
                                            &flags) == computer &&
                                   flags == GUI_TVHT_ONITEMICON);
    host_expect("the label", gui_tree_hit(&tree, &metrics, style, widths, 3, 60, 8, client,
                                          &flags) == computer &&
                                 flags == GUI_TVHT_ONITEMLABEL);
    host_expect("right of it", gui_tree_hit(&tree, &metrics, style, widths, 3, 200, 8, client,
                                            &flags) == computer &&
                                   flags == GUI_TVHT_ONITEMRIGHT);
    host_expect("a child's indent",
                gui_tree_hit(&tree, &metrics, style, widths, 3, 5, 20, client, &flags) == drive &&
                    flags == GUI_TVHT_ONITEMINDENT);
    host_expect("below the rows",
                gui_tree_hit(&tree, &metrics, style, widths, 3, 50, 60, client, &flags) == 0 &&
                    flags == GUI_TVHT_NOWHERE);
    host_expect("below the client",
                gui_tree_hit(&tree, &metrics, style, widths, 3, 50, 300, client, &flags) == 0 &&
                    flags == GUI_TVHT_BELOW);
    host_expect("the bin's row", gui_tree_row_of(&tree, bin) == 2);
}

static void test_tree_keys(void)
{
    uint32_t item = 0;
    uint32_t action = 0;

    gui_tree_init(&tree);

    uint32_t computer = add(GUI_TVI_ROOT, GUI_TVI_LAST, "My Computer");
    uint32_t drive = add(computer, GUI_TVI_LAST, "(C:)");
    uint32_t bin = add(GUI_TVI_ROOT, GUI_TVI_LAST, "Bin");

    host_expect("with no caret a key goes to the first row",
                gui_tree_key(&tree, 0x28, 10, &item, &action) == computer);
    (void) gui_tree_select(&tree, computer);
    host_expect("Down past a collapsed item", gui_tree_key(&tree, 0x28, 10, &item, &action) == bin);
    host_expect("Right opens it", gui_tree_key(&tree, 0x27, 10, &item, &action) == computer &&
                                      item == computer && action == GUI_TVE_EXPAND);
    (void) gui_tree_expand(&tree, computer, GUI_TVE_EXPAND);
    host_expect("then goes in",
                gui_tree_key(&tree, 0x27, 10, &item, &action) == drive && item == 0);
    (void) gui_tree_select(&tree, drive);
    host_expect("Left goes up", gui_tree_key(&tree, 0x25, 10, &item, &action) == computer);
    host_expect("End to the last row", gui_tree_key(&tree, 0x23, 10, &item, &action) == bin);
    (void) gui_tree_select(&tree, computer);
    host_expect("Left on an open item closes it",
                gui_tree_key(&tree, 0x25, 10, &item, &action) == computer && item == computer &&
                    action == GUI_TVE_COLLAPSE);
}

void test_gui_tree(void)
{
    test_tree_chain();
    test_tree_lone_root();
    test_tree_texts();
    test_tree_places();
    test_tree_keys();
}
