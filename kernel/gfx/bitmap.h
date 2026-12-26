/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BITMAP_H_
#define _BITMAP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"
#include "surface.h"

/*
 * Bitmaps, blits and device-independent bitmaps as Windows 95's GDI does
 * them (Q34BMP, ADR-139). Every bitmap is a surface here, whatever depth it
 * declares; what a depth changes is how a colour is stored into it, which the
 * callers ask for through the mono rules and the DIB row helpers below.
 */

/* A pattern brush's cell: Windows 95 lays every pattern as 8 by 8 pixels. */
#define GFX_PATTERN_SIZE 8

/* The stretching modes SetStretchBltMode takes. */
#define GFX_STRETCH_ANDSCANS 1U
#define GFX_STRETCH_ORSCANS 2U
#define GFX_STRETCH_DELETESCANS 3U
#define GFX_STRETCH_HALFTONE 4U

/**
 * @brief A ternary raster operation on 24-bit colours
 *
 * Bit (P * 4 + S * 2 + D) of @p index, the operation's index byte (bits 16
 * to 23 of its code), is the result for those three input bits; the code's
 * low word is never looked at (Q34BMP rop, cc_lowx).
 */
GfxColor gfx_rop3(uint8_t index, GfxColor pattern, GfxColor source, GfxColor destination);

/**
 * @brief Whether an operation reads its source, its pattern or its destination
 */
bool gfx_rop3_uses_source(uint8_t index);
bool gfx_rop3_uses_pattern(uint8_t index);
bool gfx_rop3_uses_destination(uint8_t index);

/**
 * @brief Whether a colour is white in a monochrome bitmap
 *
 * r + 2g + b of at least 508: grey 127 is white and grey 126 black, and
 * nine colour sweeps through GetDIBits, GetNearestColor and four colour
 * tables all turn between 504 and 508 (Q52BMP2 mono, near1). The threshold
 * is PROVISIONAL inside 505..508.
 */
bool gfx_mono_is_white(GfxColor color);

/**
 * @brief Black or white, as a monochrome bitmap stores @p color
 */
GfxColor gfx_mono_of(GfxColor color);

/**
 * @brief Turn every pixel of @p rect black or white
 */
void gfx_mono_quantize(GfxSurface *surface, GfxRect rect);

/**
 * @brief What a blit lays down where its operation reads a pattern
 *
 * A solid brush is one colour. A pattern, hatch or monochrome pattern brush is
 * its 8 by 8 colours, already resolved against the DC (a monochrome pattern's
 * 0 bits are the text colour, its 1 bits the background colour), laid from
 * the origin it was realized with.
 */
typedef struct GfxBrush
{
    bool patterned;
    GfxColor color;
    GfxColor cells[GFX_PATTERN_SIZE * GFX_PATTERN_SIZE];
    /* In the destination surface's coordinates. */
    int32_t origin_x;
    int32_t origin_y;
} GfxBrush;

/**
 * @brief A solid brush
 */
void gfx_brush_solid(GfxBrush *brush, GfxColor color);

/**
 * @brief A pattern from 8 rows of bits, the most significant bit leftmost
 *
 * @param one The colour of a set bit
 * @param zero The colour of a clear bit
 */
void gfx_brush_bits(GfxBrush *brush, const uint8_t rows[GFX_PATTERN_SIZE], GfxColor one,
                    GfxColor zero);

/**
 * @brief A solid colour as a brush lays it on a monochrome surface: an 8x8
 *        pattern of black and white cells
 */
void gfx_brush_dithered(GfxBrush *brush, GfxColor color);

/* CreateHatchBrush's styles, HS_HORIZONTAL to HS_DIAGCROSS. */
#define GFX_HATCH_STYLES 6U

/**
 * @brief A hatch style's 8 rows, a set bit drawn in the hatch's colour
 *
 * Windows 95's own (Q113GDI hatch0 to hatch5).
 *
 * @return False for a style that does not exist
 */
bool gfx_hatch_rows(uint32_t style, uint8_t rows[GFX_PATTERN_SIZE]);

/**
 * @brief The brush's colour at a destination pixel
 */
GfxColor gfx_brush_at(const GfxBrush *brush, int32_t x, int32_t y);

/* How a colour source turns black and white in a monochrome destination (Q100MONO). */
typedef enum
{
    /* White exactly where it equals the key: a DC's pixels blitted into a device bitmap. */
    GfxMonoKey,
    /* White where r + 2g + b reaches 508: a DIB into a device bitmap, a blit into a section. */
    GfxMonoWeighted,
    /* White where r + g + b reaches GFX_MONO_SUM_THRESHOLD: a DIB into a monochrome DIB section. */
    GfxMonoSum
} gfx_mono_rule_t;

/*
 * r + g + b from which a DIB drawn into a monochrome DIB section is white:
 * Q100MONO found pure red, blue and lime (255) black and grey 127 (381)
 * white (PROVISIONAL: any value between fits).
 */
