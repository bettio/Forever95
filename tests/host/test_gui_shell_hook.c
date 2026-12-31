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
    GuiWindow owner;

    memset(&window, 0, sizeof(window));
    memset(&owner, 0, sizeof(owner));
    host_expect("a top-level window", gui_shell_listed(&window, NULL));
    host_expect("not an owned one", !gui_shell_listed(&window, &owner));
    window.ex_style = WS_EX_TOOLWINDOW;
    host_expect("nor a tool window", !gui_shell_listed(&window, NULL));
    window.ex_style = WS_EX_TOOLWINDOW | WS_EX_APPWINDOW;
    host_expect("but a tool window that asks", gui_shell_listed(&window, NULL));
    window.ex_style = WS_EX_APPWINDOW;
    host_expect("and an owned one that asks", gui_shell_listed(&window, &owner));
    window.parent = 0x286;
    host_expect("never a child", !gui_shell_listed(&window, NULL));
}

/*
 * One of a program for Windows 3.x by its frame, whoever owns it but for a
 * window with such a frame (Q121BAR).
 */
static void test_listed_before_95(void)
{
    GuiWindow window;
    GuiWindow owner;

    memset(&window, 0, sizeof(window));
    memset(&owner, 0, sizeof(owner));
    window.before_95 = true;
    host_expect("3.x: a bare one not", !gui_shell_listed(&window, NULL));
    window.style = WS_CAPTION;
    host_expect("3.x: nor one with a caption alone", !gui_shell_listed(&window, NULL));
    window.style = WS_SYSMENU | WS_MINIMIZEBOX;
    host_expect("3.x: nor one without any", !gui_shell_listed(&window, NULL));
    window.style = WS_BORDER | WS_SYSMENU;
    host_expect("3.x: half a caption's bits and a system menu", gui_shell_listed(&window, NULL));
    window.style = (WS_CAPTION & ~WS_BORDER) | WS_MINIMIZEBOX;
    host_expect("3.x: the other half and a minimize box", gui_shell_listed(&window, NULL));
    host_expect("3.x: owned by a bare one too", gui_shell_listed(&window, &owner));
    owner.style = WS_CAPTION | WS_SYSMENU;
    host_expect("3.x: not by one with such a frame", !gui_shell_listed(&window, &owner));
    window.ex_style = WS_EX_TOOLWINDOW;
    host_expect("3.x: a tool window not", !gui_shell_listed(&window, NULL));
    window.ex_style |= WS_EX_APPWINDOW;
    host_expect("3.x: one that asks, whatever it is", gui_shell_listed(&window, &owner));
}

/* Whose button is pushed for a window that is active, and when nothing is said at all. */
static void test_active(void)
{
    GuiWindow window;
    GuiWindow top;
    uint32_t named = 0;

    memset(&window, 0, sizeof(window));
    memset(&top, 0, sizeof(top));
    window.hwnd = 0x282;
    top.hwnd = 0x286;
    host_expect("nothing while the one that stands for it is hidden",
                !gui_shell_active(&window, &top, &top, &named));
    top.visible = true;
    host_expect("the one at the end of its owners",
                gui_shell_active(&window, &top, &top, &named) && named == 0x286);
    window.ex_style = WS_EX_APPWINDOW;
    host_expect("itself where it asks",
                gui_shell_active(&window, &top, &top, &named) && named == 0x282);
    window.ex_style = 0;
    top.ex_style = WS_EX_TOOLWINDOW;
    host_expect("nobody for a tool window",
                gui_shell_active(&window, &top, &top, &named) && named == 0);

    window.before_95 = true;
    top.ex_style = 0;
    host_expect("3.x: nothing said for two bare ones",
                !gui_shell_active(&window, &top, &top, &named));
    window.style = WS_CAPTION | WS_SYSMENU;
    host_expect("3.x: itself over a bare one",
                gui_shell_active(&window, &top, &top, &named) && named == 0x282);
    window.ex_style = WS_EX_TOOLWINDOW;
    host_expect("3.x: nobody for a tool window over a bare one",
                gui_shell_active(&window, &top, &top, &named) && named == 0);
    top.style = WS_CAPTION | WS_SYSMENU;
    host_expect("3.x: the one at the end where it has the frame",
                gui_shell_active(&window, &top, &top, &named) && named == 0x286);
}

void test_gui_shell_hook(void)
{
    test_roles();
    test_full();
    test_listed();
    test_listed_before_95();
    test_active();
}
