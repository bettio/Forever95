/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_hot_key.h"

#include "gui_keyboard.h"

static GuiHotKey *numbered(GuiTable *keys, uint32_t hwnd, uint32_t tid, uint32_t id,
                           uint32_t *index_out)
{
    for (uint32_t index = 0; index < keys->count; index++) {
        GuiHotKey *key = gui_table_row(keys, index);

        if (key->hwnd == hwnd && key->tid == tid && key->id == id) {
            *index_out = index;
            return key;
        }
    }

    return NULL;
}

const GuiHotKey *gui_hot_key_find(const GuiTable *keys, uint32_t modifiers, uint32_t vk)
{
    for (uint32_t index = 0; index < keys->count; index++) {
        const GuiHotKey *key = gui_table_row(keys, index);

        if (key->modifiers == modifiers && key->vk == vk) {
            return key;
        }
    }

    return NULL;
}

bool gui_hot_key_register(GuiTable *keys, const GuiHotKey *key)
{
    uint32_t index;

    if (gui_hot_key_find(keys, key->modifiers, key->vk) != NULL) {
        return false;
    }

    GuiHotKey *row = numbered(keys, key->hwnd, key->tid, key->id, &index);

    if (row == NULL) {
        row = gui_table_add(keys);
    }
    if (row == NULL) {
        return false;
    }
    *row = *key;

    return true;
}

bool gui_hot_key_unregister(GuiTable *keys, uint32_t hwnd, uint32_t tid, uint32_t id)
{
    uint32_t index;

    if (numbered(keys, hwnd, tid, id, &index) == NULL) {
        return false;
    }
    gui_table_remove(keys, index);

    return true;
}

uint32_t gui_hot_key_modifiers(const uint8_t *key_state)
{
    static const struct
    {
        uint8_t vk;
        uint8_t modifier;
    } modifiers[] = {
        {VK_MENU, GUI_MOD_ALT}, {VK_CONTROL, GUI_MOD_CONTROL}, {VK_SHIFT, GUI_MOD_SHIFT},
        {VK_LWIN, GUI_MOD_WIN}, {VK_RWIN, GUI_MOD_WIN},
    };
    uint32_t held = 0;

    for (uint32_t index = 0; index < sizeof(modifiers) / sizeof(modifiers[0]); index++) {
        if ((key_state[modifiers[index].vk] & GUI_KEY_DOWN) != 0) {
            held |= modifiers[index].modifier;
        }
    }

    return held;
}

void gui_hot_key_forget_window(GuiTable *keys, uint32_t hwnd)
{
    for (uint32_t index = keys->count; index-- > 0;) {
        const GuiHotKey *key = gui_table_row(keys, index);

        if (key->hwnd == hwnd) {
            gui_table_remove(keys, index);
        }
    }
}

void gui_hot_key_forget_thread(GuiTable *keys, uint32_t tid)
{
    for (uint32_t index = keys->count; index-- > 0;) {
        const GuiHotKey *key = gui_table_row(keys, index);

        if (key->tid == tid) {
            gui_table_remove(keys, index);
        }
    }
}
