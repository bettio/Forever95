/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_class.h"
#include "gui_frame.h"
#include "gui_window.h"

#define PID_A 3U
#define PID_B 7U
#define TID_A 30U

#define WS_OVERLAPPEDWINDOW 0x00CF0000U

static GuiClassTable classes;
static GuiWindows windows;

static GuiClass describe(uint32_t wndproc)
{
    GuiClass entry;

    memset(&entry, 0, sizeof(entry));
    entry.wndproc = wndproc;
    entry.background = 6;

    return entry;
}

/* A process's classes are its own, and names ignore case (Q07HANDL, Q08SCOPE). */
static void test_class_scope(void)
{
    GuiClass entry = describe(0x401000);

    gui_classes_init(&classes);

    uint16_t atom = gui_class_register(&classes, PID_A, "W95T_U09", &entry);

    host_expect("a class registers", atom >= GUI_CLASS_ATOM_BASE);
    host_expect_u32("twice is refused", gui_class_register(&classes, PID_A, "W95T_U09", &entry), 0);
    host_expect_u32("in another case too", gui_class_register(&classes, PID_A, "w95t_u09", &entry),
                    0);
    host_expect_u32("another process may use the name, and gets its atom (Q08SCOPE)",
                    gui_class_register(&classes, PID_B, "W95T_U09", &entry), atom);

    uint16_t own = gui_class_register(&classes, PID_B, "W95T_U09C", &entry);

    host_expect_u32("a new name gets the first atom no class holds", own, atom + 1U);

    const GuiClass *found = gui_class_find(&classes, PID_A, "w95T_u09", 0);

    host_expect("found in any case", found != NULL && found->wndproc == 0x401000 &&
                                         found->owner_pid == PID_A && found->atom == atom);
    host_expect("by its atom", gui_class_find_atom(&classes, PID_A, atom, 0) == found);
    host_expect("not by another process's atom",
                gui_class_find_atom(&classes, PID_A, own, 0) == NULL);
    host_expect("a name nobody registered", gui_class_find(&classes, PID_A, "OTHER", 0) == NULL);
    host_expect_u32("an empty name is refused", gui_class_register(&classes, PID_A, "", &entry), 0);

    host_expect_u32("three live", gui_class_live(&classes), 3);
    host_expect_u32("the process's one goes", gui_class_release_owner(&classes, PID_A), 1);
    host_expect("and only it", gui_class_find(&classes, PID_A, "W95T_U09", 0) == NULL &&
                                   gui_class_find(&classes, PID_B, "W95T_U09", 0) != NULL);
    host_expect_u32("a new name never takes an atom a live class holds",
                    gui_class_register(&classes, PID_A, "OTHER", &entry), atom + 2U);
    host_expect_u32("the name is free again, with the atom it still has",
                    gui_class_register(&classes, PID_A, "W95T_U09", &entry), atom);
}

/* The system's classes serve every process, unless one registers the name itself. */
static void test_system_classes(void)
{
    GuiClass system = describe(0xBFF60100);
    GuiClass own = describe(0x401000);

    gui_classes_init(&classes);

    uint16_t button = gui_class_register(&classes, GUI_CLASS_SYSTEM, "BUTTON", &system);

    host_expect("the system registers BUTTON", button != 0);
    host_expect("any process finds it, in any case",
                gui_class_find(&classes, PID_A, "button", 0) != NULL &&
                    gui_class_find(&classes, PID_B, "Button", 0)->wndproc == 0xBFF60100);
    host_expect("by its atom too", gui_class_find_atom(&classes, PID_A, button, 0) != NULL);
    host_expect_u32("it is not a process's", gui_class_live(&classes), 0);

    host_expect("a process may register the name",
                gui_class_register(&classes, PID_A, "BUTTON", &own) != 0);
    host_expect("and gets its own",
                gui_class_find(&classes, PID_A, "BUTTON", 0)->wndproc == 0x401000);
    host_expect("while others keep the system's",
                gui_class_find(&classes, PID_B, "BUTTON", 0)->wndproc == 0xBFF60100);

    gui_class_release_owner(&classes, PID_A);
    host_expect("the system's outlives the process",
                gui_class_find(&classes, PID_A, "BUTTON", 0)->wndproc == 0xBFF60100);
}

/*
 * SHELL32's tree is a system class no program finds (ADR-240): not by its
 * name, nor its atom given to CreateWindowExA, while COMCTL32's global
 * SysTreeView32 is found as any program's class is, under an atom of its own.
 */
static void test_unnamed_class(void)
{
    GuiClass system = describe(0xBFF60160);
    GuiClass comctl32 = describe(0x40712345);

    gui_classes_init(&classes);
    system.unnamed = true;
    comctl32.style = GUI_CLASS_GLOBAL;
    comctl32.instance = 0x40700000;

    uint16_t tree =
        gui_class_register_atom(&classes, GUI_CLASS_SYSTEM, "SysTreeView32", &system, 0x0089);

    host_expect_u32("the system registers it at its atom", tree, 0x0089);
    host_expect("no process finds it by name",
                gui_class_find(&classes, PID_A, "SysTreeView32", 0) == NULL);
    host_expect("its windows find it by their atom",
                gui_class_find_atom(&classes, PID_A, tree, 0) != NULL);
    host_expect("the window system finds it by name",
                gui_class_find_system(&classes, "systreeview32") != NULL &&
                    gui_class_find_system(&classes, "systreeview32")->wndproc == 0xBFF60160);

    uint16_t global = gui_class_register(&classes, PID_A, "SysTreeView32", &comctl32);

    host_expect("COMCTL32's registers beside it", global != 0 && global != tree);
    host_expect("and is the one the process finds by name",
                gui_class_find(&classes, PID_A, "SysTreeView32", 0) != NULL &&
                    gui_class_find(&classes, PID_A, "SysTreeView32", 0)->wndproc == 0x40712345);
    host_expect("while the window system keeps its own",
                gui_class_find_system(&classes, "SysTreeView32")->wndproc == 0xBFF60160);
}

/*
 * Within a process a local class is its module's: COMDLG32 and the program
 * may each register SysListView32, beside COMCTL32's global one.
 */
static void test_class_modules(void)
{
    GuiClass program = describe(0x401000);
    GuiClass comdlg32 = describe(0x7FE91000);
    GuiClass comctl32 = describe(0xBF701000);

    program.instance = 0x00400000;
    comdlg32.instance = 0x7FE90000;
    comctl32.instance = 0xBF700000;
    comctl32.style = GUI_CLASS_GLOBAL;

    gui_classes_init(&classes);

    uint16_t atom = gui_class_register(&classes, PID_A, "SysListView32", &program);

    host_expect("the program's class registers", atom != 0);
    host_expect_u32("a DLL of the process registers the name for itself, under the same atom",
                    gui_class_register(&classes, PID_A, "SYSLISTVIEW32", &comdlg32), atom);
    host_expect_u32("the same module twice is refused",
                    gui_class_register(&classes, PID_A, "SysListView32", &comdlg32), 0);
    host_expect_u32("a global class of the name registers beside them",
                    gui_class_register(&classes, PID_A, "SysListView32", &comctl32), atom);
    GuiClass second_global = comctl32;

    second_global.instance = 0x20000000;
    host_expect_u32("a second global one is refused, whatever its module",
                    gui_class_register(&classes, PID_A, "SysListView32", &second_global), 0);

    GuiClass own_global = comdlg32;
    GuiClass own_local = comctl32;

    own_global.style = GUI_CLASS_GLOBAL;
    own_local.style = 0;
    host_expect_u32("the global one's module registers a local one beside it",
                    gui_class_register(&classes, PID_A, "SysListView32", &own_local), atom);
    gui_class_forget(&classes,
                     gui_class_registered(&classes, PID_A, "SysListView32", 0, own_local.instance));

    host_expect("each module finds its own",
                gui_class_find(&classes, PID_A, "syslistview32", 0x00400000)->wndproc == 0x401000 &&
                    gui_class_find(&classes, PID_A, "SysListView32", 0x7FE90000)->wndproc ==
                        0x7FE91000);
    host_expect("by the atom too",
                gui_class_find_atom(&classes, PID_A, atom, 0x7FE90000)->wndproc == 0x7FE91000);
    host_expect("another module gets the global one",
                gui_class_find(&classes, PID_A, "SysListView32", 0x10000000)->wndproc ==
                    0xBF701000);
    host_expect("a class to change is the module's",
                gui_class_owned(&classes, PID_A, atom, 0x7FE90000)->wndproc == 0x7FE91000);
    host_expect("  or, for a module that has none, the one registered first",
                gui_class_owned(&classes, PID_A, atom, 0x10000000)->wndproc == 0x401000);
    host_expect("not another process's",
                gui_class_find(&classes, PID_B, "SysListView32", 0x00400000) == NULL);

    gui_classes_init(&classes);
    (void) gui_class_register(&classes, PID_A, "SysListView32", &comdlg32);
    host_expect_u32("a module that has its own is refused a global one",
                    gui_class_register(&classes, PID_A, "SysListView32", &own_global), 0);
    host_expect("with no global one, another module finds nothing",
                gui_class_find(&classes, PID_A, "SysListView32", 0x00400000) == NULL &&
                    gui_class_find(&classes, PID_A, "SysListView32", 0) == NULL &&
                    gui_class_find_atom(&classes, PID_A, atom, 0x00400000) == NULL);
}

/*
 * UnregisterClassA's class: the process's own, from the module named, by its
 * name in any case or its atom, or else a global one from any module; never
 * another module's local one, another process's or the system's. Once
 * forgotten, its slot and atom are free again.
 */
static void test_class_forget(void)
{
    GuiClass program = describe(0x401000);
    GuiClass dll = describe(0x7FB01000);
    GuiClass system = describe(0xBFF61000);

    program.instance = 0x00400000;
    dll.instance = 0x7FB00000;
    gui_classes_init(&classes);

    uint16_t atom = gui_class_register(&classes, PID_A, "RICHEDIT", &dll);

    (void) gui_class_register(&classes, PID_A, "RICHEDIT", &program);
    (void) gui_class_register(&classes, GUI_CLASS_SYSTEM, "BUTTON", &system);

    const GuiClass *found = gui_class_registered(&classes, PID_A, "richedit", 0, 0x7FB00000);

    host_expect("the module's own, by its name in another case",
                found != NULL && found->wndproc == 0x7FB01000);
    host_expect("by its atom too",
                gui_class_registered(&classes, PID_A, NULL, atom, 0x7FB00000) == found);
    host_expect("not from another module",
                gui_class_registered(&classes, PID_A, "RICHEDIT", 0, 0x10000000) == NULL);
    host_expect("not another process's",
                gui_class_registered(&classes, PID_B, "RICHEDIT", 0, 0x7FB00000) == NULL);
    host_expect("never the system's",
                gui_class_registered(&classes, PID_A, "BUTTON", 0, 0xBFF60000) == NULL &&
                    gui_class_registered(&classes, GUI_CLASS_SYSTEM, "BUTTON", 0, 0) == NULL);

    gui_class_forget(&classes, found);
    host_expect("forgotten, the module's is gone",
                gui_class_registered(&classes, PID_A, "RICHEDIT", 0, 0x7FB00000) == NULL);
    host_expect("and the program's stays",
                gui_class_find(&classes, PID_A, "RICHEDIT", 0x00400000)->wndproc == 0x401000);
    host_expect_u32("the module registers it again, under the same atom",
                    gui_class_register(&classes, PID_A, "RICHEDIT", &dll), atom);

    GuiClass global = describe(0xBF701000);

    global.instance = 0xBF700000;
    global.style = GUI_CLASS_GLOBAL;
    (void) gui_class_register(&classes, PID_A, "SysTabControl32", &global);
    found = gui_class_registered(&classes, PID_A, "SysTabControl32", 0, 0x00400000);
    host_expect("a global one, from any module", found != NULL && found->wndproc == 0xBF701000);

    uint16_t next = gui_class_register(&classes, PID_A, "NEXT", &program);

    (void) gui_class_register_atom(&classes, PID_A, "NUMBERED", &program, 0x0089);
    gui_class_forget(&classes, gui_class_registered(&classes, PID_A, NULL, 0x0089, 0x00400000));
    host_expect_u32("a number that was no name's atom is none afterwards either",
                    gui_class_register(&classes, PID_A, "AFTER", &program), next + 1U);
}

