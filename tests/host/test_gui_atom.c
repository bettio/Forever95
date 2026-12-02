/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The registered message names, with Q25NLS's relations: past the class
 * atoms, the same name the same number whatever its case, a new name a
 * higher one, and no number for "". Then the limits: the longest name kept,
 * and a full table.
 */

#include "host_test.h"

#include <string.h>

#include "gui_atom.h"

static GuiAtomTable table;

void test_gui_atom(void)
{
    char name[GUI_ATOM_NAME_SIZE + 1];

    gui_atom_init(&table);

    uint16_t first = gui_atom_add(&table, "Q25_message");

    host_expect_u32("the first number", first, GUI_ATOM_FIRST);
    host_expect("its name", gui_atom_name(&table, first) != NULL &&
                                strcmp(gui_atom_name(&table, first), "Q25_message") == 0);
    host_expect("no name below the first", gui_atom_name(&table, first - 1) == NULL);
    host_expect("none past the last given", gui_atom_name(&table, first + 1) == NULL);
    host_expect("past the class atoms", first >= 0xC000 + 32);
    host_expect_u32("the same again", gui_atom_add(&table, "Q25_message"), first);
    host_expect_u32("the same in another case", gui_atom_add(&table, "q25_MESSAGE"), first);
    host_expect("another name, higher", gui_atom_add(&table, "Q25_other") > first);
    host_expect_u32("no number for nothing", gui_atom_add(&table, ""), 0);
    host_expect_u32("1252's case pairs fold too", gui_atom_add(&table, "\xC9t\xE9"),
                    gui_atom_add(&table, "\xE9T\xC9"));

    memset(name, 'n', GUI_ATOM_NAME_SIZE - 1);
    name[GUI_ATOM_NAME_SIZE - 1] = '\0';
    host_expect("the longest name kept", gui_atom_add(&table, name) != 0);
    memset(name, 'm', GUI_ATOM_NAME_SIZE);
    name[GUI_ATOM_NAME_SIZE] = '\0';
    host_expect_u32("one longer is refused", gui_atom_add(&table, name), 0);

    for (uint32_t index = 0; table.count < GUI_ATOM_CAPACITY; index++) {
        char filler[16];

        memset(filler, 0, sizeof(filler));
        filler[0] = 'f';
        filler[1] = (char) ('a' + index % 26);
        filler[2] = (char) ('a' + index / 26);
        host_expect("a name while there is room", gui_atom_add(&table, filler) != 0);
    }
    host_expect_u32("a full table gives nothing new", gui_atom_add(&table, "one more"), 0);
    host_expect_u32("but still knows its names", gui_atom_add(&table, "Q25_MESSAGE"), first);
}