#define GFX_MONO_SUM_THRESHOLD 318U

/**
 * @brief Where a blit's source pixels come from and how they become colours
 *
 * A monochrome source paints its black with @p zero and its white with
 * @p one (the destination DC's text and background colours). A colour source
 * into a monochrome destination turns black and white by @p to_mono, white
 * where it equals @p key (the source DC's background colour) by the key.
 */
typedef struct GfxSource
{
    const GfxSurface *surface;
    bool mono;
    GfxColor zero;
    GfxColor one;
    GfxColor key;
    gfx_mono_rule_t to_mono;
} GfxSource;

/**
 * @brief One blit: BitBlt or PatBlt
 *
 * @p rect is in destination coordinates, normalised; the source pixel for a
 * destination pixel (x, y) is (x + source_dx, y + source_dy). A source and
 * destination on the same surface may overlap: it reads as if copied first.
 * A monochrome destination stores every result black or white.
 */
typedef struct GfxBlt
{
    GfxSurface *destination;
    bool destination_mono;
    GfxRect rect;
    GfxRect clip;
    const GfxSource *source;
    int32_t source_dx;
    int32_t source_dy;
    const GfxBrush *brush;
    uint8_t rop;
} GfxBlt;

/**
 * @brief Apply a blit, clipped to its clip and both surfaces
 */
void gfx_blt(const GfxBlt *blt);

/**
 * @brief One StretchBlt
 *
 * A negative destination width covers x + width + 1 up to x, mirrored (x = 3,
 * width -4 is columns 0 to 3); a negative height likewise. Growing repeats a
 * source pixel; shrinking takes each destination pixel's group of source
 * pixels and keeps the last of them (DELETESCANS, and HALFTONE, which Windows
 * 95 does the same way), ANDs them (ANDSCANS) or ORs them (ORSCANS), channel
 * by channel (Q34BMP stretch). Which pixels fall on which is
 * gfx_stretch_span's: whichever way the copy is turned, its columns are
 * counted from the destination's left and its rows from the source's top. A
 * stretch by one pixel only is a copy (Q66GDI).
 *
 * A source that reaches past its surface leaves the pixels it has nothing
 * for as they were, but for one pixel past the edge of a mirrored one, which
 * is the edge's once more (PROVISIONAL, group_of); and one to be shrunk draws
 * nothing at all (Q119MDR from).
 */
typedef struct GfxStretch
{
    GfxSurface *destination;
    bool destination_mono;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    GfxRect clip;
    const GfxSource *source;
    int32_t source_x;
    int32_t source_y;
    int32_t source_width;
    int32_t source_height;
    const GfxBrush *brush;
    uint8_t rop;
    uint32_t mode;
} GfxStretch;

/**
 * @brief Apply a stretch, clipped to its clip and both surfaces
 */
void gfx_stretch(const GfxStretch *stretch);

/**
 * @brief The source pixels a stretch gives destination pixel @p index of one
 * axis: @p count of them from @p first, the last of which a shrink keeps
 *
 * Pixel i of the larger side goes with pixel (i * smaller + begins) / larger
 * of the smaller, where begins is half of the smaller side, whole, for rows,
 * and one less for columns: about the pixel its middle falls on. This is
 * every ratio of Q66GDI's, in columns and in rows, but for sides one pixel
 * apart; Q34BMP's groups; Q119MDR's bitblt and dib; CARDS.DLL's card backs, 71
 * by 96 shrunk to 33 by 62, every pixel of the twelve (run 4's shot L06); and
 * what Visual Basic's PaintPicture made of 16 by 16 pixels in 36 by 30 and of
 * 64 by 64 in 40 by 20.
 *
 * @param rows Whether the axis is the vertical one
 */
void gfx_stretch_span(uint32_t index, uint32_t destination, uint32_t source, bool rows,
                      uint32_t *first, uint32_t *count);

/**
 * @brief The bytes of one row of a device-dependent bitmap: rounded to a WORD
 */
uint32_t gfx_ddb_stride(uint32_t width, uint32_t bits);

/**
 * @brief The bytes of one row of a DIB: rounded to a DWORD
 */
uint32_t gfx_dib_stride(uint32_t width, uint32_t bits);

/**
 * @brief A BI_RLE8 (@p bits 8) or BI_RLE4 (@p bits 4) stream decoded into a
 *        DIB's rows, bottom row first, @p stride bytes each, as BI_RGB holds them
 *
 * Runs of one index (two, alternating, for RLE4), runs of indexes given one
 * by one and padded to a WORD, and the escapes: end of line, end of bitmap,
 * and a move right and up. Pixels past the width or rows past the height
 * are dropped; what the stream never sets is left as @p out holds it.
 *
 * @return false when the stream ends inside a run or an escape
 */
bool gfx_rle_decode(const uint8_t *in, uint32_t in_size, uint32_t bits, uint32_t width,
                    uint32_t height, uint8_t *out, uint32_t stride);