/* Memory for the parts the table of classes grows by, counted. */
static uint32_t class_rooms;

static void *class_room(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    (void) old_bytes;
    (void) context;
    if (bytes == 0) {
        free(old);
        class_rooms--;
        return NULL;
    }
    host_expect("a part is a few frames", bytes <= GUI_CLASS_PART_BYTES);
    *size_out = GUI_CLASS_PART_BYTES;
    class_rooms++;

    return calloc(1, GUI_CLASS_PART_BYTES);
}

static uint16_t register_numbered(uint32_t owner_pid, const char *form, uint32_t number)
{
    GuiClass entry = describe(0x400000 + number);
    char name[16];

    (void) snprintf(name, sizeof(name), form, number);

    return gui_class_register(&classes, owner_pid, name, &entry);
}

static const GuiClass *find_numbered(uint32_t owner_pid, uint32_t number)
{
    char name[16];

    (void) snprintf(name, sizeof(name), "CLASS%05u", number);

    return gui_class_find(&classes, owner_pid, name, 0);
}

/*
 * As many classes as programs register, where there is memory: each found by
 * its name and by its atom, a name's atom one for all of them and no other
 * name's, and none moved by those that come after it. What one program leaves
 * is given back, and nothing of another's with it.
 */
static void test_class_many(void)
{
    enum
    {
        Many = 4000,
        Shared = 1000
    };

    gui_classes_init(&classes);
    for (uint32_t number = 0; number < GUI_CLASS_FIRST; number++) {
        host_expect("room for the first", register_numbered(PID_A, "Class%05u", number) != 0);
    }
    host_expect_u32("with no memory to grow by, no more",
                    register_numbered(PID_A, "Class%05u", GUI_CLASS_FIRST), 0);
    host_expect_u32("all of them go", gui_class_release_owner(&classes, PID_A), GUI_CLASS_FIRST);

    gui_classes_init(&classes);
    gui_classes_grow_by(&classes, class_room, NULL);
    class_rooms = 0;
    for (uint32_t number = 0; number < Many; number++) {
        host_expect_u32("a class more, with the first atom that no class holds",
                        register_numbered(PID_A, "Class%05u", number),
                        GUI_CLASS_ATOM_BASE + number);
    }

    const GuiClass *first = find_numbered(PID_A, 0);

    for (uint32_t number = 0; number < Shared; number++) {
        host_expect_u32("another program's of that name, with its atom",
                        register_numbered(PID_B, "claSS%05u", number),
                        GUI_CLASS_ATOM_BASE + number);
    }
    host_expect_u32("all are held", gui_class_live(&classes), Many + Shared);
    host_expect_u32("  in as few parts as hold them", class_rooms,
                    (Many + Shared - GUI_CLASS_FIRST + GUI_CLASS_PART - 1U) / GUI_CLASS_PART);
    host_expect("  and none has moved", find_numbered(PID_A, 0) == first);
    for (uint32_t number = 0; number < Many; number++) {
        const GuiClass *found = find_numbered(PID_A, number);

        host_expect("found by its name", found != NULL && found->owner_pid == PID_A &&
                                             found->wndproc == 0x400000 + number);
        host_expect("  and by its atom",
                    gui_class_find_atom(&classes, PID_A, (uint16_t) (GUI_CLASS_ATOM_BASE + number),
                                        0) == found);
        host_expect("  the other program's own, or none",
                    number < Shared ? find_numbered(PID_B, number) != NULL &&
                                          find_numbered(PID_B, number)->owner_pid == PID_B
                                    : find_numbered(PID_B, number) == NULL);
    }

    for (uint32_t number = 0; number < Many; number += 3U) {
        gui_class_forget(&classes, find_numbered(PID_A, number));
    }
    for (uint32_t number = 0; number < Many; number++) {
        host_expect("forgotten, and no other",
                    (find_numbered(PID_A, number) == NULL) == (number % 3U == 0));
    }
    host_expect_u32("a new name gets the first atom that no program has any more",
                    register_numbered(PID_A, "New%05u", 0), GUI_CLASS_ATOM_BASE + 1002U);
    host_expect_u32("  the next one the next", register_numbered(PID_A, "New%05u", 1),
                    GUI_CLASS_ATOM_BASE + 1005U);
    host_expect_u32("a name the other program has kept its atom",
                    register_numbered(PID_A, "Class%05u", 300), GUI_CLASS_ATOM_BASE + 300U);

    host_expect_u32("a program's end takes its classes", gui_class_release_owner(&classes, PID_A),
                    Many - (Many + 2U) / 3U + 3U);
    host_expect("  and no other's",
                gui_class_live(&classes) == Shared && find_numbered(PID_B, Shared - 1U) != NULL);
    host_expect_u32("the other's end", gui_class_release_owner(&classes, PID_B), Shared);
    host_expect_u32("  leaves no memory", class_rooms, 0);
    host_expect_u32("  and every atom free", register_numbered(PID_A, "New%05u", 2),
                    GUI_CLASS_ATOM_BASE);
    (void) gui_class_release_owner(&classes, PID_A);
}

/* The most there can be, each with an atom of its own, and one more. */
static void test_class_full(void)
{
    uint32_t held = 0;
    uint16_t last = 0;

    gui_classes_init(&classes);
    gui_classes_grow_by(&classes, class_room, NULL);
    for (uint16_t atom = 0; (atom = register_numbered(PID_A, "Class%05u", held)) != 0; held++) {
        last = atom;
    }
    host_expect_u32("the table fills", held, GUI_CLASS_MOST);
    host_expect_u32("  and the atoms with it", last, GUI_CLASS_ATOM_LAST);
    gui_class_forget(&classes, find_numbered(PID_A, 77));
    host_expect_u32("one goes, and a new name has its place and its atom",
                    register_numbered(PID_A, "New%05u", 0), GUI_CLASS_ATOM_BASE + 77U);
    (void) gui_class_release_owner(&classes, PID_A);
}

/* An HWND is never 0, never a multiple of 4, and names nothing once destroyed. */
static void test_window_handles(void)
{
    gui_windows_init(&windows);

    GuiWindow *first = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *second = gui_window_create(&windows, PID_A, TID_A);

    host_expect("two windows", first != NULL && second != NULL);
    host_expect("distinct handles", first->hwnd != second->hwnd);
    host_expect("tagged apart from KERNEL32 handles",
                (first->hwnd & 3U) == 2U && (second->hwnd & 3U) == 2U);
    host_expect("owned", first->owner_pid == PID_A && first->owner_tid == TID_A);
    host_expect("a new window goes on top", gui_window_at_depth(&windows, 0) == second &&
                                                gui_window_depth(&windows, first) == 1);
    host_expect("found by handle", gui_window_find(&windows, first->hwnd) == first);

    uint32_t stale = first->hwnd;

    host_expect("destroyed", gui_window_free(&windows, stale));
    host_expect("a destroyed handle names nothing", gui_window_find(&windows, stale) == NULL);
    host_expect("nor can it be destroyed twice", !gui_window_free(&windows, stale));

    GuiWindow *third = gui_window_create(&windows, PID_A, TID_A);

    host_expect("a new window never takes the old handle", third != NULL && third->hwnd != stale);
    host_expect("0 names nothing", gui_window_find(&windows, 0) == NULL);
    host_expect("a KERNEL32-shaped handle names nothing", gui_window_find(&windows, 0x104) == NULL);
    host_expect("nor does a slot past the end",
                gui_window_find(&windows,
                                0x280U + (4U * (GUI_WINDOW_CAPACITY + GUI_WINDOW_BAND_GAP)) + 2U) ==
                    NULL);
    host_expect("nor a small number a message argument might hold",
                gui_window_find(&windows, 2) == NULL && gui_window_find(&windows, 6) == NULL);
    host_expect("the first handle is Windows 95 sized", second->hwnd >= 0x282U);
}

/*
 * Slots are reused oldest first, so only a table's worth of windows later is
 * the first slot handed out again. Then its new window is found by its own
 * handle, and the old handle, which differs only in the generation, by
 * nothing.
 */
static void test_slot_reuse(void)
{
    gui_windows_init(&windows);

    GuiWindow *first = gui_window_create(&windows, PID_A, TID_A);
    uint32_t stale = first->hwnd;
    GuiWindow *reused = NULL;

    gui_window_free(&windows, stale);
    for (uint32_t index = 0; index < GUI_WINDOW_CAPACITY; index++) {
        GuiWindow *window = gui_window_create(&windows, PID_A, TID_A);

        if (window == first) {
            reused = window;
        }
    }

    host_expect("the first slot came back", reused != NULL);
    if (reused == NULL) {
        return;
    }
    host_expect("with a new handle in the same place",
                reused->hwnd != stale && (reused->hwnd & 0xFFFFU) == (stale & 0xFFFFU));
    host_expect("which finds it", gui_window_find(&windows, reused->hwnd) == reused);
    host_expect("while the old handle finds nothing", gui_window_find(&windows, stale) == NULL);
}

/*
 * A list names its windows only while they are the ones it was made before:
 * one destroyed names nothing, and so does a window made later in its slot,
 * while those left alone are found again.
 */
