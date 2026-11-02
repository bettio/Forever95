/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_class.h"

#include <stddef.h>

#include "libk.h"

/*
 * Each slot has its own atom, so a name registered again after its class was
 * released gets the same one. Windows 95 gives two processes' classes of one
 * name one atom, since atoms name strings; nothing measured depends on that,
 * and a slot's atom is simpler (PROVISIONAL, ADR-073).
 */
static uint16_t atom_of(uint32_t slot)
{
    return (uint16_t) (GUI_CLASS_ATOM_BASE + slot);
}

static const GuiClass *find_owned(const GuiClassTable *table, uint32_t owner_pid, const char *name)
{
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        const GuiClass *entry = &table->classes[slot];

        if (entry->used && entry->owner_pid == owner_pid &&
            libk_strcasecmp(entry->name, name) == 0) {
            return entry;
        }
    }

    return NULL;
}

static const GuiClass *find_owned_atom(const GuiClassTable *table, uint32_t owner_pid,
                                       uint16_t atom)
{
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        const GuiClass *entry = &table->classes[slot];

        if (entry->used && entry->owner_pid == owner_pid && entry->atom == atom) {
            return entry;
        }
    }

    return NULL;
}

uint16_t gui_class_register_atom(GuiClassTable *table, uint32_t owner_pid, const char *name,
                                 const GuiClass *description, uint16_t atom)
{
    size_t length = strlen(name);

    if (length == 0 || length >= GUI_CLASS_NAME_SIZE ||
        find_owned(table, owner_pid, name) != NULL) {
        return 0;
    }

    for (uint32_t slot = GUI_CLASS_CAPACITY; slot-- > 0;) {
        GuiClass *entry = &table->classes[slot];

        if (entry->used) {
            continue;
        }

        *entry = *description;
        entry->used = true;
        entry->owner_pid = owner_pid;
        entry->atom = atom;
        memcpy(entry->name, name, length + 1);

        return entry->atom;
    }

    return 0;
}

uint16_t gui_class_register(GuiClassTable *table, uint32_t owner_pid, const char *name,
                            const GuiClass *description)
{
    size_t length = strlen(name);

    if (length == 0 || length >= GUI_CLASS_NAME_SIZE ||
        find_owned(table, owner_pid, name) != NULL) {
        return 0;
    }

    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        GuiClass *entry = &table->classes[slot];

        if (entry->used) {
            continue;
        }

        *entry = *description;
        entry->used = true;
        entry->owner_pid = owner_pid;
        entry->atom = atom_of(slot);
        memcpy(entry->name, name, length + 1);

        return entry->atom;
    }

    return 0;
}

const GuiClass *gui_class_find(const GuiClassTable *table, uint32_t owner_pid, const char *name)
{
    const GuiClass *entry = find_owned(table, owner_pid, name);

    return entry != NULL ? entry : find_owned(table, GUI_CLASS_SYSTEM, name);
}

const GuiClass *gui_class_find_atom(const GuiClassTable *table, uint32_t owner_pid, uint16_t atom)
{
    const GuiClass *entry = find_owned_atom(table, owner_pid, atom);

    return entry != NULL ? entry : find_owned_atom(table, GUI_CLASS_SYSTEM, atom);
}

GuiClass *gui_class_owned(GuiClassTable *table, uint32_t owner_pid, uint16_t atom)
{
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        GuiClass *entry = &table->classes[slot];

        if (entry->used && entry->owner_pid == owner_pid && entry->atom == atom) {
            return entry;
        }
    }

    return NULL;
}

uint32_t gui_class_release_owner(GuiClassTable *table, uint32_t owner_pid)
{
    uint32_t released = 0;

    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        GuiClass *entry = &table->classes[slot];

        if (entry->used && entry->owner_pid == owner_pid) {
            memset(entry, 0, sizeof(*entry));
            released++;
        }
    }

    return released;
}

uint32_t gui_class_live(const GuiClassTable *table)
{
    uint32_t live = 0;

    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        live += table->classes[slot].used && table->classes[slot].owner_pid != GUI_CLASS_SYSTEM
                    ? 1U
                    : 0U;
    }

    return live;
}