/*
 * The channel masks a BI_BITFIELDS DIB may give: Windows 95 takes 5-6-5 and
 * 5-5-5 at 16 bits and 8-8-8 at 32 (red highest), and refuses any other
 * (Q52BMP2 fields, bgr).
 */
typedef enum gfx_fields_t
{
    GfxFieldsNone,
    GfxFields555,
    GfxFields565,
    GfxFields888
} gfx_fields_t;

/**
 * @brief How pixels are stored in a row: depth, colour table and masks
 *
 * Depths 1, 4 and 8 index @p table (canonical colours); 16 is 5-5-5, or
 * the masks of @p fields; 24 is blue, green, red; 32 is blue, green, red and
 * a byte left alone.
 */
typedef struct GfxRowFormat
{
    uint32_t bits;
    const GfxColor *table;
    uint32_t table_count;
    gfx_fields_t fields;
} GfxRowFormat;

/**
 * @brief The colour of pixel @p x of a row
 *
 * An index past the table is black. A BI_RGB 5-5-5 channel reads as itself
 * times 8, except 31, which reads 255 (Q34BMP d16b: 0x7C00 is pure red, and
 * the leftovers' channels are all multiples of 8; PROVISIONAL between). A
 * BI_BITFIELDS channel reads as the middle of the values stored as it: q + 1
 * steps, 255 at most, and 0 as 0 (Q52BMP2 fields: 5-bit 16, 7 and 3 read
 * 0x88, 0x40 and 0x20, 6-bit 16 reads 0x44, pure red, green and blue read
 * pure; PROVISIONAL between).
 */
GfxColor gfx_row_read(const uint8_t *row, uint32_t x, const GfxRowFormat *format);

/**
 * @brief Store @p color as pixel @p x of a row
 *
 * A BI_BITFIELDS channel is stored as the step whose middle is nearest,
 * (v - half a step) / step: SetPixel of 0x84, 0x42, 0x21 stores 16, 7, 3 at
 * 5-5-5 and 16, 16, 3 at 5-6-5 (Q52BMP2 fbytes). Every other depth stores
 * a channel's top bits.
 */
void gfx_row_write(uint8_t *row, uint32_t x, const GfxRowFormat *format, GfxColor color);

/**
 * @brief The colours of @p count pixels of a row, from pixel @p first on
 *
 * What gfx_row_read gives one pixel at a time, in one pass: a DIB section's
 * rows are read whole at every GDI call on it.
 */
void gfx_row_read_run(const uint8_t *row, uint32_t first, uint32_t count,
                      const GfxRowFormat *format, GfxColor *out);

/* Twice the colours a table can have, so that each lies in its first place or near it. */
#define GFX_FOUND_PLACES 512U

/**
 * @brief Colours already looked for in one format's table, with their indexes
 *
 * A colour is stored as the nearest of its table's, for which the whole
 * table is searched: with this, once a colour and not once a pixel. Begun,
 * and begun again for another table, by gfx_found_forget.
 */
typedef struct GfxFoundColors
{
    uint32_t turn;
    uint32_t count;
    uint32_t keys[GFX_FOUND_PLACES];
    uint8_t indexes[GFX_FOUND_PLACES];
} GfxFoundColors;

void gfx_found_forget(GfxFoundColors *found);

/**
 * @brief Store @p count colours from pixel @p first of a row on
 *
 * What gfx_row_write stores one pixel at a time, in one pass, for a DIB
 * section's rows written after every drawing into it.
 *
 * @param found The colours looked for since the format's first run
 */
void gfx_row_write_run(uint8_t *row, uint32_t first, uint32_t count, const GfxRowFormat *format,
                       const GfxColor *colors, GfxFoundColors *found);

/**
 * @brief Make @p count colours what a row of the format gives back of them
 *
 * What gfx_row_read reads where gfx_row_write has stored one.
 */
void gfx_row_settle(GfxColor *colors, uint32_t count, const GfxRowFormat *format,
                    GfxFoundColors *found);

/**
 * @brief The table index a colour is stored as
 *
 * The colour itself when the table has it; for a black and white table, the
 * monochrome rule; otherwise the nearest entry (PROVISIONAL: only exact
 * colours were measured).
 */
uint32_t gfx_row_index(const GfxRowFormat *format, GfxColor color);

/* The tables GetDIBits writes for a bitmap read at 1, 4 and 8 bits. */
#define GFX_DIB_TABLE_MAX 256U

/**
 * @brief Fill GetDIBits' colour table for a depth
 *
 * 1: black, white; 4: the sixteen VGA colours in their order; 8: a 3-3-2
 * cube, red and green at i * 0x20 with 0xFF on top, blue 0, 0x40, 0x80, 0xFF
 * (Q34BMP getdib, matched by the table's CRC).
 *
 * @return How many entries, 0 above 8 bits
 */
uint32_t gfx_dib_default_table(uint32_t bits, GfxColor table[GFX_DIB_TABLE_MAX]);

#ifdef __cplusplus
}
#endif

#endif /* _BITMAP_H_ */