static void test_window_list(void)
{
    GuiWindowList list;

    gui_windows_init(&windows);

    GuiWindow *kept = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *gone = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *replaced = gui_window_create(&windows, PID_A, TID_A);
    uint32_t kept_hwnd = kept->hwnd;
    uint32_t replaced_slot_hwnd = replaced->hwnd;

    gui_window_list_start(&windows, &list);
    gui_window_list_add(&windows, &list, kept);
    gui_window_list_add(&windows, &list, gone);
    gui_window_list_add(&windows, &list, replaced);
    host_expect("a list holds what was added", list.count == 3);

    gui_window_free(&windows, gone->hwnd);
    host_expect("a destroyed one is not", gui_window_list_at(&windows, &list, 1) == NULL &&
                                              gui_window_list_hwnd(&windows, &list, 1) == 0);
    gui_window_free(&windows, replaced_slot_hwnd);

    GuiWindow *later = NULL;

    /* The pool hands slots out first in, first out: cycle it back to the freed ones. */
    for (uint32_t index = 0; index < GUI_WINDOW_CAPACITY && later != replaced; index++) {
        later = gui_window_create(&windows, PID_B, TID_A);
    }

    host_expect("the kept window is found", gui_window_list_at(&windows, &list, 0) == kept);
    host_expect("by its handle too", gui_window_list_hwnd(&windows, &list, 0) == kept_hwnd);
    host_expect("nor one made later in a listed slot",
                later == replaced && gui_window_list_at(&windows, &list, 2) == NULL);
    host_expect("nor past the end", gui_window_list_at(&windows, &list, 3) == NULL);

    GuiWindowList full;

    gui_window_list_start(&windows, &full);
    for (uint32_t index = 0; index <= GUI_WINDOW_CAPACITY; index++) {
        gui_window_list_add(&windows, &full, kept);
    }
    host_expect("a list stops at the table's size", full.count == GUI_WINDOW_CAPACITY);
}

/*
 * A full table's HWNDs: the first 200 slots keep the values they had, the
 * rest step over the part region WM_NCPAINT names and the stock objects,
 * whose values are Windows 95's (0x5A2, and 0x5AE to 0x5F2), and every one
 * finds its window. Those values name no window.
 */
static void test_window_bands(void)
{
    bool apart = true;
    bool found = true;
    bool kept = true;

    gui_windows_init(&windows);
    for (uint32_t index = 0; index < GUI_WINDOW_CAPACITY; index++) {
        GuiWindow *made = gui_window_create(&windows, PID_A, TID_A);

        if (made == NULL) {
            host_expect("every slot is made", false);
            return;
        }

        uint32_t low = made->hwnd & 0xFFFFU;

        if (low >= 0x5A2U && low <= 0x5F2U) {
            apart = false;
        }
        if (index < 200U && low != 0x282U + 4U * index) {
            kept = false;
        }
        if (gui_window_find(&windows, made->hwnd) != made) {
            found = false;
        }
    }
    host_expect("the first 200 keep their HWNDs", kept);
    host_expect("none takes a stock object's value", apart);
    host_expect("each finds its window", found);
    host_expect("the table is full", gui_window_create(&windows, PID_A, TID_A) == NULL);
    host_expect("a stock object's value names no window",
                gui_window_find(&windows, 0x5AEU) == NULL &&
                    gui_window_find(&windows, 0x5A2U) == NULL);
}

static void test_window_owners(void)
{
    uint32_t cursor = 0;
    uint32_t seen = 0;

    gui_windows_init(&windows);

    for (uint32_t index = 0; index < GUI_WINDOW_CAPACITY; index++) {
        gui_window_create(&windows, index % 2 == 0 ? PID_A : PID_B, TID_A);
    }

    host_expect("the table fills, then refuses",
                gui_window_live(&windows) == GUI_WINDOW_CAPACITY &&
                    gui_window_create(&windows, PID_A, TID_A) == NULL);

    while (gui_window_next(&windows, &cursor) != NULL) {
        seen++;
    }
    host_expect_u32("every window is visited once", seen, GUI_WINDOW_CAPACITY);

    host_expect_u32("a process's windows go with it", gui_window_release_owner(&windows, PID_A),
                    GUI_WINDOW_CAPACITY / 2);
    cursor = 0;
    for (GuiWindow *window = gui_window_next(&windows, &cursor); window != NULL;
         window = gui_window_next(&windows, &cursor)) {
        host_expect("only the other process's are left", window->owner_pid == PID_B);
    }
}

static GuiWindow *shown(uint32_t pid, RECT rect)
{
    GuiWindow *window = gui_window_create(&windows, pid, TID_A);

    window->window = rect;
    window->visible = true;

    return window;
}

/* One stacking order for every process: raising, destroying and exiting move it. */
static void test_stacking(void)
{
    gui_windows_init(&windows);

    GuiWindow *a = shown(PID_A, (RECT) {40, 40, 360, 280});
    GuiWindow *b = shown(PID_B, (RECT) {200, 120, 520, 360});
    GuiWindow *c = shown(PID_A, (RECT) {0, 0, 10, 10});

    host_expect("newest on top", gui_window_at_depth(&windows, 0) == c &&
                                     gui_window_at_depth(&windows, 1) == b &&
                                     gui_window_at_depth(&windows, 2) == a &&
                                     gui_window_at_depth(&windows, 3) == NULL);

    gui_window_raise(&windows, a);
    host_expect("raised to the top", gui_window_at_depth(&windows, 0) == a &&
                                         gui_window_at_depth(&windows, 1) == c &&
                                         gui_window_at_depth(&windows, 2) == b);

    gui_window_lower(&windows, a);
    host_expect("lowered to the bottom", gui_window_at_depth(&windows, 0) == c &&
                                             gui_window_at_depth(&windows, 1) == b &&
                                             gui_window_at_depth(&windows, 2) == a &&
                                             gui_window_at_depth(&windows, 3) == NULL);
    gui_window_raise(&windows, a);

    gui_window_free(&windows, c->hwnd);
    host_expect("a destroyed window leaves the order",
                gui_window_at_depth(&windows, 0) == a && gui_window_at_depth(&windows, 1) == b &&
                    gui_window_at_depth(&windows, 2) == NULL);

    gui_window_release_owner(&windows, PID_A);
    host_expect("so do an exited process's windows",
                gui_window_at_depth(&windows, 0) == b && gui_window_at_depth(&windows, 1) == NULL);
    host_expect_u32("and b is on top", gui_window_depth(&windows, b), 0);
}

/*
 * An owned window stays above its owner: raising the owner brings the
 * windows it owns up over it, and raising an owned window brings its owner
 * up under it (Q24FIND). A raise that would change nothing says so.
 */
static void test_owned_stacking(void)
{
    gui_windows_init(&windows);

    GuiWindow *owner = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *box = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *other = gui_window_create(&windows, PID_B, TID_A);
    GuiWindow *nested = gui_window_create(&windows, PID_A, TID_A);

    box->owner_hwnd = owner->hwnd;
    nested->owner_hwnd = box->hwnd;
    gui_window_raise(&windows, other);
    host_expect("another window goes over the group", gui_window_at_depth(&windows, 0) == other);

    gui_window_raise(&windows, owner);
    host_expect(
        "the owner comes up under what it owns",
        gui_window_at_depth(&windows, 0) == nested && gui_window_at_depth(&windows, 1) == box &&
            gui_window_at_depth(&windows, 2) == owner && gui_window_at_depth(&windows, 3) == other);
    host_expect("raising the owner again changes nothing",
                !gui_window_raise_changes(&windows, owner));
    host_expect("  nor does raising the top one", !gui_window_raise_changes(&windows, nested));
    host_expect("  and the order is left as it was", gui_window_at_depth(&windows, 0) == nested);

    gui_window_raise(&windows, other);
    host_expect("raising a window that is not on top would change it",
                gui_window_raise_changes(&windows, box));
    gui_window_raise(&windows, box);
    host_expect(
        "an owned window brings its owner up under it",
        gui_window_at_depth(&windows, 0) == nested && gui_window_at_depth(&windows, 1) == box &&
            gui_window_at_depth(&windows, 2) == owner && gui_window_at_depth(&windows, 3) == other);

    host_expect("ownership is followed through the chain",
                gui_window_owns(&windows, owner->hwnd, nested) &&
                    gui_window_owns(&windows, box->hwnd, nested) &&
                    !gui_window_owns(&windows, nested->hwnd, box) &&
                    !gui_window_owns(&windows, other->hwnd, box));
    host_expect("a window is not owned by itself, nor by one it owns, however far down",
                !gui_window_set_owner(&windows, owner, owner->hwnd) &&
                    !gui_window_set_owner(&windows, owner, box->hwnd) &&
                    !gui_window_set_owner(&windows, owner, nested->hwnd) && owner->owner_hwnd == 0);
    host_expect("  but by any other, or by none",
                gui_window_set_owner(&windows, nested, owner->hwnd) &&
                    nested->owner_hwnd == owner->hwnd &&
                    gui_window_set_owner(&windows, nested, 0) && nested->owner_hwnd == 0 &&
                    gui_window_set_owner(&windows, nested, box->hwnd));
    host_expect("they and their owner go up together, and nothing else with them",
                gui_window_grouped(&windows, owner, nested) &&
                    gui_window_grouped(&windows, nested, box) &&
                    gui_window_grouped(&windows, other, other) &&
                    !gui_window_grouped(&windows, other, box) &&
                    !gui_window_grouped(&windows, owner, other));
}

/*
 * Topmost windows stay above the others: a new or raised window that is not
 * topmost goes under them, a window made topmost takes its own windows into
 * the band, and one made not topmost, or put at the bottom, leaves it.
 */
static void test_topmost_band(void)
{
    gui_windows_init(&windows);

    GuiWindow *bar = shown(PID_A, (RECT) {0, 452, 640, 480});
    GuiWindow *a = shown(PID_B, (RECT) {40, 40, 360, 280});

    host_expect("a window not topmost goes over a window not topmost",
                gui_window_at_depth(&windows, 0) == a);

    gui_window_set_topmost(&windows, bar, true);
    gui_window_raise(&windows, bar);
    host_expect("a window made topmost goes to the top", gui_window_at_depth(&windows, 0) == bar &&
                                                             gui_window_topmost(bar) &&
                                                             !gui_window_topmost(a));

    GuiWindow *b = shown(PID_B, (RECT) {80, 80, 400, 320});

    host_expect("a new window goes under the band", gui_window_at_depth(&windows, 0) == bar &&
                                                        gui_window_at_depth(&windows, 1) == b &&
                                                        gui_window_at_depth(&windows, 2) == a);

    gui_window_raise(&windows, a);
    host_expect("a raised window stops under the band",
                gui_window_at_depth(&windows, 0) == bar && gui_window_at_depth(&windows, 1) == a);
    host_expect("raising the top of its band changes nothing",
                !gui_window_raise_changes(&windows, a));

    GuiWindow *box = shown(PID_A, (RECT) {100, 100, 200, 200});

    box->owner_hwnd = a->hwnd;
    gui_window_raise(&windows, a);
    gui_window_set_topmost(&windows, a, true);
    gui_window_raise(&windows, a);
    host_expect("an owner made topmost takes its own windows with it",
                gui_window_topmost(box) && gui_window_at_depth(&windows, 0) == box &&
                    gui_window_at_depth(&windows, 1) == a &&
                    gui_window_at_depth(&windows, 2) == bar &&
                    gui_window_at_depth(&windows, 3) == b);

    gui_window_set_topmost(&windows, a, false);
    gui_window_raise(&windows, a);
    host_expect("and out of it", !gui_window_topmost(a) && !gui_window_topmost(box) &&
                                     gui_window_at_depth(&windows, 0) == bar &&
                                     gui_window_at_depth(&windows, 1) == box &&
                                     gui_window_at_depth(&windows, 2) == a);

    gui_window_lower(&windows, bar);
    host_expect("a topmost window put at the bottom leaves the band",
                !gui_window_topmost(bar) && gui_window_at_depth(&windows, 3) == bar);
    gui_window_raise(&windows, bar);
    host_expect("  and is raised as any other", gui_window_at_depth(&windows, 0) == bar);
}

