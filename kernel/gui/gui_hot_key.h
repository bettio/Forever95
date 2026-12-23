/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_HOT_KEY_H_
#define _GUI_HOT_KEY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_table.h"

/* RegisterHotKey's modifiers: every one named is held, and no other (Q113HOTM, modifiers). */
#define GUI_MOD_ALT 0x0001U
#define GUI_MOD_CONTROL 0x0002U
#define GUI_MOD_SHIFT 0x0004U
#define GUI_MOD_WIN 0x0008U

/* A key that is a program's wherever the focus is, a row of a GuiTable. */
typedef struct GuiHotKey
{
    /* The window its message goes to, or 0 for the thread's own queue. */
    uint32_t hwnd;
    uint32_t tid;
    /* The program's number for it, kept whole: 0x10005 is not 5 (Q113HOT, id_big). */
    uint32_t id;
    uint32_t modifiers;
    uint32_t vk;
} GuiHotKey;

/**
 * @brief Give a key to a window, or with none to its thread
 *
 * A key somebody has already is refused, the same window and number again
 * among them (Q113HOT, same_again, same_key). A number the window or thread
 * has names the new key from now on, and lets the old one go (same_id;
 * Q113HOTM, replaced).
 *
 * @return false for a key taken, or no memory
 */
bool gui_hot_key_register(GuiTable *keys, const GuiHotKey *key);

/**
 * @brief Let the key of a window's number go, or with no window the thread's
 *
 * @return false when it has none
 */
bool gui_hot_key_unregister(GuiTable *keys, uint32_t hwnd, uint32_t tid, uint32_t id);

/**
 * @brief Who has a key pressed with these modifiers held, or NULL
 */
const GuiHotKey *gui_hot_key_find(const GuiTable *keys, uint32_t modifiers, uint32_t vk);

/**
 * @brief The modifiers a key state holds, as RegisterHotKey names them
 *
 * @param key_state The keyboard's, GUI_KEY_COUNT bytes
 */
uint32_t gui_hot_key_modifiers(const uint8_t *key_state);

/**
 * @brief Let the keys of a window that goes go with it (Q113HOT, after)
 */
void gui_hot_key_forget_window(GuiTable *keys, uint32_t hwnd);

/**
 * @brief Let the keys of a thread that ends go with it
 */
void gui_hot_key_forget_thread(GuiTable *keys, uint32_t tid);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_HOT_KEY_H_ */
