/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gui_caret.h"

#define OWNER 0x282U
#define OTHER 0x286U

static void test_caret_counts(void)
{
    GuiCaret caret = {0};

    host_expect("no caret to show", !gui_caret_show(&caret, 0, 0));
    host_expect("no caret to hide", !gui_caret_hide(&caret, OWNER));
    host_expect("no caret to destroy", !gui_caret_destroy(&caret));

    gui_caret_create(&caret, OWNER, 2, 12, GuiCaretSolid, 5);
    host_expect("made hidden", !gui_caret_drawn(&caret));
    host_expect("another window's show", !gui_caret_show(&caret, OTHER, 6));
    host_expect("still hidden", !gui_caret_drawn(&caret));
    host_expect("shown by its window", gui_caret_show(&caret, OWNER, 7));
    host_expect("on the screen", gui_caret_drawn(&caret));
    host_expect("a show too many", gui_caret_show(&caret, 0, 8));
    host_expect("hidden by the thread", gui_caret_hide(&caret, 0));
    host_expect("hidden twice", gui_caret_hide(&caret, OWNER));
    host_expect("one show is not enough",
                gui_caret_show(&caret, OWNER, 9) && !gui_caret_drawn(&caret));
    host_expect("the second is", gui_caret_show(&caret, 0, 10) && gui_caret_drawn(&caret));
    host_expect("destroyed", gui_caret_destroy(&caret) && !gui_caret_drawn(&caret));
}

static void test_caret_position(void)
{
    GuiCaret caret = {0};

    host_expect("moved with no caret", !gui_caret_set_position(&caret, 5, 5, 0));
    host_expect("which moves nothing", caret.position.x == 0 && caret.position.y == 0);
    gui_caret_create(&caret, OWNER, 2, 12, GuiCaretSolid, 1);
    host_expect("moved", gui_caret_set_position(&caret, 40, 84, 2));
    gui_caret_destroy(&caret);
    host_expect("the place outlives it", caret.position.x == 40 && caret.position.y == 84);
    host_expect("and a move after it", !gui_caret_set_position(&caret, 5, 5, 3) &&
                                           caret.position.x == 40 && caret.position.y == 84);
    gui_caret_create(&caret, OWNER, 2, 12, GuiCaretGray, 4);
    host_expect("a new caret starts there", caret.position.x == 40 && caret.position.y == 84);
}

static void test_caret_blink(void)
{
    GuiCaret caret = {0};

    gui_caret_create(&caret, OWNER, 2, 12, GuiCaretSolid, 100);
    host_expect("a hidden caret does not blink", !gui_caret_blink(&caret, 500, 53));
    gui_caret_show(&caret, 0, 100);
    host_expect("not yet", !gui_caret_blink(&caret, 152, 53));
    host_expect("off after the period", gui_caret_blink(&caret, 153, 53) && !caret.lit);
    host_expect("on after another", gui_caret_blink(&caret, 206, 53) && caret.lit);
    gui_caret_blink(&caret, 259, 53);
    host_expect("a move shows it at once",
                gui_caret_set_position(&caret, 1, 1, 260) && gui_caret_drawn(&caret));
}

void test_gui_caret(void)
{
    test_caret_counts();
    test_caret_position();
    test_caret_blink();
}
