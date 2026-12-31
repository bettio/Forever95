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
#include "gui_path.h"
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

/**
 * @brief What a pen or a brush keeps of the COLORREF it is made with: a colour,
 *        or a palette's entry by its number, which is looked up as it draws
 */
GfxColor gdi32_kept_color(DWORD colorref);

/**
 * @brief A pen's or a brush's colour as a DC draws it now: one that names a
 *        palette's entry is the DC's palette's, or the default one's with no DC
 */
GfxColor gdi32_drawn_color(const GuiDc *dc, GfxColor color);

/**
 * @brief The palette's entry @p index as a colour; past its end, a program's
 *        own palette answers its first and the default one black (Q100PAL pidx)
 */
GfxColor gdi32_palette_color(DWORD hpal, uint32_t index);

/** @brief Take the table of palettes' entry stores, one per GDI slot, at boot */
bool gdi32_palette_stores_boot(PhysAllocator *allocator);

/** @brief Take the scratch the text calls read their strings and advances into, at boot */
bool gdi32_text_scratch_boot(PhysAllocator *allocator);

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
 * The program's own DC an HDC names, or NULL: any of its threads may use it,
 * whichever got it (PROVISIONAL). Another program's is refused (PROVISIONAL).
 * A metafile DC of the program's ends it here, as a call it does not record
 * (metafile.c).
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
#define META_SAVEDC 0x001EU
#define META_SETBKCOLOR 0x0201U
#define META_SETBKMODE 0x0102U
#define META_SETTEXTALIGN 0x012EU
#define META_SETTEXTCOLOR 0x0209U
#define META_RESTOREDC 0x0127U
#define META_SELECTOBJECT 0x012DU
#define META_DELETEOBJECT 0x01F0U
#define META_SCALEWINDOWEXT 0x0410U
#define META_EXCLUDECLIPRECT 0x0415U
#define META_INTERSECTCLIPRECT 0x0416U
#define META_TEXTOUT 0x0521U
#define META_EXTTEXTOUT 0x0A32U
#define META_CREATEPENINDIRECT 0x02FAU
#define META_CREATEFONTINDIRECT 0x02FBU
#define META_CREATEBRUSHINDIRECT 0x02FCU

/* Those that are only played, for a metafile another Windows or program made. */
#define META_REALIZEPALETTE 0x0035U
#define META_CREATEPALETTE 0x00F7U
#define META_SETROP2 0x0104U
#define META_SETRELABS 0x0105U
#define META_SETPOLYFILLMODE 0x0106U
#define META_SETSTRETCHBLTMODE 0x0107U
#define META_SETTEXTCHAREXTRA 0x0108U
#define META_DIBCREATEPATTERNBRUSH 0x0142U
#define META_CREATEPATTERNBRUSH 0x01F9U
#define META_SETTEXTJUSTIFICATION 0x020AU
#define META_OFFSETWINDOWORG 0x020FU
#define META_OFFSETVIEWPORTORG 0x0211U
#define META_LINETO 0x0213U
#define META_MOVETO 0x0214U
#define META_OFFSETCLIPRGN 0x0220U
#define META_SETMAPPERFLAGS 0x0231U
#define META_SELECTPALETTE 0x0234U
#define META_POLYGON 0x0324U
#define META_POLYLINE 0x0325U
#define META_SCALEVIEWPORTEXT 0x0412U
#define META_ELLIPSE 0x0418U
#define META_FLOODFILL 0x0419U
#define META_RECTANGLE 0x041BU
#define META_SETPIXEL 0x041FU
#define META_POLYPOLYGON 0x0538U
#define META_EXTFLOODFILL 0x0548U
#define META_ROUNDRECT 0x061CU
#define META_ESCAPE 0x0626U
#define META_CREATEREGION 0x06FFU
#define META_ARC 0x0817U
#define META_PIE 0x081AU
#define META_SETDIBTODEV 0x0D33U
#define META_STRETCHDIB 0x0F43U

/* ExtFloodFill up to a colour, as FloodFill does, and not over one. */
#define FLOODFILLBORDER 0U

/* GetDeviceCaps' TECHNOLOGY for a metafile DC. */
#define DT_METAFILE 5U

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

/**
 * @brief What a recorded call answers that also gives back a pair of numbers,
 *        the ones before: Windows 95 leaves 1 and 0 there (Q100META)
 *
 * @param lpPair The program's POINT or SIZE, or NULL
 * @return @p recorded
 */
BOOL gdi32_metafile_told(BOOL recorded, void *lpPair);

/**
 * @brief gdi32_metafile_record for a polygon or a polyline: how many points
 *        there are, then each one's x and y
 */
bool gdi32_metafile_points(DWORD hdc, uint32_t function, const POINT *lpPoints, LONG count,
                           BOOL *done_out);

/** @brief gdi32_metafile_record for a blt, its source bitmap recorded with it */
bool gdi32_metafile_blt(DWORD hdc, const Gdi32Blt *blt, BOOL *done_out);