/*
 * A family placed as Windows 95 places it: t owns o and n, o owns k and j, n
 * owns i, s owns r, and u, v and w are alone. Each row has the order from the
 * top, a "*" after a window in the topmost band; the window that SetWindowPos
 * is asked for and where it puts it (another, ^ the top, _ the bottom, ! the
 * topmost, ? no longer topmost); and the order that Windows 95 had then, in
 * random series of such calls (Q121ORD).
 */
#define FAMILY 11U

/* clang-format off */
static const char *const families_placed[] = {
    "inkjotrsuwv w? inkjotrsuwv", "wvursinjkot tv wvinjkoturs", "jkointwursv ok jkointwursv",
    "injkrsotuvw ri irsnjkotuvw", "rusvinwkjot wo rusvinkjowt", "ukjointwvrs ki ujkointwvrs",
    "wusjkvonitr is wusinjkotvr", "uinjkotwrsv nj uinjkotwrsv", "rsjkoiwntvu un rsjkoiwnutv",
    "wvuinjrskot ok wvuinjkotrs", "wuvinkjotrs nw winkjotuvrs", "jkoiuntwvrs or uwvrinjkots",
    "wusjkvointr in wusjkvonitr", "uwkjointvrs sw uwrskjointv", "vrsuwinkjot o^ kjointvrsuw",
    "wvjkointrus rv wvrsjkointu", "injkotvuwrs nt jkointvuwrs", "rswvujkoint nw rswinjkotvu",
    "wujkoinvtrs nv wuvjkointrs", "wirsnkjotvu io wkjointrsvu", "uvrsinjkotw nj uvrsinjkotw",
    "vuwsrkjoint t^ kjointvuwsr", "uwrsvinkjot ku ukjointwrsv", "uinjkotwvrs ir uwvrjkoints",
    "rsjkoiwnutv jo rskojiwnutv", "ursinjkotwv kj ursinjkotwv", "wvursinjkot jt wvursinkjot",
    "kjointwvurs uj kjuointwvrs", "wrsinkjoutv it wrskjointuv", "inkjotwvrsu us inkjotwvrsu",
    "wvursinjkot ov wvjkointurs", "wvjkointrsu tv wvjkointrsu", "rswinkjotvu no rswkjointvu",
    "jkointuwrsv ki jkointuwrsv", "rswuvjkoint nr rinjkotswuv", "rinjkotswuv kn rinkjotswuv",
    "jkointrsvwu ui jkoiuntrsvw", "inkjotursvw oj inkjotursvw", "inkjotwuvrs ni inkjotwuvrs",
    "wvkjointurs ok wvkjointurs", "rsinkjotwuv nr rinkjotswuv", "uvwrskjoint js uvwrsjkoint",
    "inkjotwuvrs ik inkjotwuvrs", "uwrsjkointv r_ uwjkointvrs", "jkointrsuvw ik jkiontrsuvw",
    "uvwinkjotrs ru ursvwinkjot", "jkointwursv s_ jkointwuvrs", "uwrjkointsv it uwrjkointsv",
    "jkoirsuntwv wn jkoirsunwtv", "inkjotwvurs s^ rsinkjotwvu", "vinkjotwurs ru vinkjotwurs",
    "ursjkoinwtv tk ursjkointwv", "rsinkjotuwv jw rsuwinkjotv", "ujkiontrsvw jn uinkjotrsvw",
    "wvjkointurs rt wvjkointrsu", "wuinkjotrsv so wuinkjorstv", "vruinjkotsw t_ vruswinjkot",
    "ursinkjotvw nt urskjointvw", "wursvjokint tw wjkointursv", "inukjotrsvw jr urinkjotsvw",
    "inkjotuwvrs i_ uwvrskjoint", "inkjotursvw on inkjotursvw", "uvkjointwrs st uvkjointrsw",
    "irwsnjkovtu oi jkointrwsvu", "uwvrinjkots in uwvrnijkots", "uwkjointrsv iv uwrsvkjoint",
    "uwrsvinjkot os uwrsjkointv", "wvinjkoturs jk wvinkjoturs", "wvursinjkot tn wvursinjkot",
    "injkotrswvu u_ injkotrswvu", "uvrsinjkotw tk uvrsinjkotw", "uvjkointrsw j_ uvrswinkjot",
    "ukjointwrsv rs ukjointwsrv", "wuvrinkjots tr wuvrinkjots", "wuvrskjoint u^ uwvrskjoint",
    "wuvrsjkoint tv wuvjkointrs", "kjointuwvrs v_ kjointuwrsv", "uinjkotrsvw ri uirsnjkotvw",
    "uwrsvkjoint j_ uwrsvinkjot", "vujkoinwtrs i^ injkotvuwrs", "uwrsjkointv tn uwrsjkointv",
    "uwvrskjoint ow uwkjointvrs", "wursvinkjot uo wrsvinkjout", "ukjointwvrs oi ukjointwvrs",
    "uvrsinjkotw rw uvinjkotwrs", "rinjkotsuvw sk injkrsotuvw", "vjkointuwsr ts vuwsjkointr",
    "winkjrsotuv oi wkjointrsuv", "uinjkotvrsw s^ rsuinjkotvw", "rsuijnkotvw ir rinjkotsuvw",
    "kjuointwvrs tk kjointuwvrs", "vwurkjoints nv vinkjotwurs", "wrsuvinkjot kr wrkjointsuv",
    "uwjkointvrs nu uinjkotwvrs", "uwvrskjoint so uwvkjorsint", "uinjkotwrsv i^ injkotuwrsv",
    "jkointursvw sn jkoinrstuvw", "winkjotuvrs n_ wuvrskjoint", "kjointuvwrs is uvwrskjoint",
    "uwvrsjkoint k_ uwvrsinjkot", "irsnjkotuvw wr irwsnjkotuv", "wsrinjkotuv vi wsrivnjkotu",
    "rsinkjotwvu n^ inkjotrswvu", "wvrinjkotus ws vrinjkotusw", "jkoirsunwtv sv jkoiunwtvrs",
    "kjointwvrsu ur kjointwvrus", "wvrsjkointu k_ wvrsuinjkot", "rswinkjotuv rj winkjrsotuv",
    "rswinjkotvu t^ injkotrswvu", "wvursinjkot kv wvkjointurs", "v*wurjkoints wr v*urwjkoints",
    "w*u*r*s*vkjoint s_ w*u*vkjointrs", "i*n*k*j*o*t*rsvwu so i*n*k*j*o*r*s*t*vwu",
    "r*s*wvinjkuot t! i*n*j*k*o*t*r*s*wvu", "r*u*s*vinkjotw kj r*u*s*vinjkotw",
    "v*uinjkorstw ts v*ursinjkotw", "u*w*srvinkjot w! w*u*srvinkjot",
    "s*i*n*k*j*o*t*r*v*w*u i! i*n*k*j*o*t*s*r*v*w*u", "u*inkjotvwrs sk u*inkrsjotvw",
    "v*r*s*uinjkowt vr r*v*s*uinjkowt", "u*ivnkrsjotw us ivnkrsujotw",
    "u*inkjotvwrs r? u*inkjotvwrs", "k*j*o*i*n*t*u*w*vrs su k*j*o*i*n*t*u*r*s*w*v",
    "w*r*usjkointv kt w*r*usinjkotv", "w*s*r*v*i*n*k*j*o*t*u io w*s*r*v*k*j*o*i*n*t*u",
    "w*uvinjkrsot r_ w*uvinjkotrs", "i*n*k*j*o*r*s*t*vwu i^ i*n*k*j*o*t*r*s*vwu",
    "k*j*o*v*intuwrs u_ k*j*o*v*intwrsu", "r*v*s*uinjkowt ij r*v*s*uinjkotw",
    "w*u*r*v*k*j*o*i*n*t*s* jr w*u*r*j*k*o*i*n*t*v*s*", "u*rinkjotsvw ni u*rinkjotsvw",
    "i*n*k*w*j*o*t*r*s*vu u! u*i*n*k*w*j*o*t*r*s*v", "u*rsjkointwv rn u*jkoinrstwv",
    "v*r*i*n*k*j*o*t*w*s*u jt v*r*i*n*k*j*o*t*w*s*u", "w*i*r*s*u*njkvot u! u*w*i*r*s*njkvot",
    "r*s*w*kjointvu iu r*s*w*vukjoint", "w*sruvinjkot u? w*sruvinjkot",
    "r*i*s*k*j*o*tnwvu u^ r*i*s*k*j*o*utnwv", "v*r*s*i*n*k*j*o*t*uw ws v*r*s*w*i*n*k*j*o*t*u",
    "u*w*vrsjkoint kt u*w*vrsinjkot", "j*k*o*i*n*t*vuwrs k^ k*j*o*i*n*t*vuwrs",
    "r*s*w*inkjotvu it r*s*w*kjointvu", "i*n*j*k*o*t*r*s*wvu v! v*i*n*j*k*o*t*r*s*wu",
    "u*vjkorsintw io u*vjkoirsntw", "u*vwrsinjkot iw u*vwinjkotrs",
    "w*j*k*ointvrsu s! r*s*w*j*k*ointvu", "u*jkoinwtvrs nv u*wvjkointrs",
    "k*j*o*i*n*t*w*u*r*s*v nv w*u*r*s*vkjoint", "v*r*i*n*k*j*o*t*w*s*u w^ w*v*r*i*n*k*j*o*t*s*u",
    "w*ukjointvrs i_ w*uvrskjoint", "u*k*j*o*i*n*t*r*svw o! k*j*o*i*n*t*u*r*svw",
    "inkjotvwusr v! v*inkjotwusr", "r*s*uwvinjkot u_ r*s*wvinjkotu",
    "u*w*inkjorstv v! v*u*w*inkjorst", "s*r*uvwiknjot o_ s*r*uvwinkjot",
    "j*k*o*i*n*t*vuwrs ij j*i*k*o*n*t*vuwrs", "w*r*svinujkot kv w*r*svkjointu",
    "r*swvuinkjot ot r*swvuinkjot", "w*uvinjkotrs jt w*uvinkjotrs",
    "r*s*uwinkjotv un r*s*winukjotv", "s*r*v*w*ukjoint in s*r*v*w*ukjonit",
    "u*i*n*k*w*r*s*j*o*t*v k! k*j*o*i*n*t*u*w*r*s*v", "u*vinkjotwrs tr u*vwrinkjots",
    "r*sjkoinwtvu k? r*sjkoinwtvu", "i*u*njkotrswv s! r*s*i*u*njkotwv",
    "w*v*r*i*n*k*j*o*t*s*u nw w*i*n*k*j*o*t*v*r*s*u", "r*usjkointvw nj r*usinjkotvw",
    "u*vwrsinkjot n^ u*inkjotvwrs", "rsvwuinkjot t! i*n*k*j*o*t*rsvwu",
    "r*usvwjkoint w! w*r*usvjkoint", "r*s*w*uvinjkot sk w*uvinjkrsot",
    "k*j*o*v*intwrsu u_ k*j*o*v*intwrsu", "w*rsuvjkoint k_ w*rsuvinjkot",
    "r*v*s*uinjkotw kt r*v*s*uinjkotw", "k*jointrsvwu s_ k*jointvwurs",
    "w*u*r*i*n*k*j*o*t*v*s* jv w*u*r*v*i*n*k*j*o*t*s*", "u*rsinkjotvw nr u*rinkjotsvw",
    "w*u*j*k*r*s*o*i*n*t*v uj w*j*u*k*r*s*o*i*n*t*v", "u*vwinkjotrs sw u*vwrsinkjot",
    "i*n*k*j*o*t*u*rsvw tw u*rsvwinkjot", "k*j*o*i*n*t*u*r*svw k! k*j*o*i*n*t*u*r*svw",
    "r*svuiwnjkot wo r*svuinjkowt", "s*r*v*uwkjonit t_ s*r*v*uwkjoint",
    "srjkoinwtvu u! u*srjkoinwtv", "k*j*o*i*n*t*u*r*svw vt k*j*o*i*n*t*v*u*r*sw",
    "k*w*u*r*s*i*ntjov vr k*w*u*r*v*s*i*ntjo", "i*r*s*u*njkvotw w! w*i*r*s*u*njkvot",
    "v*inkjotwusr is v*wuskjointr", "r*s*wvinjkotu uk r*s*wvinjkuot",
    "k*j*o*i*n*t*u*r*s*w*v tw u*r*s*w*k*j*o*i*n*t*v",
    "s*r*v*k*j*w*o*i*n*t*u ns s*i*n*k*j*o*t*r*v*w*u", "k*jointvwurs rs k*jointvwusr",
    "u*r*s*vinkjotw ur r*u*s*vinkjotw", "w*v*ukjointsr k_ w*v*usrinjkot",
    "w*u*srvinkjot kj w*u*srvinjkot", "v*wuskjointr ir v*wusrkjoint",
    "w*u*vkjointrs tk w*u*vkjointrs", "w*i*n*k*j*o*t*v*r*s*u ot w*i*n*k*j*o*t*v*r*s*u",
    "v*j*k*o*i*n*t*wurs ir v*wurjkoints", "w*r*skjointvu w_ r*skjointvuw",
    "w*i*n*j*k*o*t*u*r*v*s* jr w*u*r*i*n*k*j*o*t*v*s*", "v*urwjkoints tk v*urwjkoints",
    "w*u*r*svinjkot un w*r*svinujkot", "r*u*s*vinjkotw j_ r*u*s*vwinkjot",
    "v*r*suwjkoint wo v*r*sujkowint", "u*vkjointrsw su u*r*s*vkjointw",
    "w*u*j*k*r*s*o*i*n*t*v io w*u*j*k*r*s*o*i*n*t*v",
    "w*j*u*k*r*s*o*i*n*t*v k! k*j*o*i*n*t*w*u*r*s*v", "j*i*k*o*n*t*vuwrs t! j*k*o*i*n*t*vuwrs",
    "r*k*j*o*i*n*t*v*suw ti r*k*j*o*i*n*t*v*suw", "u*rsvwinkjot ns u*rsinkjotvw",
    "w*r*usvjkoint o_ w*r*usvinjkot", "r*s*i*n*j*k*o*t*uwv ni r*s*i*n*j*k*o*t*uwv",
    "i*nwkjotvurs vr i*nwkjoturvs", "u*vwjkointrs jt u*vwinkjotrs", "u*vwinkjrsot nw u*vwinkjotrs",
    "r*s*w*inkjotvu tj r*s*w*inkjotvu", "r*s*w*vkjointu o^ r*s*w*kjointvu",
    "v*i*n*j*k*o*t*r*s*wu it v*j*k*o*i*n*t*r*s*wu", "v*r*s*uinjkotw wo v*r*s*uinjkowt",
};
/* clang-format on */

