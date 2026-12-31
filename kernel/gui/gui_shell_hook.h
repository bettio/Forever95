/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_SHELL_HOOK_H_
#define _GUI_SHELL_HOOK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_window.h"

/*
 * The windows a shell registered with SHELL32's RegisterShellHook (#181),
 * by role: one that hears what happens to the windows on the desktop
 * (type 1), the shell's own desktop, which USER asks to take the activation
 * when a program ends holding it (type 2, "progman"), and the task list,
 * which also hears Ctrl+Esc (type 3, "taskman"). A window keeps every role
 * it was given until type 0 or its end forgets it (ADR-216). Pure, so the
 * host tests it.
 */
#define GUI_SHELL_HOOK_CAPACITY 8U

#define GUI_SHELL_LISTENS 0x1U
#define GUI_SHELL_PROGMAN 0x2U
#define GUI_SHELL_TASKMAN 0x4U

typedef struct GuiShellHook
{
    uint32_t hwnd;
    uint32_t roles;
} GuiShellHook;

typedef struct GuiShellHooks
{
    GuiShellHook hooks[GUI_SHELL_HOOK_CAPACITY];
    uint32_t count;
} GuiShellHooks;

void gui_shell_hooks_init(GuiShellHooks *hooks);

/**
 * @brief Give a window a role, in the order the windows came
 *
 * @return false when the table is full and the window was not in it
 */
bool gui_shell_hooks_add(GuiShellHooks *hooks, uint32_t hwnd, uint32_t role);

/** @brief Forget a window's every role; nothing when it had none */
void gui_shell_hooks_forget(GuiShellHooks *hooks, uint32_t hwnd);

/**
 * @brief The @p index'th window with any of @p roles, in the order they came, or 0
 */
uint32_t gui_shell_hooks_nth(const GuiShellHooks *hooks, uint32_t roles, uint32_t index);

/** @brief How many windows have any of @p roles */
uint32_t gui_shell_hooks_count(const GuiShellHooks *hooks, uint32_t roles);

/**
 * @brief Whether the shell is told of a window, and so whether it has a button
 *        in the taskbar: a top-level window owned by nothing and no tool window
 *        (Q83TRAY, Q84HOOK: owned and tool windows tell nothing), and any that
 *        asks for it with WS_EX_APPWINDOW (95B)
 *
 * One made for Windows 3.x goes by its frame instead (Q121BAR): a bit of
 * WS_CAPTION with a system menu or a minimize box, on it and not on its
 * owner. So a form whose program keeps a bare window behind it has a button,
 * and the bare window none.
 *
 * @param owner The window that owns it, or NULL
 */
bool gui_shell_listed(const GuiWindow *window, const GuiWindow *owner);

/**
 * @brief Whose button stands for a window that is active now (Q95HOOK2, Q121BAR)
 *
 * Itself where it has asked for one, else the window at the end of its owners,
 * so that a program's button is pushed while a box of the program's is active
 * too. A program made for Windows 3.x says its own window first only where
 * the one at the end has no such frame, and says nothing where it has none
 * either, or 0 for a tool window.
 *
 * @param owner The window that owns it, or NULL
 * @param top The window at the end of its owners, itself with none
 * @param named_out The window told of, 0 where none has a button
 *
 * @return false when the shell hears nothing of it
 */
bool gui_shell_active(const GuiWindow *window, const GuiWindow *owner, const GuiWindow *top,
                      uint32_t *named_out);

#ifdef __cplusplus
}
#endif

#endif
