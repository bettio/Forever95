/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_atom.h"

#include "codepage.h"
#include "libk.h"

void gui_atom_init(GuiAtomTable *table)
{
    memset(table, 0, sizeof(*table));
}

/* Case is folded as code page 1252 folds it, which is how CharUpperA does. */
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

uint16_t gui_atom_add(GuiAtomTable *table, const char *name)
{
    size_t length = strlen(name);

    if (length == 0 || length >= GUI_ATOM_NAME_SIZE) {
        return 0;
    }

    for (uint32_t index = 0; index < table->count; index++) {
        if (same_name(table->names[index], name)) {
            return (uint16_t) (GUI_ATOM_FIRST + index);
        }
    }

    if (table->count == GUI_ATOM_CAPACITY) {
        return 0;
    }
    memcpy(table->names[table->count], name, length + 1);

    return (uint16_t) (GUI_ATOM_FIRST + table->count++);
}

const char *gui_atom_name(const GuiAtomTable *table, uint32_t atom)
{
    if (atom < GUI_ATOM_FIRST || atom - GUI_ATOM_FIRST >= table->count) {
        return NULL;
    }

    return table->names[atom - GUI_ATOM_FIRST];
}