static const char family_names[] = "tonkjisruvw";
static const char family_owners[] = "-ttoon-s---";

static GuiWindow *named(GuiWindow *const *made, char name)
{
    for (uint32_t index = 0; index < FAMILY; index++) {
        if (family_names[index] == name) {
            return made[index];
        }
    }

    return NULL;
}

static bool placed_as_measured(GuiWindow *const *made, const char *row)
{
    static const char places[] = "^_!?";
    GuiWindowList family;
    char order[2 * FAMILY + 1];
    uint32_t length = 0;
    uint32_t depth = 0;

    for (uint32_t index = 0; index < FAMILY; index++) {
        made[index]->ex_style &= ~WS_EX_TOPMOST;
    }
    while (*row != ' ') {
        GuiWindow *window = named(made, *row++);

        windows.order[depth++] = (uint8_t) (window - windows.storage);
        if (*row == '*') {
            window->ex_style |= WS_EX_TOPMOST;
            row++;
        }
    }

    GuiWindow *window = named(made, row[1]);
    const char *place = strchr(places, row[2]);
    uint32_t behind = gui_window_place(
        &windows, window, place != NULL ? (gui_place_t) (place - places) : GuiPlaceBehind,
        named(made, row[2]), &family);

    for (uint32_t index = 0; index < family.count; index++) {
        const GuiWindow *moved = gui_window_list_at(&windows, &family, index);

        (void) gui_window_put_behind(&windows, moved, behind);
        behind = moved->hwnd;
    }
    for (depth = 0; depth < windows.order_len; depth++) {
        const GuiWindow *at = gui_window_at_depth(&windows, depth);

        for (uint32_t index = 0; index < FAMILY; index++) {
            if (made[index] == at) {
                order[length++] = family_names[index];
            }
        }
        if (gui_window_topmost(at)) {
            order[length++] = '*';
        }
    }
    order[length] = '\0';

    return strcmp(order, &row[4]) == 0;
}

static void test_families_placed(void)
{
    GuiWindow *made[FAMILY];

    gui_windows_init(&windows);
    for (uint32_t index = 0; index < FAMILY; index++) {
        made[index] = gui_window_create(&windows, PID_A, TID_A);
        if (family_owners[index] != '-') {
            made[index]->owner_hwnd = named(made, family_owners[index])->hwnd;
        }
    }
    for (uint32_t row = 0; row < sizeof(families_placed) / sizeof(families_placed[0]); row++) {
        host_expect(families_placed[row], placed_as_measured(made, families_placed[row]));
    }

    /* What each call answers: whether the window was not there already. */
    host_expect("behind the one it follows",
                !gui_window_put_behind(&windows, gui_window_at_depth(&windows, 1),
                                       gui_window_at_depth(&windows, 0)->hwnd));
    host_expect("behind the next", gui_window_put_behind(&windows, gui_window_at_depth(&windows, 0),
                                                         gui_window_at_depth(&windows, 1)->hwnd));
}

/*
 * A window put somewhere by itself: what it goes behind, and that its own mark
 * alone changes, whatever the one that it owns has (Q121ALO).
 */
static void test_placed_alone(void)
{
    gui_windows_init(&windows);

    GuiWindow *under = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *bar = gui_window_create(&windows, PID_B, TID_A);
    GuiWindow *owner = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *owned = gui_window_create(&windows, PID_A, TID_A);

    owned->owner_hwnd = owner->hwnd;
    gui_window_set_topmost(&windows, bar, true);
    gui_window_set_topmost(&windows, owner, true);

    host_expect("out of the band, behind the last of it",
                gui_window_place_alone(&windows, owner, GuiPlaceNotTopmost, NULL) == bar->hwnd);
    host_expect("the one it owns stays", !gui_window_topmost(owner) && gui_window_topmost(owned));
    (void) gui_window_put_behind(&windows, owner, under->hwnd);
    host_expect("where it is, not being in it",
                gui_window_place_alone(&windows, owner, GuiPlaceNotTopmost, NULL) == under->hwnd);
    host_expect("to the top, still under the band",
                gui_window_place_alone(&windows, owner, GuiPlaceTop, NULL) == bar->hwnd);
    host_expect("behind one of the band, into it",
                gui_window_place_alone(&windows, owner, GuiPlaceBehind, bar) == bar->hwnd &&
                    gui_window_topmost(owner));
    host_expect("the owned one behind another, out of it",
                gui_window_place_alone(&windows, owned, GuiPlaceBehind, under) == under->hwnd &&
                    !gui_window_topmost(owned));
    host_expect("its owner stays", gui_window_topmost(owner));
    (void) gui_window_place_alone(&windows, owner, GuiPlaceNotTopmost, NULL);
    host_expect("into the band, over all",
                gui_window_place_alone(&windows, owner, GuiPlaceTopmost, NULL) == 0 &&
                    gui_window_topmost(owner) && !gui_window_topmost(owned));
    host_expect("to the top of it",
                gui_window_place_alone(&windows, owner, GuiPlaceTop, NULL) == 0 &&
                    gui_window_topmost(owner));
    host_expect("to the bottom, out of it",
                gui_window_place_alone(&windows, bar, GuiPlaceBottom, NULL) == owner->hwnd &&
                    !gui_window_topmost(bar));
}

/*
 * Two windows that own each other, as gui_window_set_owner() lets nobody make
 * them: a raise comes to an end all the same, inside its list, and leaves each
 * window in the order once.
 */
static void test_owners_in_a_circle(void)
{
    gui_windows_init(&windows);

    GuiWindow *one = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *other = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *apart = gui_window_create(&windows, PID_B, TID_A);
    GuiWindowList family;

    one->owner_hwnd = other->hwnd;
    other->owner_hwnd = one->hwnd;
    gui_window_raise(&windows, one);
    host_expect("the raise ends, with the two over the third",
                gui_window_at_depth(&windows, 2) == apart &&
                    gui_window_at_depth(&windows, 3) == NULL &&
                    gui_window_at_depth(&windows, 0) != gui_window_at_depth(&windows, 1));
    (void) gui_window_place(&windows, other, GuiPlaceBehind, apart, &family);
    host_expect("and a placement lists no more than there can be",
                family.count <= GUI_WINDOW_CAPACITY);
}

/*
 * Minimized windows fill places of 160x24 from the bottom left of the work
 * area, left to right, then a row up; a place comes free again when its
 * window is no longer minimized.
 */
static void test_icon_places(void)
{
    RECT screen = {0, 0, 640, 480};
    RECT short_area = {0, 0, 640, 452};

    gui_windows_init(&windows);

    GuiWindow *windows_made[6];

    for (uint32_t index = 0; index < 6; index++) {
        windows_made[index] = shown(PID_A, (RECT) {10, 10, 300, 200});
    }

    POINT place = gui_window_icon_place(&windows, screen, windows_made[0]);

    host_expect("the first place is the bottom left", place.x == 0 && place.y == 456);
    for (uint32_t index = 0; index < 5; index++) {
        place = gui_window_icon_place(&windows, screen, windows_made[index]);
        windows_made[index]->style |= WS_MINIMIZE;
        windows_made[index]->minimized_at = place;
    }
    host_expect("then left to right", windows_made[1]->minimized_at.x == 160 &&
                                          windows_made[1]->minimized_at.y == 456 &&
                                          windows_made[3]->minimized_at.x == 480);
    host_expect("then a row up",
                windows_made[4]->minimized_at.x == 0 && windows_made[4]->minimized_at.y == 432);

    windows_made[1]->style &= ~WS_MINIMIZE;
    place = gui_window_icon_place(&windows, screen, windows_made[5]);
    host_expect("a place restored from is free again", place.x == 160 && place.y == 456);

    place = gui_window_icon_place(&windows, short_area, windows_made[1]);
    host_expect("above a taskbar's strip", place.x == 0 && place.y == 428);
}

