/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_prop.h"

#include "libk.h"

void gui_props_init(GuiProps *props)
{
    memset(props, 0, sizeof(*props));
}

/* The entry's index, or GUI_PROP_CAPACITY when there is none. */
static uint32_t find(const GuiProps *props, uint32_t hwnd, uint16_t atom)
{
    uint32_t index = 0;

    while (index < GUI_PROP_CAPACITY &&
           (props->entries[index].hwnd != hwnd || props->entries[index].atom != atom)) {
        index++;
    }

    return index;
}

bool gui_prop_set(GuiProps *props, uint32_t hwnd, uint16_t atom, uint32_t value, bool held,
                  bool *spare_out)
{
    *spare_out = false;
    if (hwnd == 0 || atom == 0) {
        return false;
    }

    uint32_t found = find(props, hwnd, atom);
    GuiProp *entry = found < GUI_PROP_CAPACITY ? &props->entries[found] : NULL;

    if (entry != NULL) {
        *spare_out = held && entry->held;
        entry->held = entry->held || held;
    }
    for (uint32_t index = 0; entry == NULL && index < GUI_PROP_CAPACITY; index++) {
        if (props->entries[index].hwnd == 0) {
            entry = &props->entries[index];
            entry->hwnd = hwnd;
            entry->atom = atom;
            entry->held = held;
        }
    }
    if (entry == NULL) {
        return false;
    }

    entry->value = value;

    return true;
}

bool gui_prop_get(const GuiProps *props, uint32_t hwnd, uint16_t atom, uint32_t *value_out)
{
    uint32_t found = hwnd != 0 ? find(props, hwnd, atom) : GUI_PROP_CAPACITY;

    if (found == GUI_PROP_CAPACITY) {
        return false;
    }

    *value_out = props->entries[found].value;

    return true;
}

bool gui_prop_remove(GuiProps *props, uint32_t hwnd, uint16_t atom, uint32_t *value_out,
                     bool *held_out)
{
    uint32_t found = hwnd != 0 ? find(props, hwnd, atom) : GUI_PROP_CAPACITY;

    *held_out = false;
    if (found == GUI_PROP_CAPACITY) {
        return false;
    }

    *value_out = props->entries[found].value;
    *held_out = props->entries[found].held;
    memset(&props->entries[found], 0, sizeof(props->entries[found]));

    return true;
}

bool gui_prop_next(const GuiProps *props, uint32_t hwnd, uint32_t *place, uint16_t *atom_out,
                   uint32_t *value_out)
{
    while (hwnd != 0 && *place < GUI_PROP_CAPACITY) {
        const GuiProp *entry = &props->entries[(*place)++];

        if (entry->hwnd == hwnd) {
            *atom_out = entry->atom;
            *value_out = entry->value;
            return true;
        }
    }

    return false;
}

void gui_props_release_window(GuiProps *props, uint32_t hwnd, void (*release)(uint16_t atom))
{
    for (uint32_t index = 0; index < GUI_PROP_CAPACITY; index++) {
        GuiProp *entry = &props->entries[index];

        if (entry->hwnd == hwnd) {
            if (entry->held && release != NULL) {
                release(entry->atom);
            }
            memset(entry, 0, sizeof(*entry));
        }
    }
}

uint32_t gui_props_count(const GuiProps *props)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < GUI_PROP_CAPACITY; index++) {
        if (props->entries[index].hwnd != 0) {
            count++;
        }
    }

    return count;
}
