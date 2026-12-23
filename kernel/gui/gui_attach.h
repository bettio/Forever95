/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_ATTACH_H_
#define _GUI_ATTACH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_table.h"

/*
 * One thread's input attached to another's, a row of a GuiTable. Threads
 * joined by such pairs, in either direction and through others, share one
 * input: the one of the thread the last pair led to.
 */
typedef struct GuiAttachment
{
    uint32_t from;
    uint32_t to;
    /* How often it was asked for: it holds until it was undone as often (Q113ATT). */
    uint32_t count;
    /* The threads whose input the two share now. */
    uint32_t from_input;
    uint32_t to_input;
} GuiAttachment;

/**
 * @brief Attach a thread's input to another's, once more if it is
 *
 * @return false for no memory
 */
bool gui_attach_add(GuiTable *pairs, uint32_t from, uint32_t to);

/**
 * @brief Undo one gui_attach_add of the same two threads, the same way round
 *
 * @return false when there is none to undo
 */
bool gui_attach_remove(GuiTable *pairs, uint32_t from, uint32_t to);

/**
 * @brief The thread whose input a thread shares: itself when it is attached to none
 */
uint32_t gui_attach_input(const GuiTable *pairs, uint32_t tid);

/**
 * @brief Take a thread that ends out of every pair, however often it was attached
 */
void gui_attach_forget(GuiTable *pairs, uint32_t tid);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_ATTACH_H_ */