/* CW_USEDEFAULT cascades, and starts again once the desktop has emptied. */
static void test_default_places(void)
{
    gui_windows_init(&windows);

    GuiWindow *first = gui_window_create(&windows, PID_A, TID_A);

    host_expect_u32("the first window takes the first place", gui_window_default_place(&windows),
                    0);
    gui_window_create(&windows, PID_B, TID_A);
    host_expect_u32("the next one cascades", gui_window_default_place(&windows), 1);

    gui_window_release_owner(&windows, PID_B);
    gui_window_create(&windows, PID_B, TID_A);
    host_expect_u32("still, while another window is up", gui_window_default_place(&windows), 2);

    gui_window_release_owner(&windows, PID_B);
    gui_window_free(&windows, first->hwnd);
    gui_window_create(&windows, PID_A, TID_A);
    host_expect_u32("alone on an empty desktop it starts again", gui_window_default_place(&windows),
                    0);
}

/* What a window shows is its rectangle less the visible windows above it. */
static void test_visible_region(void)
{
    RECT screen = {0, 0, 640, 480};
    GuiRegion region;

    gui_windows_init(&windows);

    GuiWindow *a = shown(PID_A, (RECT) {40, 40, 360, 280});
    GuiWindow *b = shown(PID_B, (RECT) {200, 120, 520, 360});

    gui_window_visible_region(&windows, b, screen, &region);
    host_expect("the top window is whole",
                region.count == 1 && region.rects[0].left == 200 && region.rects[0].bottom == 360);

    gui_window_visible_region(&windows, a, screen, &region);
    host_expect("the lower one loses the overlap", gui_region_contains(&region, 40, 40) &&
                                                       gui_region_contains(&region, 199, 279) &&
                                                       gui_region_contains(&region, 359, 119) &&
                                                       !gui_region_contains(&region, 200, 120) &&
                                                       !gui_region_contains(&region, 359, 279));

    RECT bounds = gui_region_bounds(&region);

    host_expect("and keeps its own rectangle's bounds", bounds.left == 40 && bounds.top == 40 &&
                                                            bounds.right == 360 &&
                                                            bounds.bottom == 280);

    b->visible = false;
    gui_window_visible_region(&windows, a, screen, &region);
    host_expect("a hidden window covers nothing", region.count == 1);

    a->visible = false;
    gui_window_visible_region(&windows, a, screen, &region);
    host_expect("nor is a hidden one seen", gui_region_is_empty(&region));

    RECT gone = {200, 120, 520, 360};

    a->visible = true;
    gui_window_desktop_region(&windows, gone, screen, &region);
    host_expect(
        "where a window went, the desktop shows only around those still up",
        !gui_region_contains(&region, 200, 120) && !gui_region_contains(&region, 359, 279) &&
            gui_region_contains(&region, 360, 120) && gui_region_contains(&region, 200, 280) &&
            gui_region_contains(&region, 519, 359));

    GuiWindow *off = shown(PID_A, (RECT) {600, 440, 700, 520});

    gui_window_visible_region(&windows, off, screen, &region);
    host_expect("a window is cut to the screen",
                region.count == 1 && region.rects[0].right == 640 && region.rects[0].bottom == 480);
}

static GuiWindow *child_of(GuiWindow *parent, RECT rect, uint32_t style)
{
    GuiWindow *window = gui_window_create_child(&windows, parent->owner_pid, TID_A, parent);

    window->window = rect;
    window->client = rect;
    window->style = style;
    window->visible = true;

    return window;
}

/* A new child goes below its siblings; a family paints parent first. */
static void test_children(void)
{
    gui_windows_init(&windows);

    GuiWindow *a = shown(PID_A, (RECT) {40, 40, 360, 280});
    GuiWindow *b = shown(PID_B, (RECT) {400, 40, 600, 200});

    a->client = (RECT) {44, 63, 356, 276};

    GuiWindow *first = child_of(a, (RECT) {54, 73, 174, 103}, 0);
    GuiWindow *second = child_of(a, (RECT) {64, 113, 204, 145}, 0);
    GuiWindow *nested = child_of(first, (RECT) {60, 80, 70, 90}, 0);

    host_expect("a child is not in the system's order",
                gui_window_at_depth(&windows, 0) == b && gui_window_at_depth(&windows, 1) == a &&
                    gui_window_at_depth(&windows, 2) == NULL);
    host_expect("children in the order they were made",
                gui_window_child_at(&windows, a, 0) == first &&
                    gui_window_child_at(&windows, a, 1) == second &&
                    gui_window_child_at(&windows, a, 2) == NULL);
    host_expect("a child knows its parent",
                gui_window_parent(&windows, first) == a && gui_window_parent(&windows, a) == NULL &&
                    gui_window_root(&windows, nested) == a && gui_window_root(&windows, a) == a);

    host_expect("paint order: the top window alone",
                gui_window_next_in_paint_order(&windows, NULL) == b &&
                    gui_window_next_in_paint_order(&windows, b) == a);
    host_expect("then a parent before its children, depth first",
                gui_window_next_in_paint_order(&windows, a) == first &&
                    gui_window_next_in_paint_order(&windows, first) == nested &&
                    gui_window_next_in_paint_order(&windows, nested) == second &&
                    gui_window_next_in_paint_order(&windows, second) == NULL);

    gui_window_raise(&windows, second);
    host_expect("a raised child goes on top of its siblings only",
                gui_window_child_at(&windows, a, 0) == second &&
                    gui_window_child_at(&windows, a, 1) == first &&
                    gui_window_at_depth(&windows, 0) == b);

    a->visible = false;
    host_expect("a hidden parent hides its children",
                !gui_window_shown(&windows, first) && !gui_window_shown(&windows, nested));
    a->visible = true;
    host_expect("and shows them again", gui_window_shown(&windows, nested));

    host_expect("what is shown is drawn", gui_window_drawn(&windows, nested));
    a->style = WS_MINIMIZE;
    host_expect("a minimized parent has nothing of its children to draw",
                gui_window_drawn(&windows, a) && gui_window_shown(&windows, nested) &&
                    !gui_window_drawn(&windows, first) && !gui_window_drawn(&windows, nested));
    a->style = 0;
    first->visible = false;
    host_expect("nor has a hidden one", !gui_window_drawn(&windows, nested));
    first->visible = true;

    gui_window_free(&windows, a->hwnd);
    host_expect("an orphan is never seen",
                !gui_window_shown(&windows, first) && gui_window_parent(&windows, first) == NULL);
}

/* A child is cut to its parent's client and to what covers the family. */
static void test_child_region(void)
{
    RECT screen = {0, 0, 640, 480};
    GuiRegion region;

    gui_windows_init(&windows);

    GuiWindow *a = shown(PID_A, (RECT) {40, 40, 360, 280});

    a->client = (RECT) {44, 63, 356, 276};

    GuiWindow *wide = child_of(a, (RECT) {300, 70, 400, 90}, 0);
    GuiWindow *low = child_of(a, (RECT) {50, 100, 150, 150}, WS_CLIPSIBLINGS);
    GuiWindow *high = child_of(a, (RECT) {120, 120, 200, 170}, 0);

    gui_window_raise(&windows, high);

    gui_window_visible_region(&windows, wide, screen, &region);
    host_expect("a child is cut to its parent's client",
                region.count == 1 && region.rects[0].right == 356);

    gui_window_visible_region(&windows, low, screen, &region);
    host_expect("WS_CLIPSIBLINGS takes out a sibling above",
                gui_region_contains(&region, 50, 100) && !gui_region_contains(&region, 130, 130));
    gui_window_visible_region(&windows, high, screen, &region);
    host_expect("and the one above keeps the overlap", gui_region_contains(&region, 130, 130));

    low->style = 0;
    gui_window_visible_region(&windows, low, screen, &region);
    host_expect("without it the child draws over its sibling",
                gui_region_contains(&region, 130, 130));

    gui_window_visible_region(&windows, a, screen, &region);
    host_expect("a parent draws over its children", gui_region_contains(&region, 60, 110));
    a->style = WS_CLIPCHILDREN;
    gui_window_visible_region(&windows, a, screen, &region);
    host_expect("unless it has WS_CLIPCHILDREN",
                !gui_region_contains(&region, 60, 110) && gui_region_contains(&region, 60, 200));
    host_expect("and then only where the child shows: its parent's frame stays the parent's",
                !gui_region_contains(&region, 350, 75) && gui_region_contains(&region, 358, 75));

    GuiWindow *cover = shown(PID_B, (RECT) {100, 0, 640, 480});

    gui_window_visible_region(&windows, low, screen, &region);
    host_expect("a window over the family covers the child",
                gui_region_contains(&region, 50, 100) && !gui_region_contains(&region, 100, 100));

    cover->visible = false;
    high->visible = false;
    gui_window_visible_region(&windows, high, screen, &region);
    host_expect("a hidden child is not seen", gui_region_is_empty(&region));
}

static void expect_client(const char *what, uint32_t style, RECT expected)
{
    RECT window = {40, 40, 360, 280};
    RECT client = gui_frame_client(style, 0, window);

    host_expect(what, client.left == expected.left && client.top == expected.top &&
                          client.right == expected.right && client.bottom == expected.bottom);
}

