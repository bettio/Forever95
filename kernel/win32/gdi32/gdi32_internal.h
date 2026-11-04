/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GDI32_INTERNAL_H_
#define _GDI32_INTERNAL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "bitmap.h"
#include "gui_dc.h"
#include "gui_gateway.h"
#include "surface.h"

/* What SetTextColor and GetPixel answer when they have nothing to answer. */
#define CLR_INVALID 0xFFFFFFFFU

/* GetTextAlign's failure, and the one alignment and mapping mode there are. */
#define GDI_ERROR 0xFFFFFFFFU
#define TA_LEFT_TOP 0U
#define MM_TEXT 1

/*
 * The system font's height and ascent as GetTextMetricsA answers them:
 * Windows 95's System font's (Q06METR), which programs space rows by and
 * which a text's extent and DrawTextA's lines follow; Spleen's glyphs sit in
 * the top of that cell.
 */
#define GDI32_SYSTEM_FONT_HEIGHT 16
#define GDI32_SYSTEM_FONT_ASCENT 13

/* A COLORREF (0x00BBGGRR) as a colour, and back. */
GfxColor gdi32_color(DWORD colorref);
DWORD gdi32_colorref(GfxColor color);

/* The caller's own DC an HDC names, or NULL: a DC belongs to the thread that got it. */
GuiDc *gdi32_own_dc(const GuiCall *call, DWORD hdc);

/* A brush as a blit lays it in a DC: false for none, or one that draws nothing. */
bool gdi32_brush(const GuiDc *dc, uint32_t handle, GfxBrush *brush_out);

/* @p area of a DC, in its device coordinates, filled with a brush's pattern. */
void gdi32_fill_with_brush(GuiDc *dc, RECT area, uint32_t brush);

/* DeleteDC for a memory DC; any other DC is kept, and FALSE answered. */
BOOL gdi32_delete_memory_dc(const GuiCall *call, DWORD hdc);

/* A bitmap from a packed DIB (header, table, bits) in the caller's memory, or 0. */
uint32_t gdi32_bitmap_from_packed(uint32_t pid, const void *packed);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_INTERNAL_H_ */
