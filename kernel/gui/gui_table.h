/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_TABLE_H_
#define _GUI_TABLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Where a table's memory comes from as it grows
 *
 * Gives storage of at least @p bytes holding the @p old_bytes at @p old, zero
 * past them, and gives @p old back; with @p bytes 0 it only gives @p old back.
 *
 * @param[out] size_out Receives the storage's own size, which may be more
 * @return The storage, or NULL when there is none, @p old kept as it was
 */
typedef void *(*gui_table_room_fn)(void *old, size_t old_bytes, size_t bytes, size_t *size_out,
                                   void *context);

/*
 * Rows of one size for what programs may ask for any number of times. The
 * table has no limit of its own: its memory is taken as rows come, twice as
 * much each time, and given back with the last of them, so a desktop nobody
 * uses keeps none.
 */
typedef struct GuiTable
{
    size_t row_size;
    void *rows;
    /* The storage's bytes. */
    size_t size;
    uint32_t count;
    gui_table_room_fn room;
    void *room_context;
} GuiTable;

/**
 * @brief An empty table, which holds no memory
 */
void gui_table_init(GuiTable *table, size_t row_size, gui_table_room_fn room, void *room_context);

/**
 * @brief The row at @p index, or NULL past the last
 */
void *gui_table_row(const GuiTable *table, uint32_t index);

/**
 * @brief A row more, zeroed, after the others
 *
 * Rows found before may have moved.
 *
 * @return NULL when there is no memory
 */
void *gui_table_add(GuiTable *table);

/**
 * @brief Drop the row at @p index; the last row takes its place
 */
void gui_table_remove(GuiTable *table, uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_TABLE_H_ */
