/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Window properties: set, read in another case, replaced, kept apart by
 * window and by kind of name, removed once, forgotten with their window,
 * and the limits: an empty name, a name too long, atom 0, a full table.
 */

#include "host_test.h"

#include <string.h>

#include "gui_prop.h"

static GuiProps props;

static uint16_t released[GUI_PROP_CAPACITY];
static uint32_t released_count;

static void release(uint16_t atom)
{
    if (released_count < GUI_PROP_CAPACITY) {
        released[released_count] = atom;
    }
    released_count++;
}

void test_gui_prop(void)
{
    uint32_t value = 0x77;
    bool spare = true;
    bool held = true;

    gui_props_init(&props);

    host_expect("nothing before it is set", !gui_prop_get(&props, 0x282, 0xC010, &value));
    host_expect_u32("and the value is left alone", value, 0x77);
    host_expect("set by name, holding its atom",
                gui_prop_set(&props, 0x282, 0xC010, 0x1111, true, &spare) && !spare);
    host_expect("read by the atom", gui_prop_get(&props, 0x282, 0xC010, &value));
    host_expect_u32("its value", value, 0x1111);
    host_expect("set again by name: the new reference is spare",
                gui_prop_set(&props, 0x282, 0xC010, 0x2222, true, &spare) && spare);
    host_expect_u32("still one entry", gui_props_count(&props), 1);
    host_expect("read", gui_prop_get(&props, 0x282, 0xC010, &value));
    host_expect_u32("the new value", value, 0x2222);
    host_expect("set again by atom: nothing spare",
                gui_prop_set(&props, 0x282, 0xC010, 0x2222, false, &spare) && !spare);
    host_expect("not another window's", !gui_prop_get(&props, 0x286, 0xC010, &value));

    host_expect("an integer atom, holding nothing",
                gui_prop_set(&props, 0x282, 0x1234, 0x4444, false, &spare) && !spare);
    host_expect("read by the atom", gui_prop_get(&props, 0x282, 0x1234, &value));
    host_expect_u32("its value", value, 0x4444);
    host_expect("set later by name, it holds that reference",
                gui_prop_set(&props, 0x282, 0x1234, 0x4444, true, &spare) && !spare);
    host_expect("atom 0 is no name", !gui_prop_set(&props, 0x282, 0, 1, false, &spare));
    host_expect("a zero value is kept", gui_prop_set(&props, 0x282, 0xC011, 0, false, &spare));
    host_expect("and found", gui_prop_get(&props, 0x282, 0xC011, &value));
    host_expect_u32("as zero", value, 0);
    host_expect("no window has none", !gui_prop_set(&props, 0, 0xC010, 1, false, &spare));
    host_expect("set on another window", gui_prop_set(&props, 0x286, 0xC012, 9, true, &spare));

    host_expect("removed, giving back its reference",
                gui_prop_remove(&props, 0x282, 0xC010, &value, &held) && held);
    host_expect_u32("and its value", value, 0x2222);
    host_expect("gone", !gui_prop_get(&props, 0x282, 0xC010, &value));
    host_expect("removed only once",
                !gui_prop_remove(&props, 0x282, 0xC010, &value, &held) && !held);
    host_expect("one that held nothing gives nothing back",
                gui_prop_remove(&props, 0x282, 0xC011, &value, &held) && !held);

    uint32_t place = 0;
    uint16_t atom = 0;

    gui_prop_set(&props, 0x282, 0xC013, 0x5555, false, &spare);
    host_expect("the walk begins with one of the window's",
                gui_prop_next(&props, 0x282, &place, &atom, &value));

    uint16_t first = atom;

    gui_prop_remove(&props, 0x282, first, &value, &held);
    host_expect("and goes on when that one was taken off",
                gui_prop_next(&props, 0x282, &place, &atom, &value) && atom != first &&
                    value == (atom == 0xC013 ? 0x5555U : 0x4444U));
    host_expect("past another window's to the end",
                !gui_prop_next(&props, 0x282, &place, &atom, &value));
    place = 0;
    host_expect("no window has none to walk", !gui_prop_next(&props, 0, &place, &atom, &value));
    gui_prop_remove(&props, 0x282, 0xC013, &value, &held);
    gui_prop_set(&props, 0x282, 0x1234, 0x4444, true, &spare);

    released_count = 0;
    gui_props_release_window(&props, 0x282, release);
    host_expect("the window's are gone with it", !gui_prop_get(&props, 0x282, 0x1234, &value));
    host_expect("and the reference one held is given back",
                released_count == 1 && released[0] == 0x1234);
    host_expect_u32("another window's stay", gui_props_count(&props), 1);

    for (uint32_t index = 0; gui_props_count(&props) < GUI_PROP_CAPACITY; index++) {
        host_expect("room for one more",
                    gui_prop_set(&props, 0x300, (uint16_t) (index + 1), index, false, &spare));
    }
    host_expect("a full table refuses",
                !gui_prop_set(&props, 0x300, 0xC020, 1, true, &spare) && !spare);
    host_expect("but replaces", gui_prop_set(&props, 0x300, 1, 0xAA, false, &spare));
}
