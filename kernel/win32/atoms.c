/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "atoms.h"

#include "codepage.h"
#include "libk.h"
#include "physmap.h"

static Atoms machine;

void atoms_init(Atoms *atoms, AtomEntry *entries, uint32_t capacity)
{
    memset(entries, 0, capacity * sizeof(entries[0]));
    atoms->entries = entries;
    atoms->capacity = capacity;
}

bool atoms_boot(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, ATOMS_CAPACITY * sizeof(AtomEntry), PHYS_FRAME_SIZE,
                                    &range) != PhysOk) {
        return false;
    }

    atoms_init(&machine, phys_to_virt(range.base), ATOMS_CAPACITY);

    return true;
}

Atoms *atoms_machine(void)
{
    return &machine;
}

bool atoms_integer(const char *name, uint16_t *atom_out)
{
    uint32_t value = 0;

    if (name[0] != '#' || name[1] == '\0') {
        return false;
    }

    for (const char *digit = name + 1; *digit != '\0'; digit++) {
        if (*digit < '0' || *digit > '9') {
            return false;
        }

        /* Past the range the value stops growing; it is refused either way. */
        if (value < ATOM_STRING_BASE) {
            value = value * 10U + (uint32_t) (*digit - '0');
        }
    }

    *atom_out = value < ATOM_STRING_BASE ? (uint16_t) value : 0U;

    return true;
}

/* Windows 95 matches atom names as its ANSI upper case does (PROVISIONAL beyond ASCII). */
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

static AtomEntry *entry_named(const Atoms *atoms, uint32_t owner, const char *name)
{
    for (uint32_t i = 0; i < atoms->capacity; i++) {
        AtomEntry *entry = &atoms->entries[i];

        if (entry->references != 0 && entry->owner == owner && same_name(entry->name, name)) {
            return entry;
        }
    }

    return NULL;
}

static uint16_t atom_of(const Atoms *atoms, const AtomEntry *entry)
{
    return (uint16_t) (ATOM_STRING_BASE + (uint32_t) (entry - atoms->entries));
}

static AtomEntry *entry_of(const Atoms *atoms, uint32_t owner, uint16_t atom)
{
    if (atom < ATOM_STRING_BASE || atom - ATOM_STRING_BASE >= atoms->capacity) {
        return NULL;
    }

    AtomEntry *entry = &atoms->entries[atom - ATOM_STRING_BASE];

    return entry->references != 0 && entry->owner == owner ? entry : NULL;
}

uint16_t atoms_add(Atoms *atoms, uint32_t owner, const char *name)
{
    uint16_t integer;
    size_t length = strlen(name);

    if (atoms_integer(name, &integer)) {
        return integer;
    }

    if (length >= ATOM_NAME_SIZE) {
        return 0;
    }

    AtomEntry *entry = entry_named(atoms, owner, name);

    if (entry != NULL) {
        entry->references++;
        return atom_of(atoms, entry);
    }

    for (uint32_t i = 0; i < atoms->capacity; i++) {
        entry = &atoms->entries[i];

        if (entry->references == 0) {
            entry->owner = owner;
            entry->references = 1;
            memcpy(entry->name, name, length + 1);

            return atom_of(atoms, entry);
        }
    }

    return 0;
}

uint16_t atoms_find(const Atoms *atoms, uint32_t owner, const char *name)
{
    uint16_t integer;

    if (atoms_integer(name, &integer)) {
        return integer;
    }

    const AtomEntry *entry = entry_named(atoms, owner, name);

    return entry != NULL ? atom_of(atoms, entry) : 0U;
}

bool atoms_delete(Atoms *atoms, uint32_t owner, uint16_t atom)
{
    if (atom != 0 && atom < ATOM_STRING_BASE) {
        return true;
    }

    AtomEntry *entry = entry_of(atoms, owner, atom);

    if (entry == NULL) {
        return false;
    }

    entry->references--;

    return true;
}

bool atoms_name(const Atoms *atoms, uint32_t owner, uint16_t atom, char name_out[ATOM_NAME_SIZE])
{
    if (atom != 0 && atom < ATOM_STRING_BASE) {
        char digits[6];
        uint32_t count = 0;
        uint32_t value = atom;

        do {
            digits[count++] = (char) ('0' + value % 10U);
            value /= 10U;
        } while (value != 0);

        name_out[0] = '#';
        for (uint32_t i = 0; i < count; i++) {
            name_out[1 + i] = digits[count - 1 - i];
        }
        name_out[1 + count] = '\0';

        return true;
    }

    const AtomEntry *entry = entry_of(atoms, owner, atom);

    if (entry == NULL) {
        return false;
    }

    memcpy(name_out, entry->name, ATOM_NAME_SIZE);

    return true;
}

void atoms_release_owner(Atoms *atoms, uint32_t owner)
{
    for (uint32_t i = 0; i < atoms->capacity; i++) {
        if (atoms->entries[i].owner == owner) {
            atoms->entries[i].references = 0;
        }
    }
}

uint32_t atoms_live(const Atoms *atoms, uint32_t owner)
{
    uint32_t live = 0;

    for (uint32_t i = 0; i < atoms->capacity; i++) {
        if (atoms->entries[i].references != 0 && atoms->entries[i].owner == owner) {
            live++;
        }
    }

    return live;
}

uint32_t atoms_local_live(const Atoms *atoms)
{
    uint32_t live = 0;

    for (uint32_t i = 0; i < atoms->capacity; i++) {
        if (atoms->entries[i].references != 0 && atoms->entries[i].owner != ATOMS_GLOBAL) {
            live++;
        }
    }

    return live;
}
