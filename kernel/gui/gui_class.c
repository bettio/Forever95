/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_class.h"

#include <stddef.h>

#include "libk.h"

_Static_assert(GUI_CLASS_ATOM_LAST - GUI_CLASS_ATOM_BASE + 1U >= GUI_CLASS_MOST,
               "there is an atom for every class");

void gui_classes_init(GuiClassTable *table)
{
    object_pool_init(&table->pool, table->slots, table->storage, sizeof(GuiClass), GUI_CLASS_FIRST);
    memset(table->chains, 0, sizeof(table->chains));
    table->free_atom = GUI_CLASS_ATOM_BASE;
}

void gui_classes_grow_by(GuiClassTable *table, object_pool_room_fn room, void *room_context)
{
    memset(table->parts, 0, sizeof(table->parts));
    object_pool_grow_by(&table->pool, table->parts, GUI_CLASS_PART, GUI_CLASS_MOST, room,
                        room_context);
}

/* A class by its name, or, with no name, by its atom. */
typedef struct ClassKey
{
    const char *name;
    uint16_t atom;
} ClassKey;

static gui_class_way_t way_of(const ClassKey *key)
{
    return key->name != NULL ? GuiClassByName : GuiClassByAtom;
}

/*
 * The chain that the classes with the key are in, among others. The bit 0x20
 * is a letter's case, so a name has the same chain in any case; set in every
 * other character too, it only puts a few more names into one.
 */
static uint32_t chain_of(const ClassKey *key)
{
    uint32_t sum = key->atom;

    if (key->name != NULL) {
        sum = 0;
        for (const char *at = key->name; *at != '\0'; at++) {
            sum = 31U * sum + ((uint8_t) *at | 0x20U);
        }
    }

    return sum % GUI_CLASS_CHAINS;
}

static bool has_key(const GuiClass *entry, const ClassKey *key)
{
    return key->name != NULL ? libk_strcasecmp(entry->name, key->name) == 0
                             : entry->atom == key->atom;
}

static GuiClass *match_from(GuiClass *entry, const ClassKey *key)
{
    while (entry != NULL && !has_key(entry, key)) {
        entry = entry->next[way_of(key)];
    }

    return entry;
}

static GuiClass *first_match(const GuiClassTable *table, const ClassKey *key)
{
    return match_from(table->chains[way_of(key)][chain_of(key)], key);
}

static GuiClass *next_match(const GuiClass *entry, const ClassKey *key)
{
    return match_from(entry->next[way_of(key)], key);
}

/* Where a class is pointed at from in a chain; or, for NULL, where the next one goes. */
static GuiClass **link_to(GuiClassTable *table, const ClassKey *key, const GuiClass *entry)
{
    GuiClass **link = &table->chains[way_of(key)][chain_of(key)];

    while (*link != entry) {
        link = &(*link)->next[way_of(key)];
    }

    return link;
}

static bool atom_held(const GuiClassTable *table, uint16_t atom)
{
    ClassKey key = {.atom = atom};

    return first_match(table, &key) != NULL;
}

/*
 * Atoms name strings: a name a program's class has already keeps its atom in
 * every process (Q08SCOPE: the child's W95T_Q08 got its parent's 0xC122). A
 * new name takes the first atom no class holds, so one registered again after
 * its class was released gets the same one, and two names never share one.
 * The system's classes keep theirs apart, where on Windows 95 a program's
 * BUTTON has the atom of the system's (Q121CLS system).
 */
static uint16_t atom_for(GuiClassTable *table, uint32_t owner_pid, const char *name)
{
    ClassKey key = {.name = name};

    for (const GuiClass *entry = first_match(table, &key); entry != NULL;
         entry = next_match(entry, &key)) {
        if (owner_pid != GUI_CLASS_SYSTEM && entry->owner_pid != GUI_CLASS_SYSTEM) {
            return entry->atom;
        }
    }

    while (atom_held(table, table->free_atom)) {
        table->free_atom++;
    }

    return table->free_atom;
}

static bool is_global(const GuiClass *entry)
{
    return (entry->style & GUI_CLASS_GLOBAL) != 0;
}

/*
 * The module's own local class, then the process's global one; the system's
 * serve every module. A local class another module registered is not found
 * (Q100WORD m_by_dll, m_dll): Windows 95's COMCTL32 asks for each of its
 * classes before it registers it, and would leave out one it was told of.
 * An unnamed class is never found by its name, only by the atom its windows
 * carry.
 */
static const GuiClass *find_keyed(const GuiClassTable *table, uint32_t owner_pid,
                                  const ClassKey *key, uint32_t instance)
{
    const GuiClass *shared = NULL;

    for (const GuiClass *entry = first_match(table, key); entry != NULL;
         entry = next_match(entry, key)) {
        if (entry->owner_pid != owner_pid || (key->name != NULL && entry->unnamed)) {
            continue;
        }

        if (is_global(entry) || owner_pid == GUI_CLASS_SYSTEM) {
            shared = shared != NULL ? shared : entry;
        } else if (entry->instance == instance) {
            return entry;
        }
    }

    return shared;
}

