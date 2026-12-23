/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stddef.h>

#include "gui_hook.h"

static GuiHooks hooks;

static void hook_chains(void)
{
    gui_hooks_init(&hooks);
    host_expect("no hooks, no chain", gui_hooks_first(&hooks, GUI_WH_MSGFILTER, 7) == NULL);

    uint32_t first = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x401000, 1, 7, 7);
    uint32_t second = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x402000, 1, 7, 7);
    uint32_t global = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x403000, 1, 7, 0);
    uint32_t other = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x404000, 1, 8, 8);
    uint32_t system = gui_hooks_install(&hooks, GUI_WH_SYSMSGFILTER, 0x405000, 1, 7, 0);

    host_expect("each hook has its own handle, none 0",
                first != 0 && second != 0 && global != 0 && other != 0 && system != 0 &&
                    first != second && second != global && global != other && other != system);
    host_expect_u32("five live", gui_hooks_live(&hooks), 5);

    const GuiHook *head = gui_hooks_first(&hooks, GUI_WH_MSGFILTER, 7);

    host_expect("the most recent of the thread's own is the head",
                head != NULL && head->handle == second && head->procedure == 0x402000);
    head = gui_hooks_after(&hooks, second, 7);
    host_expect("then the one before it", head != NULL && head->handle == first);
    head = gui_hooks_after(&hooks, first, 7);
    host_expect("then every thread's", head != NULL && head->handle == global);
    host_expect("and then the end", gui_hooks_after(&hooks, global, 7) == NULL);
    head = gui_hooks_first(&hooks, GUI_WH_MSGFILTER, 9);
    host_expect("a thread with none of its own has every thread's",
                head != NULL && head->handle == global &&
                    gui_hooks_after(&hooks, global, 9) == NULL);
    head = gui_hooks_first(&hooks, GUI_WH_MSGFILTER, 8);
    host_expect("another thread's chain has its own and every thread's",
                head != NULL && head->handle == other &&
                    gui_hooks_after(&hooks, other, 8)->handle == global);
    host_expect("one type's chain has none of another's",
                gui_hooks_first(&hooks, GUI_WH_SYSMSGFILTER, 7)->handle == system &&
                    gui_hooks_after(&hooks, system, 7) == NULL);
    host_expect("a hook on another chain has no next on this one",
                gui_hooks_after(&hooks, other, 7) == NULL);
}

static void hook_handles(void)
{
    gui_hooks_init(&hooks);

    uint32_t hook = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x401000, 1, 7, 7);

    host_expect("a hook is found by its handle", gui_hooks_find(&hooks, hook) != NULL);
    host_expect("and taken off", gui_hooks_remove(&hooks, hook));
    host_expect("once", !gui_hooks_remove(&hooks, hook));
    host_expect("its chain is empty again", gui_hooks_first(&hooks, GUI_WH_MSGFILTER, 7) == NULL);

    uint32_t again = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x401000, 1, 7, 7);

    host_expect("the slot taken again has a new handle", again != 0 && again != hook);
    host_expect("the old handle names nothing",
                gui_hooks_find(&hooks, hook) == NULL && gui_hooks_after(&hooks, hook, 7) == NULL);
    host_expect("nor does a made-up one", gui_hooks_find(&hooks, 0) == NULL &&
                                              gui_hooks_find(&hooks, 0x0D01) == NULL &&
                                              gui_hooks_find(&hooks, 0x12345678) == NULL);

    for (uint32_t index = 1; index < GUI_HOOK_CAPACITY; index++) {
        (void) gui_hooks_install(&hooks, GUI_WH_SYSMSGFILTER, 0x401000, 2, 9, 0);
    }
    host_expect_u32("the table fills", gui_hooks_live(&hooks), GUI_HOOK_CAPACITY);
    host_expect_u32("and then refuses", gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 1, 1, 7, 7), 0);
    gui_hooks_release_owner(&hooks, 2);
    host_expect_u32("a process's hooks go with it", gui_hooks_live(&hooks), 1);
    host_expect("and no one else's", gui_hooks_find(&hooks, again) != NULL);

    uint32_t every = gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x401000, 1, 9, 0);

    (void) gui_hooks_install(&hooks, GUI_WH_GETMESSAGE, 0x401000, 1, 7, 9);
    (void) gui_hooks_install(&hooks, GUI_WH_MSGFILTER, 0x401000, 1, 9, 9);
    gui_hooks_release_thread(&hooks, 9);
    host_expect("a thread's own chain goes with it, whoever set its hooks",
                gui_hooks_first(&hooks, GUI_WH_GETMESSAGE, 9) == NULL &&
                    gui_hooks_first(&hooks, GUI_WH_MSGFILTER, 9)->handle == every);
    host_expect("and no other thread's", gui_hooks_find(&hooks, again) != NULL);
    gui_hooks_release_thread(&hooks, 0);
    host_expect("nor every thread's, which are no one's", gui_hooks_find(&hooks, every) != NULL);
}

void test_gui_hook(void)
{
    hook_chains();
    hook_handles();
}
