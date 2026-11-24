/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_CLASS_H_
#define _GUI_CLASS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Window classes. Windows 95 keeps a program's classes to its own process:
 * two processes may each register the same name, and neither can create a
 * window from the other's (Q08SCOPE). Names are compared ignoring ASCII case
 * (Q07HANDL). The system's own classes, BUTTON and STATIC, sit beside these
 * with no owner: every process can create their windows, and a class a
 * process registers under one of their names is the one it gets.
 */
#define GUI_CLASS_CAPACITY 128U
#define GUI_CLASS_NAME_SIZE 64U
/* The most class extra bytes kept; a class asking for more has only these. */
#define GUI_CLASS_EXTRA_SIZE 32U

/* Atoms come from the range Windows gives string atoms, 0xC000 upwards. */
#define GUI_CLASS_ATOM_BASE 0xC000U

/* The owner of a system class. */
#define GUI_CLASS_SYSTEM 0U

typedef struct GuiClass
{
    bool used;
    uint32_t owner_pid;
    uint16_t atom;
    char name[GUI_CLASS_NAME_SIZE];
    /* WNDCLASSA's fields, as the program gave them: user addresses and handles. */
    uint32_t style;
    uint32_t wndproc;
    uint32_t instance;
    uint32_t cursor;
    uint32_t background;
    uint32_t icon;
    uint32_t icon_small;
    /* The small icon was made from the icon, for the class, and goes with it. */
    bool icon_small_made;
    /* lpszMenuName as the program gave it, and the name copied from it. */
    uint32_t menu_name;
    bool menu_by_id;
    bool has_menu_text;
    uint16_t menu_id;
    char menu_text[GUI_CLASS_NAME_SIZE];
    int32_t class_extra;
    int32_t window_extra;
    /* The class extra bytes, which SetClassLongA writes from index 0. */
    uint8_t extra[GUI_CLASS_EXTRA_SIZE];
} GuiClass;

typedef struct GuiClassTable
{
    GuiClass classes[GUI_CLASS_CAPACITY];
} GuiClassTable;

/**
 * @brief Register a class under an atom of its own, in the last free slot
 *
 * For a class whose atom is a number, as Windows 95's dialog class is
 * #32770, so the atoms the slots give programs' classes stay where they
 * were (Q07HANDL).
 */
uint16_t gui_class_register_atom(GuiClassTable *table, uint32_t owner_pid, const char *name,
                                 const GuiClass *description, uint16_t atom);

/**
 * @brief Register a class for a process
 *
 * @param description Everything but the owner, name and atom, which are set here
 * @return The class's atom, or 0 when the process already has a class of that
 * name, the name is empty or too long, or the table is full
 */
uint16_t gui_class_register(GuiClassTable *table, uint32_t owner_pid, const char *name,
                            const GuiClass *description);

/**
 * @brief The process's class of that name, or else the system's, or NULL
 */
const GuiClass *gui_class_find(const GuiClassTable *table, uint32_t owner_pid, const char *name);

/**
 * @brief The process's class with that atom, or else the system's, or NULL
 */
const GuiClass *gui_class_find_atom(const GuiClassTable *table, uint32_t owner_pid, uint16_t atom);

/**
 * @brief The class with that atom that the process itself registered, to change, or NULL
 */
GuiClass *gui_class_owned(GuiClassTable *table, uint32_t owner_pid, uint16_t atom);

/**
 * @brief Forget every class a process registered
 *
 * @return How many there were
 */
uint32_t gui_class_release_owner(GuiClassTable *table, uint32_t owner_pid);

/**
 * @brief How many classes are registered, by every process together
 *
 * The system's classes are not counted: they outlive every process.
 */
uint32_t gui_class_live(const GuiClassTable *table);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_CLASS_H_ */
