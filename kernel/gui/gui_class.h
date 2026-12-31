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

#include "object_pool.h"

/*
 * Window classes. Windows 95 keeps a program's classes to its own process:
 * two processes may each register the same name, and a program cannot create a
 * window from its child's (Q08SCOPE). Names are compared ignoring ASCII case
 * (Q07HANDL). The system's own classes, BUTTON and STATIC, sit beside these
 * with no owner: every process can create their windows, and a class a
 * process registers under one of their names is the one it gets.
 *
 * Within a process a class belongs to the module that registered it, its
 * instance, unless it is CS_GLOBALCLASS: two DLLs of one process may each
 * register SysListView32 (Windows 95's COMCTL32, globally, and our COMDLG32,
 * for itself), and each module's windows are made from the class it means.
 *
 * The table grows with what programs register (ADR-826): one made with Visual
 * Basic has some forty classes from its start, and Windows 95 took 3,116 from
 * a program before it refused one (Q121CLS many). A class never moves, so a
 * pointer to one is good until the class goes. What bounds the table is the
 * atoms, for each name has one.
 */
#define GUI_CLASS_MOST 0x4000U
/* The classes there is always room for: the system's own and a small program's. */
#define GUI_CLASS_FIRST 32U
#define GUI_CLASS_NAME_SIZE 64U
/* The most class extra bytes kept, as for a window's (GUI_WINDOW_EXTRA_SIZE). */
#define GUI_CLASS_EXTRA_SIZE 40U

/* Atoms come from the range Windows gives string atoms. */
#define GUI_CLASS_ATOM_BASE 0xC000U
#define GUI_CLASS_ATOM_LAST 0xFFFFU

/* The owner of a system class. */
#define GUI_CLASS_SYSTEM 0U

/* CS_GLOBALCLASS: the class serves every module of its process. */
#define GUI_CLASS_GLOBAL 0x4000U

#define GUI_OBJECT_CLASS 1U

/*
 * What a class is looked for by. Each way has chains of its own through the
 * table, so that a search meets few classes however many there are.
 */
typedef enum
{
    GuiClassByName,
    GuiClassByAtom
} gui_class_way_t;
#define GUI_CLASS_WAYS 2U
#define GUI_CLASS_CHAINS 256U

typedef struct GuiClass
{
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
    /* The DC its windows share (CS_CLASSDC), from the first time that one wants it; 0 before. */
    uint32_t shared_dc;
    /*
     * A system class no program finds by its name or atom: the window system
     * makes its windows itself, and they answer to their class's name as any
     * window does (ADR-240: SHELL32's tree, which only COMCTL32 gives programs).
     */
    bool unnamed;
    /* The table's own: which object of the pool it is, and what follows it in its two chains. */
    ObjectPoolRef ref;
    struct GuiClass *next[GUI_CLASS_WAYS];
} GuiClass;

/* A part the table grows by: the classes that four frames hold with their slots. */
#define GUI_CLASS_PART_BYTES 0x4000U
#define GUI_CLASS_PART                                                                             \
    ((uint32_t) (GUI_CLASS_PART_BYTES / (sizeof(GuiClass) + sizeof(ObjectPoolSlot))))
#define GUI_CLASS_PARTS ((GUI_CLASS_MOST - GUI_CLASS_FIRST + GUI_CLASS_PART - 1U) / GUI_CLASS_PART)

typedef struct GuiClassTable
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_CLASS_FIRST];
    GuiClass storage[GUI_CLASS_FIRST];
    ObjectPoolPart parts[GUI_CLASS_PARTS];
    GuiClass *chains[GUI_CLASS_WAYS][GUI_CLASS_CHAINS];
    /* Where the search for a free atom begins: every one before it is some class's. */
    uint16_t free_atom;
} GuiClassTable;

/**
 * @brief Empty the table, which holds GUI_CLASS_FIRST classes until it is told where memory is
 */
void gui_classes_init(GuiClassTable *table);

/**
 * @brief Let the table grow, a part at a time, each given back once its last class goes
 *
 * @param room Gives a part its memory, 0 bytes taking it back (frame_table_room)
 */
void gui_classes_grow_by(GuiClassTable *table, object_pool_room_fn room, void *room_context);

/**
 * @brief Register a class under an atom of its own
 *
 * For a class whose atom is a number, as Windows 95's dialog class is #32770.
 * The atoms that names are given stay as they were (Q07HANDL).
 */
uint16_t gui_class_register_atom(GuiClassTable *table, uint32_t owner_pid, const char *name,
                                 const GuiClass *description, uint16_t atom);

/**
 * @brief Register a class for a process
 *
 * @param description Everything but the owner, name and atom, which are set
 * here; its style and instance say whose class it is
 * @return The class's atom, or 0 when the process already has that class (a
 * local one of that name and instance, or a global one of that name for a
 * global class), the name is empty or too long, or the table is full or finds
 * no memory to grow by
 */
uint16_t gui_class_register(GuiClassTable *table, uint32_t owner_pid, const char *name,
                            const GuiClass *description);

/**
 * @brief The class a module of the process means by that name, or NULL
 *
 * Its own local class first, then the process's global one, then the
 * system's; never a local class another of its modules registered.
 *
 * @param instance The module asking: CreateWindowExA's hInstance, a dialog's;
 *        with 0, only a global class or the system's is found
 */
const GuiClass *gui_class_find(const GuiClassTable *table, uint32_t owner_pid, const char *name,
                               uint32_t instance);

/**
 * @brief A system class by its name, an unnamed one too: for the window
 *        system's own windows, whatever classes the program registered
 */
const GuiClass *gui_class_find_system(const GuiClassTable *table, const char *name);

/**
 * @brief As gui_class_find, by the class's atom
 *
 * Names share their atom, so a window's class is found by its atom and the
 * instance of the class it was made from.
 */
const GuiClass *gui_class_find_atom(const GuiClassTable *table, uint32_t owner_pid, uint16_t atom,
                                    uint32_t instance);

/**
 * @brief The class with that atom and instance that the process itself
 * registered, to change, or else its first class with that atom, or NULL
 */
GuiClass *gui_class_owned(GuiClassTable *table, uint32_t owner_pid, uint16_t atom,
                          uint32_t instance);

/**
 * @brief The class of that name, or with no name of that atom, that the
 *        process itself registered and the module may take back: its own local
 *        one, or else the global one, whichever module registered that; never
 *        the system's
 */
const GuiClass *gui_class_registered(const GuiClassTable *table, uint32_t owner_pid,
                                     const char *name, uint16_t atom, uint32_t instance);

/**
 * @brief Forget one class, @p entry being gui_class_registered's answer
 */
void gui_class_forget(GuiClassTable *table, const GuiClass *entry);

/**
 * @brief Forget every class a process registered
 *
 * @return How many there were
 */
uint32_t gui_class_release_owner(GuiClassTable *table, uint32_t owner_pid);

/**
 * @brief The next class registered, from a cursor that starts at 0; or NULL
 *        after the last
 *
 * The one it gave last may be forgotten before the next is asked for.
 */
const GuiClass *gui_class_next(const GuiClassTable *table, uint32_t *cursor);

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