/**
 * @brief SelectObject on a metafile DC of the caller's: a font, pen or brush
 *        recorded, made first if its records have not made it yet
 *
 * @param[out] answer_out The call's answer when @p hdc is one
 * @return false when @p hdc is no metafile DC, and the call goes on as usual
 */
bool gdi32_metafile_select(DWORD hdc, DWORD object, DWORD *answer_out);

/** @brief SelectPalette on a metafile DC of the caller's, as gdi32_metafile_select */
bool gdi32_metafile_palette(DWORD hdc, DWORD palette, DWORD *answer_out);

/** @brief Escape on a metafile DC of the caller's, as gdi32_metafile_record */
bool gdi32_metafile_escape(DWORD hdc, LONG escape, LONG length, const void *lpData,
                           LONG *answer_out);

/** @brief DeleteObject's record in each metafile DC of the caller's whose records made the object
 */
void gdi32_metafile_forget(DWORD object);

/**
 * @brief TextOutA (@p extended false) or ExtTextOutA on a metafile DC of the
 *        caller's, recorded with its text and advances
 *
 * @return false when @p hdc is no metafile DC
 */
bool gdi32_metafile_text(DWORD hdc, LONG x, LONG y, DWORD options, const RECT *rect,
                         const char *string, DWORD count, const LONG *dx, bool extended,
                         BOOL *done_out);

/** @brief Whether @p hdc is a metafile DC of the caller's, for the calls that ask a DC and record
 * nothing */
bool gdi32_metafile_dc(DWORD hdc);

/**
 * @brief A record's polygons, or its one open line, drawn from the program's
 *        memory, where counts and points are words
 *
 * @param closed Polygons; false for a Polyline, whose count is the only one
 * @param room How many bytes of points the record has
 */
BOOL gdi32_play_points(DWORD hdc, bool closed, uint32_t counts, uint32_t polygons, uint32_t points,
                       uint32_t room);

/**
 * @brief ExtTextOutA's drawing from a record: the text at a program address,
 *        the rectangle and the advances already the kernel's
 */
BOOL gdi32_text_out_from(DWORD hdc, LONG x, LONG y, DWORD options, const RECT *rect,
                         uint32_t string, uint32_t count, const LONG *dx);

/** @brief DeleteDC's work on a metafile DC of the caller's, its records dropped */
bool gdi32_metafile_delete_dc(DWORD hdc, BOOL *done_out);

/** @brief Whether an object is a metafile DC or a metafile, which DeleteObject refuses */
bool gdi32_metafile_kind(const GuiGdiObject *object);

/** @brief End the program if @p hdc is a metafile DC of the caller's: its call is not recorded */
void gdi32_metafile_refuse(const GuiCall *call, DWORD hdc);

/** @brief The width in pixels of the DC's pen, or 0 for one of width 0 and one that draws nothing
 */
uint32_t gdi32_pen_width(const GuiDc *dc);

/** @brief Whether the DC has a path open, which takes its lines, polygons and curves */
bool gdi32_path_open(const GuiDc *dc);

/**
 * @brief Points where the DC draws, added to its open path
 *
 * @return false, with nothing added, when there is no memory for them
 */
bool gdi32_path_add(GuiDc *dc, const GfxPoint *points, uint32_t count, gui_path_join_t join);

/** @brief The DC's position was moved: its path's next line starts a figure there */
void gdi32_path_moved(const GuiDc *dc);

/** @brief Give back a DC's path, or none for 0 */
void gdi32_path_release(uint32_t path);

/** @brief A new region of what a path's figures fill, or 0 for an empty path */
DWORD gdi32_region_of_path(const GuiCall *call, const GuiPath *path, bool winding);

/*
 * The face a DC's selected font maps to (ADR-145), and what was asked of the
 * mapper, which @p request_out may decline with NULL.
 */
void gdi32_dc_face(const GuiDc *dc, GfxFace *face_out, GuiFontRequest *request_out);

/* A brush as a blit lays it in a DC: false for none, or one that draws nothing. */
bool gdi32_brush(const GuiDc *dc, uint32_t handle, GfxBrush *brush_out);

/* Whether the DC is a memory DC holding a monochrome bitmap or DIB section. */
bool gdi32_holds_mono(const GuiDc *dc);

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

/* The same with the bits elsewhere in the caller's memory, or after the header for NULL. */
uint32_t gdi32_bitmap_from_dib(uint32_t pid, const void *header, const void *pixels);

/* A DIB section as CreateDIBSection makes one, with a DIB's bits in it; its pixels as above. */
uint32_t gdi32_section_from_dib(uint32_t pid, const void *header, const void *pixels);

/*
 * A packed DIB's pixels in its own colours, in frames user32_scratch_release
 * gives back; false for one that cannot be read. DIB_PAL_COLORS indexes the
 * default palette.
 */
bool gdi32_packed_surface(const void *packed, uint32_t usage, PhysRange *range_out,
                          GfxSurface *surface_out);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_INTERNAL_H_ */
