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

/* The frame that made a window a program's own before Windows 95: one that can be put away. */
static bool framed(const GuiWindow *window)
{
    return (window->style & WS_CAPTION) != 0 &&
           (window->style & (WS_SYSMENU | WS_MINIMIZEBOX)) != 0;
}

bool gui_shell_listed(const GuiWindow *window, const GuiWindow *owner)
{
    if (window->parent != 0) {
        return false;
    }
    if ((window->ex_style & WS_EX_APPWINDOW) != 0) {
        return true;
    }
    if ((window->ex_style & WS_EX_TOOLWINDOW) != 0) {
        return false;
    }

    return window->before_95 ? framed(window) && (owner == NULL || !framed(owner)) : owner == NULL;
}

bool gui_shell_active(const GuiWindow *window, const GuiWindow *owner, const GuiWindow *top,
                      uint32_t *named_out)
{
    if (!top->visible) {
        return false;
    }

    if (!window->before_95) {
        bool own = gui_shell_listed(window, owner);

        *named_out = own ? window->hwnd : gui_shell_listed(top, NULL) ? top->hwnd : 0;
        return true;
    }

    const GuiWindow *named = framed(top) ? top : window;
    bool tool = (named->ex_style & WS_EX_TOOLWINDOW) != 0;

    *named_out = !tool && (named == top || gui_shell_listed(named, owner)) ? named->hwnd : 0;

    return tool || framed(named);
}
