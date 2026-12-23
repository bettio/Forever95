/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_table.h"

#include "libk.h"

void gui_table_init(GuiTable *table, size_t row_size, gui_table_room_fn room, void *room_context)
{
    table->row_size = row_size;
    table->rows = NULL;
    table->size = 0;
    table->count = 0;
    table->room = room;
    table->room_context = room_context;
}

static void *row_at(const GuiTable *table, uint32_t index)
{
    return (uint8_t *) table->rows + index * table->row_size;
}

void *gui_table_row(const GuiTable *table, uint32_t index)
{
    return index < table->count ? row_at(table, index) : NULL;
}

void *gui_table_add(GuiTable *table)
{
    size_t used = table->count * table->row_size;

    if (used + table->row_size > table->size) {
        size_t size = 0;
        void *grown = table->room(table->rows, table->size,
                                  table->size != 0 ? 2U * table->size : table->row_size, &size,
                                  table->room_context);

        if (grown == NULL) {
            return NULL;
        }
        table->rows = grown;
        table->size = size;
    }

    void *row = row_at(table, table->count);

    memset(row, 0, table->row_size);
    table->count++;

    return row;
}

void gui_table_remove(GuiTable *table, uint32_t index)
{
    if (index >= table->count) {
        return;
    }

    table->count--;
    if (index != table->count) {
        memcpy(row_at(table, index), row_at(table, table->count), table->row_size);
    }
    if (table->count == 0) {
        size_t size = 0;

        (void) table->room(table->rows, table->size, 0, &size, table->room_context);
        table->rows = NULL;
        table->size = 0;
    }
}