/* Each style's client rectangle is the one Windows 95 reported for it (Q06METR). */
static void test_frame(void)
{
    expect_client("an overlapped window: 4 of frame and a 19 caption", WS_OVERLAPPEDWINDOW,
                  (RECT) {44, 63, 356, 276});
    expect_client("a caption with no sizing frame: 3 of frame", WS_CAPTION | WS_SYSMENU,
                  (RECT) {43, 62, 357, 277});
    expect_client("a caption and a sizing frame", WS_CAPTION | WS_THICKFRAME,
                  (RECT) {44, 63, 356, 276});
    expect_client("a pop-up with a border", WS_POPUP | WS_BORDER, (RECT) {41, 41, 359, 279});
    expect_client("a bare pop-up", WS_POPUP, (RECT) {40, 40, 360, 280});

    host_expect_u32("an overlapped window always has a caption",
                    gui_frame_top_level_style(WS_OVERLAPPED), WS_CAPTION);
    host_expect_u32("a pop-up keeps what it asked for", gui_frame_top_level_style(WS_POPUP),
                    WS_POPUP);
    host_expect_u32("so does a child", gui_frame_top_level_style(WS_CHILD), WS_CHILD);
    expect_client("a child with no border is all client", WS_CHILD, (RECT) {40, 40, 360, 280});
    host_expect_u32("a captioned window gains the window edge",
                    gui_frame_ex_style(WS_OVERLAPPEDWINDOW, 0), WS_EX_WINDOWEDGE);
    host_expect_u32("a bare pop-up does not", gui_frame_ex_style(WS_POPUP, 0), 0);
    host_expect_u32("nor does a bordered child (Q26RBTN)",
                    gui_frame_ex_style(WS_CHILD | WS_BORDER, 0), 0);
    host_expect_u32("a dialog frame does", gui_frame_ex_style(WS_POPUP | 0x00400000U, 0),
                    WS_EX_WINDOWEDGE);

    RECT whole = {0, 0, 640, 480};
    RECT taskbar = {0, 0, 640, 452};
    RECT first = gui_frame_default_window(0, whole);
    RECT second = gui_frame_default_window(1, whole);
    RECT eighth = gui_frame_default_window(7, whole);
    RECT ninth = gui_frame_default_window(8, whole);
    RECT under_bar = gui_frame_default_window(0, taskbar);
    RECT fifth_under_bar = gui_frame_default_window(4, taskbar);
    RECT sixth_under_bar = gui_frame_default_window(5, taskbar);

    host_expect("CW_USEDEFAULT's first window",
                first.left == 0 && first.top == 0 && first.right == 480 && first.bottom == 342);
    host_expect("and its second, cascaded", second.left == 22 && second.top == 22 &&
                                                second.right == 502 && second.bottom == 364);
    host_expect("eight places on the whole screen", eighth.left == 154 && ninth.left == 0);
    host_expect("under a taskbar, three quarters of the work area less 18 (SV4)",
                under_bar.left == 0 && under_bar.top == 0 && under_bar.right == 480 &&
                    under_bar.bottom == 321);
    host_expect("and five places, 0 to 88 (SV4, SV5)",
                fifth_under_bar.left == 88 && fifth_under_bar.top == 88 &&
                    sixth_under_bar.left == 0 && sixth_under_bar.top == 0);
}

/*
 * Which window a size box sizes: Notepad's text box, both bars shown and
 * filling its sizable window's client, sizes that window (Windows 95 shot
 * N01); a box away from the corner, under a maximized window or under a
 * child with a caption sizes nothing; a sizable window's own box sizes it.
 */
static void test_box_sizes(void)
{
    gui_windows_init(&windows);

    GuiWindow *frame = shown(PID_A, (RECT) {40, 40, 560, 400});

    frame->style = WS_OVERLAPPEDWINDOW;
    frame->client = (RECT) {44, 82, 556, 396};

    GuiWindow *text = child_of(frame, (RECT) {44, 82, 556, 396}, WS_VSCROLL | WS_HSCROLL);

    text->client = (RECT) {46, 84, 538, 378};

    GuiWindow *short_text = child_of(frame, (RECT) {44, 82, 500, 300}, WS_VSCROLL | WS_HSCROLL);

    short_text->client = (RECT) {46, 84, 482, 282};

    GuiWindow *one_bar = child_of(frame, (RECT) {44, 82, 556, 396}, WS_VSCROLL);

    one_bar->client = (RECT) {46, 84, 538, 394};

    host_expect("a text box at the corner sizes its window",
                gui_window_box_sizes(&windows, text) == frame);
    host_expect("one away from it sizes nothing",
                gui_window_box_sizes(&windows, short_text) == NULL);
    host_expect("one bar has no box", gui_window_box_sizes(&windows, one_bar) == NULL);

    frame->style |= WS_MAXIMIZE;
    host_expect("a maximized window is not sized", gui_window_box_sizes(&windows, text) == NULL);
    frame->style &= ~WS_MAXIMIZE;

    GuiWindow *panel = child_of(frame, (RECT) {44, 82, 556, 396}, WS_CAPTION);
    GuiWindow *inner = child_of(panel, (RECT) {44, 82, 556, 396}, WS_VSCROLL | WS_HSCROLL);

    inner->client = (RECT) {44, 82, 540, 380};
    host_expect("a child with a caption stops the search",
                gui_window_box_sizes(&windows, inner) == NULL);

    frame->style |= WS_VSCROLL | WS_HSCROLL;
    host_expect("a sizable window's own box sizes it",
                gui_window_box_sizes(&windows, frame) == frame);
    frame->style &= ~(WS_VSCROLL | WS_HSCROLL);

    /* A status bar has no box, and its corner is its window's corner all the same (Q48CCA). */
    GuiWindow *bar = child_of(frame, (RECT) {44, 374, 556, 396}, 0);
    GuiWindow *short_bar = child_of(frame, (RECT) {44, 374, 500, 396}, 0);
    GuiWindow *high_bar = child_of(frame, (RECT) {44, 300, 556, 322}, 0);

    host_expect("a bar has no box", gui_window_box_sizes(&windows, bar) == NULL);
    host_expect("a bar at the corner sizes its window",
                gui_window_corner_sizes(&windows, bar) == frame);
    host_expect("a bar short of its right side sizes nothing",
                gui_window_corner_sizes(&windows, short_bar) == NULL);
    host_expect("a bar above its bottom sizes nothing",
                gui_window_corner_sizes(&windows, high_bar) == NULL);
}

/*
 * Past a child that lets the point through: the next sibling below holding
 * it, as deep as the point goes; none below, or a disabled one, leaves it to
 * the parent (GALLERY: the tab control over its pages).
 */
static void test_below_at(void)
{
    gui_windows_init(&windows);

    GuiWindow *frame = shown(PID_A, (RECT) {0, 0, 400, 300});

    frame->client = (RECT) {4, 23, 396, 296};

    GuiWindow *tabs = child_of(frame, (RECT) {8, 27, 392, 292}, 0);
    GuiWindow *hidden = child_of(frame, (RECT) {12, 50, 388, 288}, 0);
    GuiWindow *page = child_of(frame, (RECT) {12, 50, 388, 288}, 0);
    GuiWindow *button = child_of(page, (RECT) {20, 60, 100, 90}, 0);

    hidden->visible = false;
    host_expect("the page's button under the tabs",
                gui_window_below_at(&windows, tabs, 30, 70) == button);
    host_expect("the page itself beside the button",
                gui_window_below_at(&windows, tabs, 200, 200) == page);
    host_expect("nothing below the tabs' own strip",
                gui_window_below_at(&windows, tabs, 30, 30) == NULL);
    host_expect("nothing below the last child",
                gui_window_below_at(&windows, page, 30, 70) == NULL);

    page->style |= WS_DISABLED;
    host_expect("a disabled page leaves it to the parent",
                gui_window_below_at(&windows, tabs, 30, 70) == NULL);
    host_expect("a top-level window has no siblings here",
                gui_window_below_at(&windows, frame, 30, 70) == NULL);
}

/* SetParent's move between families (Q43USER: setparent, setparent0, setparentt). */
static void test_set_parent(void)
{
    gui_windows_init(&windows);

    GuiWindow *m = shown(PID_A, (RECT) {20, 20, 420, 320});
    GuiWindow *p = shown(PID_A, (RECT) {440, 20, 620, 170});

    m->client = (RECT) {24, 43, 416, 316};
    p->client = (RECT) {444, 43, 616, 166};

    GuiWindow *e = child_of(m, (RECT) {34, 263, 154, 287}, 0);
    GuiWindow *c = child_of(m, (RECT) {224, 243, 284, 263}, 0);
    GuiWindow *inner = child_of(c, (RECT) {230, 250, 240, 260}, 0);

    host_expect("c moves under p", gui_window_set_parent(&windows, c, p));
    host_expect("its parent is p, and it is p's top child",
                gui_window_parent(&windows, c) == p && gui_window_child_at(&windows, p, 0) == c);
    host_expect("m keeps only e", gui_window_child_at(&windows, m, 0) == e &&
                                      gui_window_child_at(&windows, m, 1) == NULL);
    host_expect("its own child comes with it", gui_window_root(&windows, inner) == p);
    host_expect("nothing moved on the screen",
                c->window.left == 224 && c->window.top == 243 && inner->window.left == 230);
    host_expect("p's family paints after p",
                gui_window_next_in_paint_order(&windows, p) == c &&
                    gui_window_next_in_paint_order(&windows, c) == inner);

    host_expect("c goes to the desktop", gui_window_set_parent(&windows, c, NULL));
    host_expect("on top of every window", gui_window_at_depth(&windows, 0) == c &&
                                              gui_window_parent(&windows, c) == NULL &&
                                              gui_window_child_at(&windows, p, 0) == NULL);
    host_expect("still with its child", gui_window_parent(&windows, inner) == c);

    host_expect("p goes into m", gui_window_set_parent(&windows, p, m));
    host_expect(
        "as m's top child, out of the system's order",
        gui_window_child_at(&windows, m, 0) == p && gui_window_child_at(&windows, m, 1) == e &&
            gui_window_at_depth(&windows, 0) == c && gui_window_at_depth(&windows, 1) == m &&
            gui_window_at_depth(&windows, 2) == NULL);

    host_expect("m cannot go into p, its own child", !gui_window_set_parent(&windows, m, p));
    host_expect("nor into itself", !gui_window_set_parent(&windows, m, m));
    host_expect("and stays where it was", gui_window_parent(&windows, m) == NULL &&
                                              gui_window_at_depth(&windows, 1) == m &&
                                              gui_window_parent(&windows, p) == m);
}

/* Whether painting meets these windows in turn, each once, and then ends. */
static bool painted_in_turn(const GuiWindow *const *expected, uint32_t count)
{
    const GuiWindow *window = gui_window_next_in_paint_order(&windows, NULL);

    for (uint32_t index = 0; index < count; index++) {
        if (window != expected[index]) {
            return false;
        }
        window = gui_window_next_in_paint_order(&windows, window);
    }

    return window == NULL;
}

/*
 * A window that owns others may be made a child since. It has left the
 * system's order, and neither raising what it owns nor asking what that would
 * change brings it back: painting would then go round the two families for
 * ever, or leave some of their windows out.
 */
static void test_owner_made_child(void)
{
    gui_windows_init(&windows);

    GuiWindow *owner = shown(PID_A, (RECT) {20, 20, 220, 170});
    GuiWindow *box = shown(PID_A, (RECT) {240, 20, 440, 170});
    const GuiWindow *const nested[] = {box, owner};

    box->owner_hwnd = owner->hwnd;
    host_expect("an owner goes into the window it owns",
                gui_window_set_parent(&windows, owner, box));
    host_expect("raising that one would change nothing", !gui_window_raise_changes(&windows, box));
    host_expect("  and asking has changed nothing", painted_in_turn(nested, 2));
    gui_window_raise(&windows, box);
    host_expect("  nor has raising it", painted_in_turn(nested, 2));

    gui_windows_init(&windows);

    GuiWindow *frame = shown(PID_A, (RECT) {20, 20, 420, 320});

    owner = shown(PID_A, (RECT) {40, 60, 200, 160});
    box = shown(PID_A, (RECT) {100, 100, 300, 200});

    const GuiWindow *const frame_first[] = {frame, owner, box};
    const GuiWindow *const box_first[] = {box, frame, owner};

    box->owner_hwnd = owner->hwnd;
    host_expect("an owner goes into a third window", gui_window_set_parent(&windows, owner, frame));
    gui_window_raise(&windows, frame);
    host_expect("  which goes up with it, and not with what it owns",
                painted_in_turn(frame_first, 3));
    host_expect("raising what it owns would change the order",
                gui_window_raise_changes(&windows, box));
    host_expect("  and asking has not", painted_in_turn(frame_first, 3));
    gui_window_raise(&windows, box);
    host_expect("  and raising it moves it alone", painted_in_turn(box_first, 3));
    gui_window_raise(&windows, frame);
    host_expect("  until the third window is raised again", painted_in_turn(frame_first, 3));

    gui_windows_init(&windows);

    GuiWindow *other = shown(PID_A, (RECT) {300, 20, 500, 170});

    frame = shown(PID_A, (RECT) {20, 20, 420, 320});
    owner = shown(PID_A, (RECT) {200, 200, 400, 400});

    GuiWindow *middle = shown(PID_A, (RECT) {40, 60, 200, 160});

    box = shown(PID_A, (RECT) {100, 100, 300, 200});

    const GuiWindow *const all_up[] = {box, owner, other, frame, middle};

    middle->owner_hwnd = owner->hwnd;
    box->owner_hwnd = middle->hwnd;
    host_expect("the middle one of three goes into a fourth window",
                gui_window_set_parent(&windows, middle, frame));
    gui_window_raise(&windows, other);
    gui_window_raise(&windows, box);
    host_expect("  and the last one's raise still takes the first up", painted_in_turn(all_up, 5));
}

