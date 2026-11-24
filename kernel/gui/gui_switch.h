/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_SWITCH_H_
#define _GUI_SWITCH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_region.h"
#include "icon.h"
#include "surface.h"
#include "user32_abi.h"

/*
 * Alt+Tab's box, the system's window of class #32771, as Windows 95 drew it
 * in run 9's SW01 and SW02 (Q84SWCH, five windows): 350x107, centred on the
 * screen's width and the work area's height; a raised frame; the windows'
 * icons in a row of 43-pixel cells, the chosen one's inside a 2-pixel square
 * in the highlight colour; and the chosen window's title in the caption's
 * bold font, in a sunken field under them. Pure, so the host tests it.
 */
#define GUI_SWITCH_WIDTH 350
#define GUI_SWITCH_HEIGHT 107
#define GUI_SWITCH_CELL 43
/* More windows than a row holds are not shown (PROVISIONAL: Windows 95's rows were not seen). */
#define GUI_SWITCH_CELLS 7U

/** @brief The box's rectangle on a screen @p width wide over a work area */
RECT gui_switch_box(int32_t width, RECT work);

/** @brief Cell @p index's square, of @p count, in a box at @p box */
RECT gui_switch_cell(RECT box, uint32_t count, uint32_t index);

/** @brief The sunken field the title is written in */
RECT gui_switch_field(RECT box);

/**
 * @brief Draw the box: @p count icons, @p selected's framed, and its title
 *
 * @param icons The icon each cell shows, never NULL
 */
void gui_switch_paint(GfxSurface *surface, const GuiRegion *clip, RECT box,
                      const GfxIconImage *const *icons, uint32_t count, uint32_t selected,
                      const char *title);

#ifdef __cplusplus
}
#endif

#endif