/*
 * A class clashes with its module's own local class of that name, and a
 * global one with the process's global one too (Q121CLS pairs).
 */
static bool clashes(const GuiClassTable *table, uint32_t owner_pid, const char *name,
                    const GuiClass *description)
{
    ClassKey key = {.name = name};

    for (const GuiClass *entry = first_match(table, &key); entry != NULL;
         entry = next_match(entry, &key)) {
        if (entry->owner_pid == owner_pid &&
            (is_global(entry) ? is_global(description)
                              : entry->instance == description->instance)) {
            return true;
        }
    }

    return false;
}

/*
 * Under its name's atom where none is given. The class goes last in its
 * chains, so that a search meets the oldest first.
 */
static uint16_t add(GuiClassTable *table, uint32_t owner_pid, const char *name,
                    const GuiClass *description, uint16_t atom)
{
    size_t length = strlen(name);
    ObjectPoolRef ref;

    if (length == 0 || length >= GUI_CLASS_NAME_SIZE ||
        clashes(table, owner_pid, name, description)) {
        return 0;
    }

    GuiClass *entry = object_pool_alloc(&table->pool, GUI_OBJECT_CLASS, owner_pid, &ref);

    if (entry == NULL) {
        return 0;
    }

    ClassKey by_name = {.name = name};
    ClassKey by_atom = {.atom = atom != 0 ? atom : atom_for(table, owner_pid, name)};

    *entry = *description;
    entry->owner_pid = owner_pid;
    entry->atom = by_atom.atom;
    memcpy(entry->name, name, length + 1);
    entry->ref = ref;
    entry->next[GuiClassByName] = NULL;
    entry->next[GuiClassByAtom] = NULL;
    *link_to(table, &by_name, NULL) = entry;
    *link_to(table, &by_atom, NULL) = entry;

    return entry->atom;
}

uint16_t gui_class_register_atom(GuiClassTable *table, uint32_t owner_pid, const char *name,
                                 const GuiClass *description, uint16_t atom)
{
    return add(table, owner_pid, name, description, atom);
}

uint16_t gui_class_register(GuiClassTable *table, uint32_t owner_pid, const char *name,
                            const GuiClass *description)
{
    return add(table, owner_pid, name, description, 0);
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
    ClassKey key = {.name = name};
    const GuiClass *entry = first_match(table, &key);

    while (entry != NULL && entry->owner_pid != GUI_CLASS_SYSTEM) {
        entry = next_match(entry, &key);
    }

    return entry;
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
    ClassKey key = {.atom = atom};
    GuiClass *first = NULL;

    for (GuiClass *entry = first_match(table, &key); entry != NULL;
         entry = next_match(entry, &key)) {
        if (entry->owner_pid != owner_pid) {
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

    return owner_pid != GUI_CLASS_SYSTEM ? find_keyed(table, owner_pid, &key, instance) : NULL;
}

/*
 * A class about to go leaves its chains. Its atom may be free then, so the
 * next search for one begins no later than there.
 */
static void take_out(GuiClassTable *table, const GuiClass *entry)
{
    ClassKey by_name = {.name = entry->name};
    ClassKey by_atom = {.atom = entry->atom};

    *link_to(table, &by_name, entry) = entry->next[GuiClassByName];
    *link_to(table, &by_atom, entry) = entry->next[GuiClassByAtom];

    if (entry->atom >= GUI_CLASS_ATOM_BASE && entry->atom < table->free_atom) {
        table->free_atom = entry->atom;
    }
}

static void take_out_one(void *object, void *context)
{
    take_out(context, object);
}

void gui_class_forget(GuiClassTable *table, const GuiClass *entry)
{
    take_out(table, entry);
    (void) object_pool_free(&table->pool, entry->ref);
}

uint32_t gui_class_release_owner(GuiClassTable *table, uint32_t owner_pid)
{
    return object_pool_release_owner(&table->pool, owner_pid, take_out_one, table);
}

const GuiClass *gui_class_next(const GuiClassTable *table, uint32_t *cursor)
{
    return object_pool_next(&table->pool, GUI_OBJECT_CLASS, cursor);
}

uint32_t gui_class_live(const GuiClassTable *table)
{
    uint32_t live = 0;
    uint32_t cursor = 0;
    const GuiClass *entry;

    while ((entry = gui_class_next(table, &cursor)) != NULL) {
        live += entry->owner_pid != GUI_CLASS_SYSTEM ? 1U : 0U;
    }

    return live;
}
