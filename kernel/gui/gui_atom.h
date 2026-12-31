/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_ATOM_H_
#define _GUI_ATOM_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The names RegisterWindowMessageA gives numbers to: one table for the whole
 * machine, as every program that names a message gets the same number for
 * it, and apart from the class atoms, as Windows 95 keeps it (Q25NLS gave a
 * class's name a message number of its own). Names are matched without case
 * and never forgotten. Pure, so the host tests it.
 *
 * On Windows 95 a message's number was above the class atom made just before
 * it, the shell having named many messages first (Q25NLS class=higher); here
 * the numbers start 256 past the first class atom. Beyond that many names a
 * class's atom can be some message's number, as it can be there (Q121CLS both).
 */

#define GUI_ATOM_FIRST 0xC100U
#define GUI_ATOM_CAPACITY 128U
#define GUI_ATOM_NAME_SIZE 128U

typedef struct GuiAtomTable
{
    uint32_t count;
    char names[GUI_ATOM_CAPACITY][GUI_ATOM_NAME_SIZE];
} GuiAtomTable;

void gui_atom_init(GuiAtomTable *table);

/**
 * @brief The number a name has, given one now if it had none
 *
 * @return 0 for an empty name, one longer than the table keeps, or a full table
 */
uint16_t gui_atom_add(GuiAtomTable *table, const char *name);

/**
 * @brief The name a number was given, as it was first given, or NULL for a
 *        number the table never gave
 */
const char *gui_atom_name(const GuiAtomTable *table, uint32_t atom);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_ATOM_H_ */
