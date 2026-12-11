/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_text_store.h"

/* Sixteen blocks are enough to fill, to grow in place and to move. */
#define SMALL_STORE (16U * GUI_TEXT_BLOCK)

static char small_bytes[SMALL_STORE];

static void test_runs_grow_and_move(void)
{
    GuiTextStore store;
    GuiTextRun first = {0, 0};
    GuiTextRun second = {0, 0};

    gui_text_store_init(&store, small_bytes, sizeof(small_bytes));
    host_expect("an empty store holds no blocks", gui_text_store_used(&store) == 0);
    host_expect("an empty run has no bytes", gui_text_store_at(&store, first) == NULL);

    host_expect("100 bytes take two blocks", gui_text_store_reserve(&store, &first, 100) &&
                                                 first.first == 0 && first.blocks == 2);
    host_expect("the next run is first fit after it", gui_text_store_reserve(&store, &second, 64) &&
                                                          second.first == 2 && second.blocks == 1);
    strcpy(gui_text_store_at(&store, first), "kept when it moves");

    host_expect("a run with a run after it moves to grow",
                gui_text_store_reserve(&store, &first, 200) && first.first == 3 &&
                    first.blocks == 4);
    host_expect("what it held went with it",
                strcmp(gui_text_store_at(&store, first), "kept when it moves") == 0);
    host_expect_u32("its old blocks are free again", gui_text_store_used(&store), 5);

    gui_text_store_release(&store, &second);
    host_expect("a run given back holds nothing", second.blocks == 0);
    host_expect("a run with free blocks after it grows where it is",
                gui_text_store_reserve(&store, &first, 300) && first.first == 3 &&
                    first.blocks == 5);
    host_expect("a run shrinks where it is", gui_text_store_reserve(&store, &first, 64) &&
                                                 first.first == 3 && first.blocks == 1);
    host_expect_u32("its tail is given back", gui_text_store_used(&store), 1);
    host_expect("what it held stays", strncmp(gui_text_store_at(&store, first), "kept", 4) == 0);
}

static void test_store_full(void)
{
    GuiTextStore store;
    GuiTextRun big = {0, 0};
    GuiTextRun more = {0, 0};
    GuiTextRun blocked = {0, 0};

    gui_text_store_init(&store, small_bytes, sizeof(small_bytes));
    host_expect("more than the store is refused",
                !gui_text_store_reserve(&store, &big, SMALL_STORE + 1U) && big.blocks == 0);
    host_expect("the whole store is a run", gui_text_store_reserve(&store, &big, SMALL_STORE));
    host_expect("a full store has no room, the run left empty",
                !gui_text_store_reserve(&store, &more, 1) && more.blocks == 0);
    gui_text_store_release(&store, &big);

    /* Free blocks in two halves are no room for a run as long as both. */
    GuiTextRun low = {0, 0};
    GuiTextRun middle = {0, 0};

    host_expect("seven, then one, then eight",
                gui_text_store_reserve(&store, &low, 7U * GUI_TEXT_BLOCK) &&
                    gui_text_store_reserve(&store, &middle, 1) &&
                    gui_text_store_reserve(&store, &blocked, 8U * GUI_TEXT_BLOCK));
    gui_text_store_release(&store, &low);
    gui_text_store_release(&store, &blocked);
    host_expect("a run needs its blocks in one piece",
                !gui_text_store_reserve(&store, &more, 9U * GUI_TEXT_BLOCK) && more.blocks == 0);
    host_expect("eight fit after the middle one",
                gui_text_store_reserve(&store, &more, 8U * GUI_TEXT_BLOCK) && more.first == 8);
}

static void test_no_store(void)
{
    GuiTextStore store;
    GuiTextRun run = {0, 0};

    gui_text_store_init(&store, NULL, 0);
    host_expect("a store with no memory has no room",
                !gui_text_store_reserve(&store, &run, 1) && run.blocks == 0);
}

void test_gui_text_store(void)
{
    test_runs_grow_and_move();
    test_store_full();
    test_no_store();
}
