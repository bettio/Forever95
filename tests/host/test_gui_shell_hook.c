/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_shell_hook.h"

static GuiShellHooks hooks;

/* A window keeps every role it is given, in the order the windows came, until it is forgotten. */
static void test_roles(void)
{
    gui_shell_hooks_init(&hooks);
    host_expect("a listener", gui_shell_hooks_add(&hooks, 0x282, GUI_SHELL_LISTENS));
    host_expect("the desktop", gui_shell_hooks_add(&hooks, 0x286, GUI_SHELL_PROGMAN));
    host_expect("the tray, as the task list too",
                gui_shell_hooks_add(&hooks, 0x28A, GUI_SHELL_TASKMAN) &&
                    gui_shell_hooks_add(&hooks, 0x28A, GUI_SHELL_LISTENS));
    host_expect_u32("two hear what happens", gui_shell_hooks_count(&hooks, GUI_SHELL_LISTENS), 2);
    host_expect_u32("the first that hears",
                    gui_shell_hooks_nth(&hooks, GUI_SHELL_LISTENS | GUI_SHELL_TASKMAN, 0), 0x282);
    host_expect_u32("the second",
                    gui_shell_hooks_nth(&hooks, GUI_SHELL_LISTENS | GUI_SHELL_TASKMAN, 1), 0x28A);
    host_expect_u32("and no third",
                    gui_shell_hooks_nth(&hooks, GUI_SHELL_LISTENS | GUI_SHELL_TASKMAN, 2), 0);
    host_expect_u32("one desktop", gui_shell_hooks_nth(&hooks, GUI_SHELL_PROGMAN, 0), 0x286);

    gui_shell_hooks_forget(&hooks, 0x282);
    host_expect_u32("a forgotten window hears nothing",
                    gui_shell_hooks_nth(&hooks, GUI_SHELL_LISTENS, 0), 0x28A);
    gui_shell_hooks_forget(&hooks, 0x9999);
    host_expect_u32("forgetting a stranger changes nothing", hooks.count, 2);
}

static void test_full(void)
{
    gui_shell_hooks_init(&hooks);
    for (uint32_t index = 0; index < GUI_SHELL_HOOK_CAPACITY; index++) {
        gui_shell_hooks_add(&hooks, 0x282 + 4U * index, GUI_SHELL_LISTENS);
    }
    host_expect("a full table refuses a new window",
                !gui_shell_hooks_add(&hooks, 0x502, GUI_SHELL_LISTENS));
    host_expect("but gives a role to one it holds",
                gui_shell_hooks_add(&hooks, 0x282, GUI_SHELL_TASKMAN) &&
                    gui_shell_hooks_count(&hooks, GUI_SHELL_TASKMAN) == 1);
}

/*
 * The shell hears of top-level windows owned by nothing that are no tool
 * windows, and of the others that ask for it, but never of a child.
 */
static void test_listed(void)
{
    GuiWindow window;

    memset(&window, 0, sizeof(window));
    host_expect("a top-level window", gui_shell_listed(&window));
    window.owner_hwnd = 0x282;
    host_expect("not an owned one", !gui_shell_listed(&window));
    window.owner_hwnd = 0;
    window.ex_style = WS_EX_TOOLWINDOW;
    host_expect("nor a tool window", !gui_shell_listed(&window));
    window.ex_style = WS_EX_TOOLWINDOW | WS_EX_APPWINDOW;
    host_expect("but a tool window that asks", gui_shell_listed(&window));
    window.ex_style = WS_EX_APPWINDOW;
    window.owner_hwnd = 0x282;
    host_expect("and an owned one that asks", gui_shell_listed(&window));
    window.owner_hwnd = 0;
    window.parent = 0x286;
    host_expect("never a child", !gui_shell_listed(&window));
}

void test_gui_shell_hook(void)
{
    test_roles();
    test_full();
    test_listed();
}
