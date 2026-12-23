/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A table that takes its memory as rows come: none at first, twice as much
 * each time, refused without harm, and all given back with the last row.
 */

#include "host_test.h"

#include <stdlib.h>
#include <string.h>

#include "gui_table.h"

typedef struct
{
    uint32_t name;
    uint32_t value;
} Row;

typedef struct
{
    size_t held;
    /* The most it gives, or 0 for no limit. */
    size_t limit;
} Room;

static void *room_for(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    Room *room = context;

    if (bytes == 0) {
        free(old);
        room->held -= old_bytes;
        return NULL;
    }
    if (room->limit != 0 && bytes > room->limit) {
        return NULL;
    }

    unsigned char *grown = realloc(old, bytes);

    if (grown != NULL) {
        memset(grown + old_bytes, 0xEE, bytes - old_bytes);
        room->held += bytes - old_bytes;
        *size_out = bytes;
    }

    return grown;
}

static uint32_t name_at(const GuiTable *table, uint32_t index)
{
    const Row *row = gui_table_row(table, index);

    return row != NULL ? row->name : 0;
}

static bool add(GuiTable *table, uint32_t name)
{
    Row *row = gui_table_add(table);

    if (row == NULL) {
        return false;
    }
    host_expect("a new row is zeroed", row->name == 0 && row->value == 0);
    row->name = name;
    row->value = ~name;

    return true;
}

static void test_growth(void)
{
    Room room = {0, 0};
    GuiTable table;

    gui_table_init(&table, sizeof(Row), room_for, &room);
    host_expect("an empty table has no row", gui_table_row(&table, 0) == NULL);
    host_expect_u32("and no memory", (uint32_t) room.held, 0);

    for (uint32_t name = 1; name <= 5; name++) {
        host_expect("added", add(&table, name));
    }
    host_expect_u32("five rows", table.count, 5);
    host_expect_u32("in room for eight", (uint32_t) (room.held / sizeof(Row)), 8);
    host_expect_u32("the first kept", name_at(&table, 0), 1);
    host_expect_u32("the last after the others", name_at(&table, 4), 5);
    host_expect("none past it", gui_table_row(&table, 5) == NULL);

    gui_table_remove(&table, 1);
    host_expect_u32("one fewer", table.count, 4);
    host_expect_u32("the last in its place", name_at(&table, 1), 5);
    host_expect_u32("the others where they were", name_at(&table, 3), 4);
    host_expect("a removed row's room is used again", add(&table, 6));
    host_expect_u32("with no more memory", (uint32_t) (room.held / sizeof(Row)), 8);

    gui_table_remove(&table, 5);
    host_expect_u32("no row there to remove", table.count, 5);
    while (table.count > 0) {
        gui_table_remove(&table, table.count - 1);
    }
    host_expect_u32("the last row takes the memory with it", (uint32_t) room.held, 0);
    host_expect("and rows can come again", add(&table, 7));
    host_expect_u32("the new one", name_at(&table, 0), 7);
    gui_table_remove(&table, 0);
    host_expect_u32("nothing left", (uint32_t) room.held, 0);
}

static void test_no_memory(void)
{
    Room room = {0, 2U * sizeof(Row)};
    GuiTable table;

    gui_table_init(&table, sizeof(Row), room_for, &room);
    host_expect("room for one", add(&table, 1));
    host_expect("and for two", add(&table, 2));
    host_expect("not for three", gui_table_add(&table) == NULL);
    host_expect_u32("the two are kept", table.count, 2);
    host_expect_u32("as they were", name_at(&table, 1), 2);
    gui_table_remove(&table, 0);
    gui_table_remove(&table, 0);
    host_expect_u32("and given back", (uint32_t) room.held, 0);
}

void test_gui_table(void)
{
    test_growth();
    test_no_memory();
}
