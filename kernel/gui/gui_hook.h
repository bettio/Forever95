/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_HOOK_H_
#define _GUI_HOOK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The window system's hooks: a program's procedure installed on the chain
 * of one hook type, for one thread or for every thread. A chain is called
 * at its head, the hook most recently installed; each hook passes the call
 * on with CallNextHookEx or does not. A thread's own hooks come before the
 * hooks of every thread (PROVISIONAL: NT's order; Windows 95's is not
 * measured).
 */
#define GUI_HOOK_CAPACITY 32U

/*
 * The hook types built: the message filters, and WH_GETMESSAGE and WH_CBT on
 * a thread of the caller's own (ADR-248).
 */
#define GUI_WH_MSGFILTER (-1)
#define GUI_WH_GETMESSAGE 3
#define GUI_WH_CBT 5
#define GUI_WH_SYSMSGFILTER 6

typedef struct GuiHook
{
    uint32_t handle;
    int32_t type;
    uint32_t procedure;
    /* The process and thread that installed it. */
    uint32_t owner_pid;
    uint32_t owner_tid;
    /* The thread whose chain it is on, or 0 for every thread's. */
    uint32_t thread;
    /* When it was installed: the larger, the nearer its chain's head. */
    uint32_t order;
    bool used;
} GuiHook;

typedef struct GuiHooks
{
    GuiHook hooks[GUI_HOOK_CAPACITY];
    /* Bumped each time a slot is freed, so that a handle never names another hook. */
    uint16_t generations[GUI_HOOK_CAPACITY];
    uint32_t next_order;
} GuiHooks;

/** @brief No hooks */
void gui_hooks_init(GuiHooks *hooks);

/**
 * @brief Install a hook at the head of its chain
 *
 * @param thread The thread whose chain, or 0 for every thread's
 * @return Its handle, or 0 when there is no room
 */
uint32_t gui_hooks_install(GuiHooks *hooks, int32_t type, uint32_t procedure, uint32_t pid,
                           uint32_t tid, uint32_t thread);

/** @brief Take a hook off its chain; false when the handle names none */
bool gui_hooks_remove(GuiHooks *hooks, uint32_t handle);

/** @brief The hook a handle names, or NULL */
const GuiHook *gui_hooks_find(const GuiHooks *hooks, uint32_t handle);

/** @brief The head of a type's chain as thread @p tid has it, or NULL for an empty one */
const GuiHook *gui_hooks_first(const GuiHooks *hooks, int32_t type, uint32_t tid);

/**
 * @brief The hook after @p handle on the chain thread @p tid has, or NULL
 *        at its end or for a handle that names no hook
 */
const GuiHook *gui_hooks_after(const GuiHooks *hooks, uint32_t handle, uint32_t tid);

/** @brief Take off every hook a process installed */
void gui_hooks_release_owner(GuiHooks *hooks, uint32_t pid);

/** @brief Take off every hook on a thread's own chain, whoever installed it */
void gui_hooks_release_thread(GuiHooks *hooks, uint32_t tid);

/** @brief How many hooks are installed */
uint32_t gui_hooks_live(const GuiHooks *hooks);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_HOOK_H_ */
