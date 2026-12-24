/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_shell_hook.h"

#include <stddef.h>

#include "libk.h"

void gui_shell_hooks_init(GuiShellHooks *hooks)
{
    memset(hooks, 0, sizeof(*hooks));
}

static GuiShellHook *find(GuiShellHooks *hooks, uint32_t hwnd)
{
    for (uint32_t index = 0; index < hooks->count; index++) {
        if (hooks->hooks[index].hwnd == hwnd) {
            return &hooks->hooks[index];
        }
    }

    return NULL;
}

bool gui_shell_hooks_add(GuiShellHooks *hooks, uint32_t hwnd, uint32_t role)
{
    GuiShellHook *hook = find(hooks, hwnd);

    if (hook == NULL) {
        if (hooks->count == GUI_SHELL_HOOK_CAPACITY) {
            return false;
        }
        hook = &hooks->hooks[hooks->count++];
        hook->hwnd = hwnd;
        hook->roles = 0;
    }
    hook->roles |= role;

    return true;
}

void gui_shell_hooks_forget(GuiShellHooks *hooks, uint32_t hwnd)
{
    GuiShellHook *hook = find(hooks, hwnd);

    if (hook == NULL) {
        return;
    }

    size_t at = (size_t) (hook - hooks->hooks);

    memmove(hook, hook + 1, (hooks->count - at - 1U) * sizeof(*hook));
    hooks->count--;
}

uint32_t gui_shell_hooks_nth(const GuiShellHooks *hooks, uint32_t roles, uint32_t index)
{
    for (uint32_t at = 0; at < hooks->count; at++) {
        if ((hooks->hooks[at].roles & roles) == 0) {
            continue;
        }
        if (index == 0) {
            return hooks->hooks[at].hwnd;
        }
        index--;
    }

    return 0;
}

uint32_t gui_shell_hooks_count(const GuiShellHooks *hooks, uint32_t roles)
{
    uint32_t count = 0;

    for (uint32_t at = 0; at < hooks->count; at++) {
        if ((hooks->hooks[at].roles & roles) != 0) {
            count++;
        }
    }

    return count;
}

bool gui_shell_listed(const GuiWindow *window)
{
    if (window->parent != 0) {
        return false;
    }

    return (window->ex_style & WS_EX_APPWINDOW) != 0 ||
           (window->owner_hwnd == 0 && (window->ex_style & WS_EX_TOOLWINDOW) == 0);
}
