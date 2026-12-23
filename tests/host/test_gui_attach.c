/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Threads attached to each other: whose input each shares, as often as it
 * was asked for (Q113ATT), through other threads, and once one has gone.
 */

#include "host_test.h"

#include "gui_attach.h"

#define PAIRS_MAX 6

static GuiAttachment storage[PAIRS_MAX];

static void *room_for(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    (void) old;
    (void) old_bytes;
    (void) context;
    if (bytes == 0 || bytes > sizeof(storage)) {
        return NULL;
    }
    *size_out = sizeof(storage);

    return storage;
}

static bool same(const GuiTable *pairs, uint32_t tid, uint32_t other)
{
    return gui_attach_input(pairs, tid) == gui_attach_input(pairs, other);
}

/* The trace's own order: twice one way, once the other, undone in the end by three. */
static void test_counted(void)
{
    GuiTable pairs;

    gui_table_init(&pairs, sizeof(GuiAttachment), room_for, NULL);
    host_expect_u32("a thread has its own input", gui_attach_input(&pairs, 1), 1);
    host_expect("not attached, nothing to undo", !gui_attach_remove(&pairs, 1, 2));

    host_expect("attached", gui_attach_add(&pairs, 1, 2));
    host_expect_u32("the first shares the other's", gui_attach_input(&pairs, 1), 2);
    host_expect_u32("which keeps its own", gui_attach_input(&pairs, 2), 2);
    host_expect("again", gui_attach_add(&pairs, 1, 2));
    host_expect("and the other way", gui_attach_add(&pairs, 2, 1));
    host_expect_u32("still the first one's choice", gui_attach_input(&pairs, 2), 2);

    host_expect("undone once", gui_attach_remove(&pairs, 1, 2));
    host_expect("still one input", same(&pairs, 1, 2));
    host_expect("undone twice", gui_attach_remove(&pairs, 1, 2));
    host_expect("still, by the other way", same(&pairs, 1, 2));
    host_expect_u32("which is the first's now", gui_attach_input(&pairs, 2), 1);
    host_expect("the first way is all undone", !gui_attach_remove(&pairs, 1, 2));
    host_expect("the other way undone", gui_attach_remove(&pairs, 2, 1));
    host_expect("two inputs again", !same(&pairs, 1, 2));
    host_expect_u32("no pair left", pairs.count, 0);
}

static void test_through_others(void)
{
    GuiTable pairs;

    gui_table_init(&pairs, sizeof(GuiAttachment), room_for, NULL);
    (void) gui_attach_add(&pairs, 1, 2);
    (void) gui_attach_add(&pairs, 3, 4);
    host_expect("two pairs, two inputs", !same(&pairs, 1, 3));
    (void) gui_attach_add(&pairs, 2, 3);
    host_expect("joined, one", same(&pairs, 1, 4));
    host_expect_u32("the last one's", gui_attach_input(&pairs, 1), 4);
    host_expect("a thread in none of them", !same(&pairs, 5, 1));

    gui_attach_forget(&pairs, 3);
    host_expect_u32("the thread that joined them ends", pairs.count, 1);
    host_expect("the rest of its pair is alone", !same(&pairs, 4, 1));
    host_expect("the other pair stays", same(&pairs, 1, 2));
    (void) gui_attach_add(&pairs, 1, 2);
    gui_attach_forget(&pairs, 1);
    host_expect_u32("however often it was attached", pairs.count, 0);
}

static void test_full(void)
{
    GuiTable pairs;

    gui_table_init(&pairs, sizeof(GuiAttachment), room_for, NULL);
    for (uint32_t tid = 0; tid < PAIRS_MAX; tid++) {
        host_expect("a pair more", gui_attach_add(&pairs, 10 + tid, 20));
    }
    host_expect("no memory for the next", !gui_attach_add(&pairs, 30, 20));
    host_expect("which is attached to nothing", !same(&pairs, 30, 20));
    host_expect("a pair again needs none", gui_attach_add(&pairs, 10, 20));
    host_expect("all share one", same(&pairs, 10, 10 + PAIRS_MAX - 1));
}

void test_gui_attach(void)
{
    test_counted();
    test_through_others();
    test_full();
}
