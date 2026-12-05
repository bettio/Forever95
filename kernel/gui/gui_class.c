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

/* A class by its name, or, with no name, by its atom. */
typedef struct ClassKey
{
    const char *name;
    uint16_t atom;
} ClassKey;

static bool is_global(const GuiClass *entry)
{
    return (entry->style & GUI_CLASS_GLOBAL) != 0;
}

/* An unnamed class is never found by its name, only by the atom its windows carry. */
static bool key_matches(const GuiClass *entry, const ClassKey *key)
{
    return key->name != NULL ? !entry->unnamed && libk_strcasecmp(entry->name, key->name) == 0
                             : entry->atom == key->atom;
}

/*
 * The module's own local class, then the process's global one, then a local
 * class another module registered. Windows 95's answer to a module that
 * registered no class of the name is not measured; finding the other
 * module's keeps every program that names another instance working as it
 * did when classes had no module (PROVISIONAL).
 */
static const GuiClass *find_keyed(const GuiClassTable *table, uint32_t owner_pid,
                                  const ClassKey *key, uint32_t instance)
{
    const GuiClass *global = NULL;
    const GuiClass *other = NULL;

    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        const GuiClass *entry = &table->classes[slot];

        if (!entry->used || entry->owner_pid != owner_pid || !key_matches(entry, key)) {
            continue;
        }

        if (is_global(entry)) {
            global = global != NULL ? global : entry;
        } else if (entry->instance == instance) {
            return entry;
        } else {
            other = other != NULL ? other : entry;
        }
    }

    return global != NULL ? global : other;
}

/*
 * A global class clashes with the process's global class of its name, a local
 * one with its local class of that name and module.
 */
static bool clashes(const GuiClassTable *table, uint32_t owner_pid, const char *name,
                    const GuiClass *description)
{
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        const GuiClass *entry = &table->classes[slot];

        if (!entry->used || entry->owner_pid != owner_pid ||
            libk_strcasecmp(entry->name, name) != 0 || is_global(entry) != is_global(description)) {
            continue;
        }

        if (is_global(entry) || entry->instance == description->instance) {
            return true;
        }
    }

    return false;
}

uint16_t gui_class_register_atom(GuiClassTable *table, uint32_t owner_pid, const char *name,
                                 const GuiClass *description, uint16_t atom)
{
    size_t length = strlen(name);

    if (length == 0 || length >= GUI_CLASS_NAME_SIZE ||
        clashes(table, owner_pid, name, description)) {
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
        clashes(table, owner_pid, name, description)) {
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

const GuiClass *gui_class_find(const GuiClassTable *table, uint32_t owner_pid, const char *name,
                               uint32_t instance)
{
    ClassKey key = {.name = name};
    const GuiClass *entry = find_keyed(table, owner_pid, &key, instance);

    return entry != NULL ? entry : find_keyed(table, GUI_CLASS_SYSTEM, &key, instance);
}

const GuiClass *gui_class_find_system(const GuiClassTable *table, const char *name)
{
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        const GuiClass *entry = &table->classes[slot];

        if (entry->used && entry->owner_pid == GUI_CLASS_SYSTEM &&
            libk_strcasecmp(entry->name, name) == 0) {
            return entry;
        }
    }

    return NULL;
}

const GuiClass *gui_class_find_atom(const GuiClassTable *table, uint32_t owner_pid, uint16_t atom,
                                    uint32_t instance)
{
    ClassKey key = {.atom = atom};
    const GuiClass *entry = find_keyed(table, owner_pid, &key, instance);

    return entry != NULL ? entry : find_keyed(table, GUI_CLASS_SYSTEM, &key, instance);
}

GuiClass *gui_class_owned(GuiClassTable *table, uint32_t owner_pid, uint16_t atom,
                          uint32_t instance)
{
    GuiClass *first = NULL;

    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        GuiClass *entry = &table->classes[slot];

        if (!entry->used || entry->owner_pid != owner_pid || entry->atom != atom) {
            continue;
        }

        if (entry->instance == instance) {
            return entry;
        }

        first = first != NULL ? first : entry;
    }

    return first;
}

const GuiClass *gui_class_registered(const GuiClassTable *table, uint32_t owner_pid,
                                     const char *name, uint16_t atom, uint32_t instance)
{
    ClassKey key = {name, atom};

    if (owner_pid == GUI_CLASS_SYSTEM) {
        return NULL;
    }
    for (uint32_t slot = 0; slot < GUI_CLASS_CAPACITY; slot++) {
        const GuiClass *entry = &table->classes[slot];

        if (entry->used && entry->owner_pid == owner_pid && entry->instance == instance &&
            key_matches(entry, &key)) {
            return entry;
        }
    }

    return NULL;
}

void gui_class_forget(GuiClassTable *table, const GuiClass *entry)
{
    uint32_t slot = (uint32_t) (entry - table->classes);

    if (slot < GUI_CLASS_CAPACITY) {
        memset(&table->classes[slot], 0, sizeof(table->classes[slot]));
    }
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
