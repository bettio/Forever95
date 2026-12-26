/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GFX_ICON_H_
#define _GFX_ICON_H_

#include <stdbool.h>
#include <stdint.h>

#include "bitmap.h"
#include "surface.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * An icon's or a cursor's picture as Windows 95 keeps one (ADR-149): an AND
 * mask, one bit a pixel, set where the screen shows through, and an XOR
 * image laid over what the mask left. A monochrome picture's XOR image is
 * one bit a pixel too (a cursor's always is); a colour one's is a colour a
 * pixel. Rows run top first; a bit plane's rows are gfx_icon_plane_stride
 * bytes, the most significant bit leftmost.
 */
typedef struct GfxIconImage
{
    uint32_t width;
    uint32_t height;
    int32_t hot_x;
    int32_t hot_y;
    bool mono;
    /* The depth its DIB had; a monochrome picture's is 1. */
    uint32_t bits;
    uint8_t *mask;
    /* The XOR image: a bit plane when mono, else width * height colours, each one's top byte 0. */
    uint8_t *mono_xor;
    GfxColor *color;
} GfxIconImage;

/* The system's icons, in LoadIconA's order from IDI_APPLICATION (32512). */
typedef enum gfx_icon_id_t
{
    GfxIconApplication,
    GfxIconHand,
    GfxIconQuestion,
    GfxIconExclamation,
    GfxIconAsterisk,
    GfxIconWinLogo,
    /* The shell's, which no IDI_ number names (SHGetFileInfoA). */
    GfxIconFolder,
    GfxIconFolderOpen,
    GfxIconDrive,
    GfxIconDocument,
    /* The arrow SHGetFileInfoA lays over a shortcut's picture, at its bottom left. */
    GfxIconLink,
    /* My Computer, the Recycle Bin, the Desktop and Network Neighborhood (SHBrowseForFolderA). */
    GfxIconComputer,
    GfxIconBin,
    GfxIconDesktop,
    GfxIconNetwork,
    /* The Recycle Bin with something in it. */
    GfxIconBinFull,
    /* A CD-ROM drive (SHGetFileInfoA, the folder box). */
    GfxIconCdrom,
    /* A batch file (SHGetFileInfoA). */
    GfxIconBatch,
    /* A DOS program, and a 16-bit Windows program with no icon of its own (SHGetFileInfoA). */
    GfxIconDosProgram,
    GfxIconWin16Program,
    /* A program information file that names no icon (SHGetFileInfoA). */
    GfxIconPif,
    GfxIconCount
} gfx_icon_id_t;

/*
 * The system's cursors, in LoadCursorA's order from IDC_ARROW (32512), less
 * IDC_SIZE and IDC_ICON, which Windows 95 answers NULL for (Q37ICON system).
 */
typedef enum gfx_cursor_id_t
{
    GfxCursorArrow,
    GfxCursorIBeam,
    GfxCursorWait,
    GfxCursorCross,
    GfxCursorUp,
    GfxCursorSizeNWSE,
    GfxCursorSizeNESW,
    GfxCursorSizeWE,
    GfxCursorSizeNS,
    GfxCursorSizeAll,
    GfxCursorNo,
    GfxCursorAppStarting,
    GfxCursorHelp,
    GfxCursorCount
} gfx_cursor_id_t;

/**
 * @brief One of the system's icons, at 32 or 16 pixels, as the build
 * converted it
 *
 * The pictures are the project's own, or Windows 95's in a build made with
 * FOREVER95_WIN95_ASSETS, whose pictures are Q37ICON's system checksums
 * exactly.
 *
 * @return NULL for an icon with no picture of that size
 */
const GfxIconImage *gfx_icon_system(gfx_icon_id_t id, uint32_t size);

/**
 * @brief One of the system's cursors, as the build converted it
 *
 * The project's own pictures keep Windows 95's hot spots.
 */
const GfxIconImage *gfx_cursor_system(gfx_cursor_id_t id);

/* The widest and tallest picture kept (PROVISIONAL: nothing measured asks for more). */
#define GFX_ICON_SIDE_MAX 256U

/**
 * @brief The bytes of one row of a bit plane
 */
uint32_t gfx_icon_plane_stride(uint32_t width);

/**
 * @brief The bytes a picture's planes take
 */
uint32_t gfx_icon_bytes(uint32_t width, uint32_t height, bool mono);

/**
 * @brief Lay a picture's planes out in @p storage, of gfx_icon_bytes bytes
 *
 * The planes come out clear: transparent, with a black XOR image.
 */
void gfx_icon_layout(GfxIconImage *image, uint32_t width, uint32_t height, bool mono,
                     void *storage);

/**
 * @brief Whether a pixel's mask lets the screen show through
 */
bool gfx_icon_masked(const GfxIconImage *image, uint32_t x, uint32_t y);

/**
 * @brief The colour a pixel's XOR image lays over the screen
 */
GfxColor gfx_icon_xor(const GfxIconImage *image, uint32_t x, uint32_t y);

/**
 * @brief Set a pixel's mask bit and XOR colour
 *
 * A monochrome picture keeps the colour white exactly when
 * gfx_mono_is_white says so.
 */
void gfx_icon_set(GfxIconImage *image, uint32_t x, uint32_t y, bool masked, GfxColor xor_color);

/* One picture of a group directory, as RT_GROUP_ICON or RT_GROUP_CURSOR lists it. */
typedef struct GfxIconEntry
{
    uint32_t width;
    uint32_t height;
    uint32_t bits;
    /* The entry's colour count, bColorCount: 0 for 256 or more, and for a cursor. */
    uint32_t colors;
} GfxIconEntry;

/**
 * @brief Which of a group's pictures Windows 95 takes for a size and depth
 *
 * The nearest in size, |width - w| + |height - h|, the first of a tie; then
 * of those the depth nearest @p depth, the screen's, the first of a tie
 * (Q37ICON own: a 24-bit screen takes the 8-bit 32x32 over the 4-bit and
 * 1-bit ones; 16x16 takes the 16x16; 24x24 and 48x48 the 8-bit 32x32;
 * LR_MONOCHROME asks for depth 1). Two of the same size and depth go by
 * the depth their colour counts say (FreeCell's group: two 4-bit 32x32
 * pictures, of 8 and 16 colours, and its caption shows the 16-colour one,
 * run 4's shot F01; PROVISIONAL beyond that). A size of 0 is the first
 * entry's.
 *
 * @return Its index, or @p count when there is none
 */
uint32_t gfx_icon_choose(const GfxIconEntry *entries, uint32_t count, uint32_t width,
                         uint32_t height, uint32_t depth);

/**
 * @brief Read bytes of a picture's DIB from @p offset
 *
 * @return false when any of them cannot be read
 */
typedef bool (*gfx_icon_read_t)(void *context, uint32_t offset, void *out, uint32_t size);

typedef enum gfx_icon_status_t
{
    GfxIconOk,
    /* Not a DIB a picture can be, or bigger than GFX_ICON_SIDE_MAX. */
    GfxIconRefused,
    /* The bytes ran out or could not be read. */
    GfxIconUnreadable
} gfx_icon_status_t;

/**
 * @brief The size and depth of a picture's DIB: BITMAPINFOHEADER, its
 * height that of the XOR image and the mask together
 */
gfx_icon_status_t gfx_icon_dib_shape(gfx_icon_read_t read, void *context, uint32_t size,
                                     uint32_t *width_out, uint32_t *height_out, uint32_t *bits_out);

/**
 * @brief Decode a picture's DIB into @p image, laid out at its shape
 *
 * An RT_ICON resource is the DIB itself; an RT_CURSOR one starts with the hot
 * spot, two WORDs, which the caller reads and skips. Depths 1, 4, 8, 24 and
 * 32 are read; a picture of one bit a pixel is monochrome.
 */
gfx_icon_status_t gfx_icon_dib_decode(gfx_icon_read_t read, void *context, uint32_t size,
                                      GfxIconImage *image);

/**
 * @brief Make @p to, laid out at its size, a resized copy of @p from
 *
 * A colour picture shrunk a whole number of times averages each block,
 * rounding down (Q37ICON copy16, CopyImage 32 to 16); any other colour
 * resize is bilinear, sampling corner to corner (ls_32's blend at 3,3 is
 * sampled at 3 * 15 / 31), in 8-bit fixed point (PROVISIONAL: li_24's
 * read-back pixels come out exactly, li_48's and ls_32's a level off in
 * places, and none of the three checksums; no fixed-point variant tried
 * gives any of them). A mask, and a monochrome
 * picture's XOR image, keep pixels as a stretch does (Q37ICON lc_16). The
 * hot spot keeps its place: an icon's is its middle, a cursor's scaled,
 * halves rounded up (5,7 at 32 is 3,4 at 16).
 */
void gfx_icon_resize(const GfxIconImage *from, GfxIconImage *to, bool cursor);

/**
 * @brief Lay @p over on @p picture from their top left corners: where @p over
 *        is opaque its colour replaces the picture's, opaque; elsewhere the
 *        picture stays as it was
 *
 * SHGetFileInfoA lays SHELL32's arrow over a shortcut's picture so, the arrow
 * at its bottom left (Q85SHL2). @p picture is a colour one.
 */
void gfx_icon_overlay(GfxIconImage *picture, const GfxIconImage *over);

/* DrawIconEx's DI_MASK and DI_IMAGE. */
#define GFX_ICON_DRAW_MASK 0x0001U
#define GFX_ICON_DRAW_IMAGE 0x0002U
/* The picture turned round on one axis, as a DC's mapping may have it. */
#define GFX_ICON_DRAW_MIRRORED 0x0100U
#define GFX_ICON_DRAW_FLIPPED 0x0200U

/**
 * @brief DrawIconEx's drawing, width by height at x, y
 *
 * With both parts the mask is ANDed onto the surface and the image XORed
 * over it; either alone is copied; neither draws nothing (Q37ICON draw: a
 * transparent pixel shows the image XORed with what is under it). A size
 * other than the picture's stretches as gfx_stretch_span says, but a
 * monochrome picture that is made smaller has rules of its own: of a group's
 * columns the first is drawn, and its rows are ANDed, the mask's and the
 * image's alike (Q119CUR c48; Q119MDR icon; PROVISIONAL which columns and
 * rows make a group, from three ratios). With @p ground the box is first
 * filled with it, as DrawIconEx's flicker-free brush does. A monochrome
 * destination keeps every result black or white.
 */
void gfx_icon_draw(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y, uint32_t width,
                   uint32_t height, const GfxIconImage *image, uint32_t parts,
                   const GfxBrush *ground, bool mono_destination);

#ifdef __cplusplus
}
#endif

#endif /* _GFX_ICON_H_ */
