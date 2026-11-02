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
 * hangs on a window under a name, or under an integer atom. One table for
 * the machine, each entry naming its window, and every entry of a window
 * goes with it. Names are matched without case, as Windows 95 keeps them
 * as atoms. A string name and an integer atom never match each other here:
 * nothing gives a program the atom of a name (no GlobalAddAtomA yet).
 * Pure, so the host tests it.
 */

#define GUI_PROP_CAPACITY 128U
#define GUI_PROP_NAME_SIZE 64U

typedef struct GuiProp
{
    uint32_t hwnd;
    /* An integer atom, or 0 when the name is a string. */
    uint16_t atom;
    char name[GUI_PROP_NAME_SIZE];
    uint32_t value;
} GuiProp;

typedef struct GuiProps
{
    GuiProp entries[GUI_PROP_CAPACITY];
} GuiProps;

/* A property's name: a string, or with @p name NULL the integer atom. */
typedef struct GuiPropKey
{
    const char *name;
    uint16_t atom;
} GuiPropKey;

void gui_props_init(GuiProps *props);

/**
 * @brief Hang @p value on @p hwnd under @p key, replacing what was there
 *
 * @return false for an empty name (Q29BASE props), a name too long to keep,
 * atom 0, or a full table
 */
bool gui_prop_set(GuiProps *props, uint32_t hwnd, GuiPropKey key, uint32_t value);

/**
 * @brief The value under @p key, if @p hwnd has one
 */
bool gui_prop_get(const GuiProps *props, uint32_t hwnd, GuiPropKey key, uint32_t *value_out);

/**
 * @brief Take the value under @p key off @p hwnd
 */
bool gui_prop_remove(GuiProps *props, uint32_t hwnd, GuiPropKey key, uint32_t *value_out);

/**
 * @brief Forget every property of a window that is gone
 */
void gui_props_release_window(GuiProps *props, uint32_t hwnd);

/**
 * @brief How many properties are held, for the leak checks
 */
uint32_t gui_props_count(const GuiProps *props);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_PROP_H_ */