/*
 * The menu's window is out of the order while no menu is open, and may own a
 * popup made while one was. Raising that popup leaves it out, and asking what
 * a raise would change, of the popup or of the menu's window itself, leaves
 * the order as it was: no window comes into it twice.
 */
static void test_owner_out_of_order(void)
{
    gui_windows_init(&windows);

    GuiWindow *menu = gui_window_create_system(&windows);
    GuiWindow *box = shown(PID_A, (RECT) {100, 100, 300, 200});
    GuiWindow *low = shown(PID_A, (RECT) {20, 20, 220, 170});
    GuiWindow *high = shown(PID_A, (RECT) {240, 20, 440, 170});
    const GuiWindow *const box_last[] = {high, low, box};
    const GuiWindow *const box_first[] = {box, high, low};

    box->owner_hwnd = menu->hwnd;
    host_expect("raising a closed menu's popup would change the order",
                gui_window_raise_changes(&windows, box));
    host_expect("  and asking has not", painted_in_turn(box_last, 3));
    gui_window_raise(&windows, box);
    host_expect("  and raising it moves it alone",
                painted_in_turn(box_first, 3) && !gui_window_stacked(&windows, menu));

    host_expect("raising the menu's window would change the order",
                gui_window_raise_changes(&windows, menu));
    host_expect("  and asking has not",
                painted_in_turn(box_first, 3) && !gui_window_stacked(&windows, menu));
}

/*
 * A program may put the window of its open menu inside one of its own. That
 * window is the system's, and the next menu's too: closed, it belongs to no
 * family, so it comes back into the order as the top-level window it was made.
 */
static void test_menu_window_put_inside(void)
{
    /* The system's windows are made once, and the table keeps their names when it starts again. */
    memset(&windows, 0, sizeof(windows));
    gui_windows_init(&windows);

    GuiWindow *menu = gui_window_create_system(&windows);
    GuiWindow *low = shown(PID_A, (RECT) {20, 20, 220, 170});
    GuiWindow *high = shown(PID_A, (RECT) {240, 20, 440, 170});
    const GuiWindow *const inside[] = {high, low, menu};
    const GuiWindow *const closed[] = {high, low};
    const GuiWindow *const opened[] = {menu, high, low};

    gui_window_stack(&windows, menu, true);
    host_expect("an open menu's window goes into another",
                gui_window_set_parent(&windows, menu, low) && painted_in_turn(inside, 3));
    gui_window_stack(&windows, menu, false);
    host_expect("  and leaves it as the menu closes",
                gui_window_parent(&windows, menu) == NULL && painted_in_turn(closed, 2));
    gui_window_stack(&windows, menu, true);
    host_expect("  and is above every window at the next menu", painted_in_turn(opened, 3));
}

/* A closed menu's window has a handle and no place in the order: behind it is on top. */
static void test_behind_none_in_the_order(void)
{
    memset(&windows, 0, sizeof(windows));
    gui_windows_init(&windows);

    GuiWindow *closed = gui_window_create_system(&windows);
    GuiWindow *a = gui_window_create(&windows, PID_A, TID_A);
    GuiWindow *b = gui_window_create(&windows, PID_A, TID_A);

    host_expect(
        "a window put behind it goes on top",
        gui_window_put_behind(&windows, a, closed->hwnd) && gui_window_at_depth(&windows, 0) == a &&
            gui_window_at_depth(&windows, 1) == b && gui_window_at_depth(&windows, 2) == NULL);
    host_expect("and has not moved the next time",
                !gui_window_put_behind(&windows, a, closed->hwnd));
}

/* A field small enough to look at every pixel of it. */
#define FIELD_WIDTH 64
#define FIELD_HEIGHT 48

/* A triangle down to the right, a column narrower at each row, and an area with a hole. */
#define TRIANGLE_ROWS 24

static RECT triangle_rects[TRIANGLE_ROWS];
static RECT ring_rects[] = {{0, 0, 20, 4}, {0, 4, 4, 16}, {16, 4, 20, 16}, {0, 16, 20, 20}};
static GuiRgn triangle = {triangle_rects, TRIANGLE_ROWS, TRIANGLE_ROWS, {0, 0, 24, 24}};
static GuiRgn ring = {ring_rects, 4, 4, {0, 0, 20, 20}};

/* Whether a window and every parent of it let it show at a point, whatever lies over it. */
static bool lets_show(const GuiWindow *window, int32_t x, int32_t y)
{
    for (const GuiWindow *parent = gui_window_parent(&windows, window); parent != NULL;
         parent = gui_window_parent(&windows, parent)) {
        if (!gui_window_holds(parent, x, y) || x < parent->client.left ||
            x >= parent->client.right || y < parent->client.top || y >= parent->client.bottom) {
            return false;
        }
    }

    return gui_window_holds(window, x, y);
}

/*
 * Whether the visible region of @p window holds exactly the pixels where it
 * shows and none of @p over, the windows on it that it does not draw through,
 * does.
 */
static bool shows_beside(const GuiWindow *window, GuiWindow *const *over, uint32_t count)
{
    GuiRegion region;

    gui_window_visible_region(&windows, window, (RECT) {0, 0, FIELD_WIDTH, FIELD_HEIGHT}, &region);
    for (int32_t y = 0; y < FIELD_HEIGHT; y++) {
        for (int32_t x = 0; x < FIELD_WIDTH; x++) {
            bool expected = lets_show(window, x, y);

            for (uint32_t index = 0; index < count; index++) {
                expected = expected && !lets_show(over[index], x, y);
            }
            if (gui_region_contains(&region, x, y) != expected) {
                return false;
            }
        }
    }

    return region.dropped == 0;
}

/* A window with a shape shows, covers and is found only where the shape has pixels. */
static void test_shapes(void)
{
    GuiRegion region;

    for (int32_t row = 0; row < TRIANGLE_ROWS; row++) {
        triangle_rects[row] = (RECT) {row, row, TRIANGLE_ROWS, row + 1};
    }
    gui_windows_init(&windows);

    GuiWindow *below = shown(PID_A, (RECT) {0, 0, 40, 40});
    GuiWindow *shaped = shown(PID_B, (RECT) {10, 8, 34, 32});

    below->client = below->window;
    below->style = WS_CLIPCHILDREN;
    shaped->client = (RECT) {12, 12, 34, 32};
    shaped->shape = &triangle;

    host_expect("a window is where its shape is",
                gui_window_holds(shaped, 10, 8) && gui_window_holds(shaped, 33, 31) &&
                    !gui_window_holds(shaped, 10, 9) && !gui_window_holds(shaped, 34, 8));
    host_expect("it shows its shape", shows_beside(shaped, NULL, 0));
    host_expect("the one below shows beside it", shows_beside(below, &shaped, 1));
    host_expect("a click on the shape is its own",
                gui_window_from_point(&windows, 33, 31) == shaped);
    host_expect("and beside it goes below", gui_window_from_point(&windows, 10, 31) == below);

    GuiWindow *child = child_of(shaped, (RECT) {12, 12, 30, 30}, WS_CLIPSIBLINGS);
    GuiWindow *ringed = child_of(below, (RECT) {2, 2, 22, 22}, WS_CLIPSIBLINGS);

    host_expect("its shape cuts its children too", shows_beside(child, NULL, 0));
    host_expect("a click there goes below as well",
                gui_window_from_point(&windows, 12, 20) == ringed);

    ringed->shape = &ring;
    host_expect("a child has a shape of its own", shows_beside(ringed, &shaped, 1));

    GuiWindow *over[] = {shaped, ringed};

    host_expect("its parent shows through the hole", shows_beside(below, over, 2));
    host_expect("a click in the hole is the parent's",
                gui_window_from_point(&windows, 9, 15) == below &&
                    gui_window_from_point(&windows, 3, 3) == ringed);

    GuiWindow *under = child_of(below, (RECT) {0, 0, 30, 30}, WS_CLIPSIBLINGS);

    host_expect("so does a sibling under it", shows_beside(under, over, 2));
    host_expect("which the hole's click finds",
                gui_window_below_at(&windows, ringed, 9, 15) == under &&
                    gui_window_from_point(&windows, 9, 15) == under);

    gui_window_own_region(shaped, (RECT) {0, 0, 20, FIELD_HEIGHT}, &region);
    host_expect("what is its own inside a limit",
                gui_region_contains(&region, 10, 8) && !gui_region_contains(&region, 20, 8) &&
                    !gui_region_contains(&region, 10, 9) && gui_region_contains(&region, 19, 17));

    gui_window_desktop_region(&windows, (RECT) {30, 0, 64, 48}, (RECT) {0, 0, 64, 48}, &region);
    host_expect("the desktop shows past them all",
                gui_region_contains(&region, 40, 8) && !gui_region_contains(&region, 39, 8));
    gui_window_raise(&windows, shaped);
    below->visible = false;
    gui_window_desktop_region(&windows, (RECT) {0, 0, 64, 48}, (RECT) {0, 0, 64, 48}, &region);
    host_expect("and beside the shape with nothing below it",
                gui_region_contains(&region, 10, 9) && !gui_region_contains(&region, 10, 8) &&
                    !gui_region_contains(&region, 33, 31));
}

void test_gui_window(void)
{
    test_class_scope();
    test_system_classes();
    test_unnamed_class();
    test_class_modules();
    test_class_forget();
    test_class_many();
    test_class_full();
    test_window_handles();
    test_slot_reuse();
    test_window_list();
    test_window_bands();
    test_window_owners();
    test_stacking();
    test_owned_stacking();
    test_topmost_band();
    test_families_placed();
    test_placed_alone();
    test_owners_in_a_circle();
    test_icon_places();
    test_default_places();
    test_visible_region();
    test_children();
    test_child_region();
    test_frame();
    test_box_sizes();
    test_set_parent();
    test_owner_made_child();
    test_owner_out_of_order();
    test_menu_window_put_inside();
    test_behind_none_in_the_order();
    test_below_at();
    test_shapes();
}
