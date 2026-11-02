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

static GuiPropKey named(const char *name)
{
    GuiPropKey key = {name, 0};

    return key;
}

static GuiPropKey atom(uint16_t number)
{
    GuiPropKey key = {NULL, number};

    return key;
}

void test_gui_prop(void)
{
    char long_name[GUI_PROP_NAME_SIZE + 1];
    uint32_t value = 0x77;

    gui_props_init(&props);

    host_expect("nothing before it is set", !gui_prop_get(&props, 0x282, named("Alpha"), &value));
    host_expect_u32("and the value is left alone", value, 0x77);
    host_expect("set", gui_prop_set(&props, 0x282, named("Alpha"), 0x1111));
    host_expect("read in another case", gui_prop_get(&props, 0x282, named("ALPHA"), &value));
    host_expect_u32("its value", value, 0x1111);
    host_expect("set again in another case", gui_prop_set(&props, 0x282, named("alpha"), 0x2222));
    host_expect_u32("still one entry", gui_props_count(&props), 1);
    host_expect("read", gui_prop_get(&props, 0x282, named("Alpha"), &value));
    host_expect_u32("the new value", value, 0x2222);
    host_expect("not another window's", !gui_prop_get(&props, 0x286, named("Alpha"), &value));

    host_expect("an atom", gui_prop_set(&props, 0x282, atom(0x1234), 0x4444));
    host_expect("read by the atom", gui_prop_get(&props, 0x282, atom(0x1234), &value));
    host_expect_u32("its value", value, 0x4444);
    host_expect("atom 0 is no name", !gui_prop_set(&props, 0x282, atom(0), 1));
    host_expect("an empty name is none", !gui_prop_set(&props, 0x282, named(""), 0x5555));
    host_expect("and finds nothing", !gui_prop_get(&props, 0x282, named(""), &value));
    host_expect("a zero value is kept", gui_prop_set(&props, 0x282, named("Zero"), 0));
    host_expect("and found", gui_prop_get(&props, 0x282, named("Zero"), &value));
    host_expect_u32("as zero", value, 0);
    host_expect("no window has none", !gui_prop_set(&props, 0, named("Alpha"), 1));

    memset(long_name, 'n', GUI_PROP_NAME_SIZE - 1);
    long_name[GUI_PROP_NAME_SIZE - 1] = '\0';
    host_expect("the longest name", gui_prop_set(&props, 0x286, named(long_name), 9));
    memset(long_name, 'n', GUI_PROP_NAME_SIZE);
    long_name[GUI_PROP_NAME_SIZE] = '\0';
    host_expect("one longer is refused", !gui_prop_set(&props, 0x286, named(long_name), 9));

    host_expect("removed", gui_prop_remove(&props, 0x282, named("ALPHA"), &value));
    host_expect_u32("giving its value", value, 0x2222);
    host_expect("gone", !gui_prop_get(&props, 0x282, named("Alpha"), &value));
    host_expect("removed only once", !gui_prop_remove(&props, 0x282, named("Alpha"), &value));

    gui_props_release_window(&props, 0x282);
    host_expect("the window's are gone with it",
                !gui_prop_get(&props, 0x282, atom(0x1234), &value));
    host_expect_u32("another window's stay", gui_props_count(&props), 1);

    for (uint32_t index = 0; gui_props_count(&props) < GUI_PROP_CAPACITY; index++) {
        host_expect("room for one more",
                    gui_prop_set(&props, 0x300, atom((uint16_t) (index + 1)), index));
    }
    host_expect("a full table refuses", !gui_prop_set(&props, 0x300, named("more"), 1));
    host_expect("but replaces", gui_prop_set(&props, 0x300, atom(1), 0xAA));
}
