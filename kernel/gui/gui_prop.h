/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_PROP_H_
#define _GUI_PROP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Window properties (SetPropA, GetPropA, RemovePropA): a value a program
 * hangs on a window under an atom. A name is a global atom, as Win32 has it,
 * which the caller looks up or adds before it comes here, so a property set
 * by its name is found by its atom and the other way round, and names match
 * as atoms do, without case (COMCTL32 sets its subclass property by name and
 * reads it by atom). One table for the machine, each entry naming its
 * window, and every entry of a window goes with it. An entry made under a
 * name holds the reference the caller took on its atom, and says so when it
 * goes, for the caller to give back. Pure, so the host tests it.
 */

#define GUI_PROP_CAPACITY 128U

typedef struct GuiProp
{
    uint32_t hwnd;
    uint16_t atom;
    /* The entry holds a reference on its atom, taken when it was set by name. */
    bool held;
    uint32_t value;
} GuiProp;

typedef struct GuiProps
{
    GuiProp entries[GUI_PROP_CAPACITY];
} GuiProps;

void gui_props_init(GuiProps *props);

/**
 * @brief Hang @p value on @p hwnd under @p atom, replacing what was there
 *
 * @param held The caller took a reference on @p atom for this entry
 * @param[out] spare_out True when the entry held a reference already, so the
 * caller's is not kept and is its to give back
 * @return false for atom 0 or a full table; then nothing is kept either
 */
bool gui_prop_set(GuiProps *props, uint32_t hwnd, uint16_t atom, uint32_t value, bool held,
                  bool *spare_out);

/**
 * @brief The value under @p atom, if @p hwnd has one
 */
bool gui_prop_get(const GuiProps *props, uint32_t hwnd, uint16_t atom, uint32_t *value_out);

/**
 * @brief Take the value under @p atom off @p hwnd
 *
 * @param[out] held_out Whether the entry held a reference on the atom, now the caller's to give
 * back
 */
bool gui_prop_remove(GuiProps *props, uint32_t hwnd, uint16_t atom, uint32_t *value_out,
                     bool *held_out);

/**
 * @brief Walk the properties of @p hwnd, which may lose the one just told meanwhile
 *
 * @param[in,out] place Where the walk is: 0 before the first
 * @return false when there are no more
 */
bool gui_prop_next(const GuiProps *props, uint32_t hwnd, uint32_t *place, uint16_t *atom_out,
                   uint32_t *value_out);

/**
 * @brief Forget every property of a window that is gone
 *
 * @param release Called with each atom an entry held a reference on
 */
void gui_props_release_window(GuiProps *props, uint32_t hwnd, void (*release)(uint16_t atom));

/**
 * @brief How many properties are held, for the leak checks
 */
uint32_t gui_props_count(const GuiProps *props);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_PROP_H_ */
