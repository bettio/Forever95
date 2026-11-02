/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_CARET_H_
#define _GUI_CARET_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A thread's caret. Windows keeps one per message queue: CreateCaret gives
 * the thread a new one in place of whatever it had, hidden until ShowCaret;
 * ShowCaret and HideCaret count; SetCaretPos moves it in its window's
 * client. Where it was outlives it, as GetCaretPos still answers once the
 * window that had it lost the focus (Q16EDIT). Pure: the window system
 * draws it and decides when it blinks.
 */

typedef enum
{
    GuiCaretSolid,
    GuiCaretGray
} gui_caret_kind_t;

typedef struct GuiCaret
{
    /* The window it belongs to, or 0 while the thread has none. */
    uint32_t owner;
    POINT position;
    int32_t width;
    int32_t height;
    gui_caret_kind_t kind;
    /* How many HideCarets a ShowCaret still has to undo; shown at 0. */
    uint32_t hidden;
    /* The blink's phase: a shown caret is drawn while lit. */
    bool lit;
    /* When it last changed or blinked, in the caller's time. */
    uint32_t changed_at;
} GuiCaret;

/**
 * @brief The thread's new caret, hidden, in place of any it had
 *
 * Its position is kept from the one before.
 */
void gui_caret_create(GuiCaret *caret, uint32_t owner, int32_t width, int32_t height,
                      gui_caret_kind_t kind, uint32_t now);

/**
 * @brief The thread's caret gone, its position kept
 *
 * @return false when the thread had none
 */
bool gui_caret_destroy(GuiCaret *caret);

/**
 * @brief One HideCaret undone
 *
 * @param hwnd The window asking, or 0 for the thread's caret wherever it is
 * @return false when there is no caret, or it is another window's
 */
bool gui_caret_show(GuiCaret *caret, uint32_t hwnd, uint32_t now);

/**
 * @brief The caret hidden once more
 *
 * @return false when there is no caret, or it is another window's
 */
bool gui_caret_hide(GuiCaret *caret, uint32_t hwnd);

/**
 * @brief Where the caret goes in its window's client
 *
 * @return false, keeping nothing, when there is no caret (Q30DRAW)
 */
bool gui_caret_set_position(GuiCaret *caret, int32_t x, int32_t y, uint32_t now);

/**
 * @brief Whether the caret is on the screen now: made, shown and lit
 */
bool gui_caret_drawn(const GuiCaret *caret);

/**
 * @brief Its blink, when @p period has passed since it last changed
 *
 * @return Whether it changed
 */
bool gui_caret_blink(GuiCaret *caret, uint32_t now, uint32_t period);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_CARET_H_ */
