/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_prop.h"

#include "codepage.h"
#include "libk.h"

void gui_props_init(GuiProps *props)
{
    memset(props, 0, sizeof(*props));
}

static bool same_name(const char *left, const char *right)
{
    for (;; left++, right++) {
        if (codepage_upper_1252((uint8_t) *left) != codepage_upper_1252((uint8_t) *right)) {
            return false;
        }
        if (*left == '\0') {
            return true;
        }
    }
}

static bool matches(const GuiProp *entry, uint32_t hwnd, GuiPropKey key)
{
    if (entry->hwnd != hwnd) {
        return false;
    }
    if (key.name == NULL) {
        return entry->atom == key.atom;
    }

    return entry->atom == 0 && same_name(entry->name, key.name);
}

/* The entry's index, or GUI_PROP_CAPACITY when there is none. */
static uint32_t find(const GuiProps *props, uint32_t hwnd, GuiPropKey key)
{
    uint32_t index = 0;

    while (index < GUI_PROP_CAPACITY &&
           (props->entries[index].hwnd == 0 || !matches(&props->entries[index], hwnd, key))) {
        index++;
    }

    return index;
}

bool gui_prop_set(GuiProps *props, uint32_t hwnd, GuiPropKey key, uint32_t value)
{
    if (hwnd == 0 || (key.name == NULL && key.atom == 0) ||
        (key.name != NULL && (key.name[0] == '\0' || strlen(key.name) >= GUI_PROP_NAME_SIZE))) {
        return false;
    }

    uint32_t found = find(props, hwnd, key);
    GuiProp *entry = found < GUI_PROP_CAPACITY ? &props->entries[found] : NULL;

    for (uint32_t index = 0; entry == NULL && index < GUI_PROP_CAPACITY; index++) {
        if (props->entries[index].hwnd == 0) {
            entry = &props->entries[index];
            memset(entry, 0, sizeof(*entry));
            entry->hwnd = hwnd;
            if (key.name == NULL) {
                entry->atom = key.atom;
            } else {
                memcpy(entry->name, key.name, strlen(key.name) + 1);
            }
        }
    }
    if (entry == NULL) {
        return false;
    }

    entry->value = value;

    return true;
}

bool gui_prop_get(const GuiProps *props, uint32_t hwnd, GuiPropKey key, uint32_t *value_out)
{
    uint32_t found = find(props, hwnd, key);

    if (found == GUI_PROP_CAPACITY) {
        return false;
    }

    *value_out = props->entries[found].value;

    return true;
}

bool gui_prop_remove(GuiProps *props, uint32_t hwnd, GuiPropKey key, uint32_t *value_out)
{
    uint32_t found = find(props, hwnd, key);

    if (found == GUI_PROP_CAPACITY) {
        return false;
    }

    *value_out = props->entries[found].value;
    memset(&props->entries[found], 0, sizeof(props->entries[found]));

    return true;
}

void gui_props_release_window(GuiProps *props, uint32_t hwnd)
{
    for (uint32_t index = 0; index < GUI_PROP_CAPACITY; index++) {
        if (props->entries[index].hwnd == hwnd) {
            memset(&props->entries[index], 0, sizeof(props->entries[index]));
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
