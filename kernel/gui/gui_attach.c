/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_attach.h"

static GuiAttachment *pair_at(const GuiTable *pairs, uint32_t index)
{
    return gui_table_row(pairs, index);
}

uint32_t gui_attach_input(const GuiTable *pairs, uint32_t tid)
{
    for (uint32_t index = 0; index < pairs->count; index++) {
        const GuiAttachment *pair = pair_at(pairs, index);

        if (pair->from == tid) {
            return pair->from_input;
        }
        if (pair->to == tid) {
            return pair->to_input;
        }
    }

    return tid;
}

/* Every thread that shared @p input shares @p other now. */
static void move_input(GuiTable *pairs, uint32_t input, uint32_t other)
{
    for (uint32_t index = 0; index < pairs->count; index++) {
        GuiAttachment *pair = pair_at(pairs, index);

        if (pair->from_input == input) {
            pair->from_input = other;
        }
        if (pair->to_input == input) {
            pair->to_input = other;
        }
    }
}

/* Who shares whose input, worked out again from the pairs that are left. */
static void join_again(GuiTable *pairs)
{
    for (uint32_t index = 0; index < pairs->count; index++) {
        GuiAttachment *pair = pair_at(pairs, index);

        pair->from_input = pair->from;
        pair->to_input = pair->to;
    }
    for (uint32_t index = 0; index < pairs->count; index++) {
        const GuiAttachment *pair = pair_at(pairs, index);

        move_input(pairs, pair->from_input, pair->to_input);
    }
}

static GuiAttachment *find(const GuiTable *pairs, uint32_t from, uint32_t to, uint32_t *index_out)
{
    for (uint32_t index = 0; index < pairs->count; index++) {
        GuiAttachment *pair = pair_at(pairs, index);

        if (pair->from == from && pair->to == to) {
            *index_out = index;
            return pair;
        }
    }

    return NULL;
}

bool gui_attach_add(GuiTable *pairs, uint32_t from, uint32_t to)
{
    uint32_t index;
    GuiAttachment *pair = find(pairs, from, to, &index);

    if (pair == NULL) {
        pair = gui_table_add(pairs);
        if (pair == NULL) {
            return false;
        }
        pair->from = from;
        pair->to = to;
        join_again(pairs);
    }
    pair->count++;

    return true;
}

bool gui_attach_remove(GuiTable *pairs, uint32_t from, uint32_t to)
{
    uint32_t index;
    GuiAttachment *pair = find(pairs, from, to, &index);

    if (pair == NULL) {
        return false;
    }
    pair->count--;
    if (pair->count == 0) {
        gui_table_remove(pairs, index);
        join_again(pairs);
    }

    return true;
}

void gui_attach_forget(GuiTable *pairs, uint32_t tid)
{
    for (uint32_t index = pairs->count; index-- > 0;) {
        const GuiAttachment *pair = pair_at(pairs, index);

        if (pair->from == tid || pair->to == tid) {
            gui_table_remove(pairs, index);
        }
    }
    join_again(pairs);
}
