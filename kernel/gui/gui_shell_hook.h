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
 * @brief Whether the shell is told of a window: a top-level window owned by
 *        nothing and no tool window (Q83TRAY, Q84HOOK: owned and tool windows
 *        tell nothing), and any that asks for it with WS_EX_APPWINDOW (95B)
 */
bool gui_shell_listed(const GuiWindow *window);

#ifdef __cplusplus
}
#endif

#endif
