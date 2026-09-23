/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_INPUT_H_
#define _GUI_INPUT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "input_event.h"
#include "user32_abi.h"

/*
 * The pointer as the window system follows it (ADR-083). Devices report
 * motion; the pointer is where that motion has taken it, from the middle of
 * the screen, kept on the screen, and moved exactly as far as the device
 * said, with no acceleration (FOREVER95_CHOICE). Only the left button makes
 * messages yet; the others are only held in the key state.
 */
typedef struct GuiPointer
{
    int32_t x;
    int32_t y;
    /* The MK_* bits of the buttons held down. */
    uint32_t keys;
    /* Whether any pointer event has come, which is when the cursor appears. */
    bool seen;
} GuiPointer;

typedef enum
{
    GuiPointerNothing,
    GuiPointerMoved,
    GuiPointerPressed,
    GuiPointerReleased,
} gui_pointer_change_t;

/**
 * @brief Put the pointer in the middle of the screen, nothing held
 */
void gui_pointer_init(GuiPointer *pointer, RECT screen);

/**
 * @brief Follow one device event
 *
 * A move that ends where the pointer already was changes nothing, and
 * neither does a key or another button than the left. A place given
 * absolutely is the pixel its fraction of the screen falls in.
 *
 * @return What happened that a window should hear about
 */
gui_pointer_change_t gui_pointer_apply(GuiPointer *pointer, const InputEvent *event, RECT screen);

/**
 * @brief The message a change becomes: WM_MOUSEMOVE, WM_LBUTTONDOWN or
 *        WM_LBUTTONUP, or 0 for nothing
 */
uint32_t gui_pointer_message(gui_pointer_change_t change);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_INPUT_H_ */
