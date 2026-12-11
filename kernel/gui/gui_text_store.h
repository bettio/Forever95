/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_TEXT_STORE_H_
#define _GUI_TEXT_STORE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Window texts longer than a window's title holds (ADR-284), kept in runs of
 * blocks in one store made once: in the kernel from frames taken at boot, in
 * host tests from an array, as menus' items are kept (ADR-212). A run holds
 * a text and its terminator. It grows where it is while the blocks after it
 * are free and moves to the first free run that fits when they are not, so a
 * text's address is good only until its run next grows; it shrinks in place.
 * A store with no room is what Windows 95's full USER heap is: the text is
 * left empty (Q102WTXT, 40,000 characters). Its size is PROVISIONAL.
 */
#define GUI_TEXT_BLOCK 64U
#define GUI_TEXT_STORE_SIZE (256U * 1024U)
#define GUI_TEXT_BLOCKS (GUI_TEXT_STORE_SIZE / GUI_TEXT_BLOCK)

/* Where a text is kept, no blocks for nowhere. */
typedef struct GuiTextRun
{
    uint16_t first;
    uint16_t blocks;
} GuiTextRun;

typedef struct GuiTextStore
{
    char *bytes;
    uint32_t blocks;
    /* One bit a block, set while a run holds it. */
    uint32_t taken[GUI_TEXT_BLOCKS / 32U];
} GuiTextStore;

/**
 * @brief Make @p store empty over @p size bytes at @p bytes
 *
 * At most GUI_TEXT_STORE_SIZE are used; NULL makes a store with no room.
 */
void gui_text_store_init(GuiTextStore *store, char *bytes, uint32_t size);

/**
 * @brief Give @p run room for @p size bytes, keeping what it holds
 *
 * @return false when the store has no such room, @p run left as it was
 */
bool gui_text_store_reserve(GuiTextStore *store, GuiTextRun *run, uint32_t size);

/** @brief Give @p run's blocks back; it holds nothing after */
void gui_text_store_release(GuiTextStore *store, GuiTextRun *run);

/** @brief The bytes @p run holds, NULL for an empty run */
char *gui_text_store_at(const GuiTextStore *store, GuiTextRun run);

/** @brief How many blocks runs hold, for the census of what is left */
uint32_t gui_text_store_used(const GuiTextStore *store);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_TEXT_STORE_H_ */
