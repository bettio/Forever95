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
#include "gui_font.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "surface.h"
#include "text.h"

/* What SetTextColor and GetPixel answer when they have nothing to answer. */
#define CLR_INVALID 0xFFFFFFFFU

/* GetTextAlign's failure, and the one mapping mode there is. */
#define GDI_ERROR 0xFFFFFFFFU
#define MM_TEXT 1

/* A COLORREF (0x00BBGGRR) as a colour, and back. */
GfxColor gdi32_color(DWORD colorref);

/**
 * @brief A COLORREF as a DC draws it: PALETTEINDEX(n) is entry n of the DC's
 *        palette, anything else its red, green and blue (ADR-250)
 */
GfxColor gdi32_dc_color(const GuiDc *dc, DWORD colorref);

/** @brief The palette's entry @p index as a colour, black past its end */
GfxColor gdi32_palette_color(DWORD hpal, uint32_t index);

/** @brief Take the table of palettes' entry stores, one per GDI slot, at boot */
bool gdi32_palette_stores_boot(PhysAllocator *allocator);

/** @brief A GDI object is gone: a palette's entries go with it */
void gdi32_palette_freed(const GuiGdiObject *object, uint32_t slot);

/** @brief CreatePalette's work, its LOGPALETTE read from the program, inside a gateway call */
uint32_t gdi32_palette_create(uint32_t pid, const void *plpal);

/**
 * @brief A palette as its LOGPALETTE, the version 0x300; the bytes it needs,
 *        written when @p capacity holds them, or 0 for no palette
 */
uint32_t gdi32_palette_logpalette(DWORD hpal, uint8_t *out, uint32_t capacity);

/**
 * @brief A bitmap as a packed DIB, a BITMAPINFOHEADER and 24-bit rows from the
 *        bottom up; the bytes it needs, written when @p capacity holds them, or
 *        0 for no bitmap
 */
uint32_t gdi32_pack_bitmap(DWORD bitmap, uint8_t *out, uint32_t capacity);
DWORD gdi32_colorref(GfxColor color);

/*
 * The caller's own DC an HDC names, or NULL: a DC belongs to the thread that
 * got it. A metafile DC of the caller's ends the program here, as a call it
 * does not record (metafile.c).
 */
GuiDc *gdi32_own_dc(const GuiCall *call, DWORD hdc);

/* The metafile records kept (metafile.c), by the SDK's names. */
#define META_EOF 0x0000U
#define META_SETMAPMODE 0x0103U
#define META_SETWINDOWORG 0x020BU
#define META_SETWINDOWEXT 0x020CU
#define META_SETVIEWPORTORG 0x020DU
#define META_SETVIEWPORTEXT 0x020EU
#define META_PATBLT 0x061DU
#define META_DIBBITBLT 0x0940U
#define META_DIBSTRETCHBLT 0x0B41U

/* A BitBlt or StretchBlt as a metafile DC records it. */
typedef struct Gdi32Blt
{
    LONG x;
    LONG y;
    LONG width;
    LONG height;
    DWORD source;
    LONG source_x;
    LONG source_y;
    LONG source_width;
    LONG source_height;
    DWORD rop;
    bool stretch;
} Gdi32Blt;

/**
 * @brief Record a call of @p count parameters, given last argument first, if
 *        @p hdc is a metafile DC of the caller's
 *
 * @param[out] done_out The call's answer when it was recorded
 * @return false when @p hdc is no metafile DC, and the call goes on as usual
 */
bool gdi32_metafile_record(DWORD hdc, uint32_t function, const uint32_t *parameters, uint32_t count,
                           BOOL *done_out);

/** @brief gdi32_metafile_record for a blt, its source bitmap recorded with it */
bool gdi32_metafile_blt(DWORD hdc, const Gdi32Blt *blt, BOOL *done_out);

/** @brief DeleteDC's work on a metafile DC of the caller's, its records dropped */
bool gdi32_metafile_delete_dc(DWORD hdc, BOOL *done_out);

/** @brief Whether an object is a metafile DC or a metafile, which DeleteObject refuses */
bool gdi32_metafile_kind(const GuiGdiObject *object);

/** @brief End the program if @p hdc is a metafile DC of the caller's: its call is not recorded */
void gdi32_metafile_refuse(const GuiCall *call, DWORD hdc);

/*
 * The face a DC's selected font maps to (ADR-145), and what was asked of the
 * mapper, which @p request_out may decline with NULL.
 */
void gdi32_dc_face(const GuiDc *dc, GfxFace *face_out, GuiFontRequest *request_out);

/* A brush as a blit lays it in a DC: false for none, or one that draws nothing. */
bool gdi32_brush(const GuiDc *dc, uint32_t handle, GfxBrush *brush_out);

/* @p area of a DC, in its device coordinates, filled with a brush's pattern. */
void gdi32_fill_with_brush(GuiDc *dc, RECT area, uint32_t brush);

/*
 * Lay a monochrome 8x8 pattern over @p area, in the screen's coordinates,
 * with a raster operation, as PatBlt with a pattern brush made from those
 * bits would in a DC of the default colours.
 */
void gdi32_pattern_blit(GuiDc *dc, RECT area, const uint8_t rows[GFX_PATTERN_SIZE], uint32_t rop);

/* DeleteDC for a memory DC; any other DC is kept, and FALSE answered. */
BOOL gdi32_delete_memory_dc(const GuiCall *call, DWORD hdc);

/*
 * SelectClipRgn's work: the DC's clip a copy of a region object, or none
 * for 0; the type of what the DC can then draw into, or 0 (ERROR).
 */
uint32_t gdi32_select_clip(GuiDc *dc, DWORD hrgn);

/* A bitmap from a packed DIB (header, table, bits) in the caller's memory, or 0. */
uint32_t gdi32_bitmap_from_packed(uint32_t pid, const void *packed);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_INTERNAL_H_ */
