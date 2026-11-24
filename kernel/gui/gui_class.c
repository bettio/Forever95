/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_class.h"

#include <stddef.h>

#include "gui_atom.h"
#include "libk.h"

_Static_assert(GUI_CLASS_ATOM_BASE + GUI_CLASS_CAPACITY <= GUI_ATOM_FIRST,
               "class atoms stay below the registered messages' numbers");

static uint16_t atom_of(uint32_t slot)
{
    return (uint16_t) (GUI_CLASS_ATOM_BASE + slot);
}

static bool atom_held(const GuiClassTable *table, uint16_t atom)
{
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        if (table->classes[slot].used && table->classes[slot].atom == atom) {
            return true;
        }
    }

    return false;
}

/*
 * Atoms name strings: a name a program's class has already keeps its atom in
 * every process (Q08SCOPE: the child's W95T_Q08 got its parent's 0xC122). A
 * new name takes the first atom no class holds, so one registered again after
 * its class was released gets the same one, and two names never share one.
 * The system's classes keep theirs apart (PROVISIONAL).
 */
static uint16_t atom_for(const GuiClassTable *table, uint32_t owner_pid, const char *name)
{
    if (owner_pid != GUI_CLASS_SYSTEM) {
        for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
            const GuiClass *entry = &table->classes[slot];

            if (entry->used && entry->owner_pid != GUI_CLASS_SYSTEM &&
                libk_strcasecmp(entry->name, name) == 0) {
                return entry->atom;
            }
        }
    }

    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        if (!atom_held(table, atom_of(slot))) {
            return atom_of(slot);
        }
    }

    return 0;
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

        uint16_t atom = atom_for(table, owner_pid, name);

        *entry = *description;
        entry->used = true;
        entry->owner_pid = owner_pid;
        entry->atom = atom;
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
