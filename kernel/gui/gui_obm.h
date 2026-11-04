/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_OBM_H_
#define _GUI_OBM_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "surface.h"

/*
 * The system's own bitmaps, LoadBitmapA(NULL, OBM_...): the sizes and
 * depths Windows 95 gave them (Q34BMP obm), drawn here with this window
 * system's own frame controls, caption buttons and glyphs. Fourteen are
 * Windows 95's to the pixel (their CRCs match): both size grips, the four
 * scroll arrows and their inactive forms, the maximize button and the three
 * pressed caption buttons. The pressed arrows, the minimize and restore
 * buttons Windows 95 makes 18 rows high, the check boxes and the menu and
 * combo arrows are what this system draws for them, and the close box and
 * button corner only their face (PROVISIONAL, ADR-142).
 */

#define GUI_OBM_LAST 32766U
#define GUI_OBM_FIRST 32734U

/**
 * @brief The size of a system bitmap, and whether it is monochrome
 *
 * @return False for an id that names none (OBM_OLDCLOSE among them)
 */
bool gui_obm_shape(uint32_t id, uint32_t *width_out, uint32_t *height_out, bool *mono_out);

/**
 * @brief Draw a system bitmap over a surface of its size
 */
void gui_obm_draw(GfxSurface *surface, uint32_t id);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_OBM_H_ */
