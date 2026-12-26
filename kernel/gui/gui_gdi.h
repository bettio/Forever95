/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_GDI_H_
#define _GUI_GDI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_font.h"
#include "object_pool.h"
#include "surface.h"

/*
 * Pens and brushes (ADR-091). The stock ones have the handles Windows 95
 * gave them, 0x5AE + 4 * index for GetStockObject's indexes 0 to 8
 * (Q07HANDL), and belong to nobody. A created one lives in a fixed pool with
 * its creator as owner and a handle shaped like a DC's but based at 0x600 and
 * tagged 3:
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   0x600 + 4 * slot + 3
 *
 * so it is never taken for a window, a DC or a stock object. Deleting an
 * object a DC still has selected, or a stock object, succeeds and changes
 * nothing: the selected one is deleted by the next DeleteObject after it
 * is deselected (Q14GDI delete_selected, delete_again).
 */
#define GUI_GDI_CAPACITY 512U

#define GUI_OBJECT_PEN 3U
#define GUI_OBJECT_BRUSH 4U
#define GUI_OBJECT_BITMAP 5U
#define GUI_OBJECT_PALETTE 6U
#define GUI_OBJECT_FONT 7U
#define GUI_OBJECT_REGION 8U
#define GUI_OBJECT_METADC 9U
#define GUI_OBJECT_METAFILE 10U

/* GetObjectType's answers (Q34BMP caps, default, limits). */
#define GUI_OBJ_PEN 1U
#define GUI_OBJ_BRUSH 2U
#define GUI_OBJ_DC 3U
#define GUI_OBJ_METADC 4U
#define GUI_OBJ_PAL 5U
#define GUI_OBJ_FONT 6U
#define GUI_OBJ_BITMAP 7U
#define GUI_OBJ_REGION 8U
#define GUI_OBJ_METAFILE 9U
#define GUI_OBJ_MEMDC 10U

/* GetStockObject's indexes this module knows, and their handles. */
#define GUI_STOCK_WHITE_BRUSH 0U
#define GUI_STOCK_LTGRAY_BRUSH 1U
#define GUI_STOCK_GRAY_BRUSH 2U
#define GUI_STOCK_DKGRAY_BRUSH 3U
#define GUI_STOCK_BLACK_BRUSH 4U
#define GUI_STOCK_NULL_BRUSH 5U
#define GUI_STOCK_WHITE_PEN 6U
#define GUI_STOCK_BLACK_PEN 7U
#define GUI_STOCK_NULL_PEN 8U
#define GUI_STOCK_OEM_FIXED_FONT 10U
#define GUI_STOCK_ANSI_FIXED_FONT 11U
#define GUI_STOCK_ANSI_VAR_FONT 12U
#define GUI_STOCK_SYSTEM_FONT 13U
#define GUI_STOCK_DEVICE_DEFAULT_FONT 14U
#define GUI_STOCK_DEFAULT_PALETTE 15U
#define GUI_STOCK_SYSTEM_FIXED_FONT 16U
#define GUI_STOCK_DEFAULT_GUI_FONT 17U
#define GUI_STOCK_COUNT 18U

/* The brushes, pens, index 9 and the palette are here; the fonts are not (Q07HANDL). */
#define GUI_STOCK_HANDLE(index) (0x5AEU + 4U * (index))

/*
 * GetSysColorBrush's brushes, one per system colour, which like the stock
 * objects are nobody's and are never deleted. Windows 95's values were not
 * measured; these are clear of every other GDI handle.
 */
#define GUI_SYSTEM_BRUSH_BASE 0x0800U
#define GUI_SYSTEM_BRUSH(index) (GUI_SYSTEM_BRUSH_BASE + 4U * (index))

/*
 * The brush DefWindowProcA answers WM_CTLCOLORSCROLLBAR with: a pattern of
 * alternate pixels in the colours of the DC it is drawn in, as Windows 95's
 * is, nobody's and never deleted. The value is this module's, just past the
 * system colours' brushes (ADR-136).
 */
#define GUI_HALFTONE_BRUSH (GUI_SYSTEM_BRUSH_BASE + 4U * 25U)
/*
 * The bitmap its LOGBRUSH names as lbHatch, which a BS_PATTERN brush's is
 * (Q32SBAR, brush_def); a handle and nothing more (PROVISIONAL).
 */
#define GUI_HALFTONE_BITMAP (GUI_SYSTEM_BRUSH_BASE + 4U * 26U)

/*
 * The 1x1 monochrome bitmap every memory DC starts with: one object, the
 * same in every DC (Q34BMP default, same=yes), nobody's and never deleted.
 * Its handle is this module's, after the halftone bitmap.
 */
#define GUI_DEFAULT_BITMAP (GUI_SYSTEM_BRUSH_BASE + 4U * 27U)

/* bmType of a bitmap made for the screen: "PR" (Q34BMP cc_scr); 0 for every other. */
#define GUI_BITMAP_TYPE_DEVICE 0x5250U

/* The default palette's twenty static colours, which a halftone palette also has here. */
#define GUI_PALETTE_STATIC 20U

typedef enum
{
    GuiGdiPen = 1,
    GuiGdiBrush,
    /* A font: the LOGFONTA it was made from, which the mapper chooses a face for. */
    GuiGdiFont,
    /* Stock object 9: a handle a program can hold, nothing more. */
    GuiGdiOther,
    GuiGdiBitmap,
    GuiGdiPalette,
    /* A region: its rectangles are kept by the window system, as a bitmap's pixels are. */
    GuiGdiRegion,
    /* A metafile DC, recording what is drawn on it (ADR-250). */
    GuiGdiMetafileDc,
    /* A metafile CloseMetaFile made, its records kept. */
    GuiGdiMetafile
} gui_gdi_kind_t;

/*
 * A brush's LOGBRUSH style. A brush made from a DIB is a pattern whose
 * colours are its own; BS_INDEXED and BS_MONOPATTERN are drawn solid and
 * only read back as given (Q113GDI brush).
 */
#define GUI_BS_SOLID 0U
#define GUI_BS_NULL 1U
#define GUI_BS_HATCHED 2U
#define GUI_BS_PATTERN 3U
#define GUI_BS_INDEXED 4U
#define GUI_BS_DIBPATTERN 5U
#define GUI_BS_MONOPATTERN 9U

/*
 * A bitmap as GDI describes it. Its pixels are kept by the window system
 * (ADR-139), one store per object slot; a DIB section's are also in its
 * owner's memory, at @p section_bits.
 */
typedef struct GuiGdiBitmapInfo
{
    uint32_t width;
    uint32_t height;
    uint32_t planes;
    uint32_t bits;
    uint32_t type;
    bool section;
    uint32_t section_bits;
    /* The DIB's own biHeight: negative for one that runs top-down. */
    int32_t section_height;
    uint32_t section_bpp;
    uint32_t section_colors;
    /* A BI_BITFIELDS section's masks (a gfx_fields_t), GfxFieldsNone for BI_RGB. */
    uint32_t section_fields;
    /* What its program says of its size, in no unit GDI knows: SetBitmapDimensionEx's. */
    int16_t dimension_width;
    int16_t dimension_height;
} GuiGdiBitmapInfo;

/*
 * A metafile's records, in a block of its owner's Global memory: a
 * METAHEADER, then each record as Windows lays it out.
 */
typedef struct GuiGdiMetafileInfo
{
    /* The block's Global handle in the owner's memory. */
    uint32_t block;
    /* The bytes written, the header's included. */
    uint32_t size;
    /* The largest record so far, in words, as the header's mtMaxRecord. */
    uint32_t largest;
    /*
     * A metafile DC's state beside its records, the Global handle of a block
     * of the owner's memory as theirs is: the objects its records made and
     * what is selected (gdi32's metafile.c); 0 for a metafile.
     */
    uint32_t state;
} GuiGdiMetafileInfo;

/* GetObjectA's answers, laid out as LOGPEN, LOGBRUSH and LOGFONTA are. */
#define GUI_LOGPEN_SIZE 16U
#define GUI_LOGBRUSH_SIZE 12U
#define GUI_LOGFONT_SIZE 60U
#define GUI_LOGFONT_FACE_SIZE 32U

/*
 * What a pen's or a brush's colour is when PALETTEINDEX gave it: this mark and
 * the number of an entry. Which colour that is, the palette says that the DC
 * holds when they draw in it (Q100PAL pindex).
 */
#define GUI_GDI_PALETTE_ENTRY 0x01000000U

typedef struct GuiGdiObject
{
    uint32_t handle;
    gui_gdi_kind_t kind;
    /* False for NULL_PEN, NULL_BRUSH and a PS_NULL pen: they draw nothing. */
    bool visible;
    /* A pen's width in logical units, 0 for one a pixel wide in every mapping; 0 for a brush. */
    uint32_t width;
    /* A colour, or a palette's entry (GUI_GDI_PALETTE_ENTRY). */
    GfxColor color;
    /* The halftone brush: its colours are the DC's, not its own. */
    bool pattern;
    /* A brush's style, the hatch it draws, and a pattern brush's own copy of its bitmap. */
    uint32_t style;
    uint32_t hatch;
    uint32_t pattern_bitmap;
    /* A palette's entry count. */
    uint32_t colors;
    GuiGdiBitmapInfo bitmap;
    /*
     * A brush is realized when it is selected with no realization left:
     * the DC's brush origin then, on that DC's surface, is where its
     * pattern is laid from in any DC, until UnrealizeObject (Q34BMP org35,
     * org35u; the halftone brush, Q51CCD lv_strip).
     */
    bool realized;
    int32_t origin_x;
    int32_t origin_y;
    /* A created font's LOGFONTA, as the program gave it. */
    uint8_t logfont[GUI_LOGFONT_SIZE];
    /* A region's rectangles, by the window system's name for them. */
    uint32_t region;
    /* A metafile DC's or a metafile's records. */
    GuiGdiMetafileInfo metafile;
} GuiGdiObject;

typedef struct GuiGdiObjects
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_GDI_CAPACITY];
    GuiGdiObject storage[GUI_GDI_CAPACITY];
} GuiGdiObjects;

/**
 * @brief Empty the table; the stock objects need no slot
 */
void gui_gdi_init(GuiGdiObjects *objects);

/**
 * @brief GetStockObject's handle for @p index, or 0 for an index not known here
 */
uint32_t gui_gdi_stock(uint32_t index);

uint32_t gui_gdi_system_brush(uint32_t index);

/**
 * @brief The object a handle names, stock or created, or false
 */
bool gui_gdi_find(const GuiGdiObjects *objects, uint32_t handle, GuiGdiObject *object_out);

/**
 * @brief The next created object of @p kind that @p owner_pid made, from
 *        @p cursor on, which moves past it; NULL when there is none left
 */
GuiGdiObject *gui_gdi_next_owned(GuiGdiObjects *objects, uint32_t *cursor, gui_gdi_kind_t kind,
                                 uint32_t owner_pid);

/**
 * @brief A created object to change, or NULL for a stock object or a stale handle
 */
GuiGdiObject *gui_gdi_get(GuiGdiObjects *objects, uint32_t handle);

/**
 * @brief A created object of @p kind that @p owner_pid made, to change; NULL otherwise
 */
GuiGdiObject *gui_gdi_get_owned(GuiGdiObjects *objects, uint32_t handle, gui_gdi_kind_t kind,
                                uint32_t owner_pid);

/** @brief Whether a pen's or a brush's colour, or a COLORREF, names a palette's entry */
bool gui_gdi_names_entry(uint32_t color);

/** @brief The COLORREF a pen's or a brush's colour was given as */
uint32_t gui_gdi_given_color(GfxColor color);

/**
 * @brief A new pen: @p width 0 is a one-pixel pen, and a PS_NULL one draws nothing
 *
 * @return Its handle, or 0 when the table is full
 */
uint32_t gui_gdi_create_pen(GuiGdiObjects *objects, uint32_t owner_pid, bool visible,
                            uint32_t width, GfxColor color);

/**
 * @brief A new solid brush; black is the stock black brush (Q14GDI)
 *
 * @return Its handle, or 0 when the table is full
 */
uint32_t gui_gdi_create_brush(GuiGdiObjects *objects, uint32_t owner_pid, GfxColor color);

/**
 * @brief A hatch brush: the hatch in @p color, the rest in the DC's background colour
 *
 * @return Its handle, or 0 for an unknown style or a full table
 */
uint32_t gui_gdi_create_hatch_brush(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t style,
                                    GfxColor color);

/**
 * @brief A brush with no bitmap, of CreateBrushIndirect's given style: null,
 *        hatched, indexed or a mono pattern
 *
 * The colour and the hatch are read back as given, whatever is drawn.
 *
 * @return Its handle, or 0 when the table is full
 */
uint32_t gui_gdi_create_styled_brush(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t style,
                                     GfxColor color, uint32_t hatch);

/**
 * @brief A pattern brush drawing @p bitmap_copy, a bitmap made for it alone
 *
 * The brush owns the copy: deleting the brush deletes it.
 *
 * @param style GUI_BS_PATTERN, or GUI_BS_DIBPATTERN for one made from a DIB
 * @return Its handle, or 0 when the table is full
 */
uint32_t gui_gdi_create_pattern_brush(GuiGdiObjects *objects, uint32_t owner_pid,
                                      uint32_t bitmap_copy, uint32_t style);

/**
 * @brief A new bitmap object described by @p bitmap
 *
 * @return Its handle, or 0 when the table is full
 */
uint32_t gui_gdi_create_bitmap(GuiGdiObjects *objects, uint32_t owner_pid,
                               const GuiGdiBitmapInfo *bitmap);

/**
 * @brief A new palette of @p colors entries (the static ones, here)
 */
uint32_t gui_gdi_create_palette(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t colors);

/**
 * @brief A region object whose rectangles the window system keeps as @p region; 0 when full
 */
uint32_t gui_gdi_create_region(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t region);

/**
 * @brief A metafile DC still recording, or with @p closed a metafile, holding @p records
 *
 * GetObjectType answers OBJ_METADC or OBJ_METAFILE for it; nothing selects
 * or describes it. 0 when the table is full.
 */
uint32_t gui_gdi_create_metafile(GuiGdiObjects *objects, uint32_t owner_pid, bool closed,
                                 GuiGdiMetafileInfo records);

/**
 * @brief A font made from a LOGFONTA, which is kept as it was given
 */
uint32_t gui_gdi_create_font(GuiGdiObjects *objects, uint32_t owner_pid,
                             const uint8_t logfont[GUI_LOGFONT_SIZE]);

/**
 * @brief Whether a handle is a stock font's, whose size is in pixels in every mapping (Q119MTX)
 */
bool gui_gdi_is_stock_font(uint32_t handle);

/**
 * @brief What the mapper is asked for a font: a created font's LOGFONTA, or
 *        a stock font's own (DEVICE_DEFAULT_FONT's names no face and is
 *        drawn as Courier 16, Q35FONT stocktm)
 *
 * @return false for a handle that names no font
 */
bool gui_gdi_font_request(const GuiGdiObjects *objects, uint32_t handle,
                          GuiFontRequest *request_out);

/**
 * @brief A LOGFONTA's fields as the mapper takes them
 */
void gui_gdi_request_of(const uint8_t logfont[GUI_LOGFONT_SIZE], GuiFontRequest *request_out);

/**
 * @brief The default palette's colours, which DIB_PAL_COLORS indexes
 */
const GfxColor *gui_gdi_default_palette(void);

/**
 * @brief The created object's slot, which the window system keeps its pixels by
 */
bool gui_gdi_slot(const GuiGdiObjects *objects, uint32_t handle, uint32_t *slot_out);

/**
 * @brief GetObjectType's answer for anything but a DC, 0 for a handle that names nothing
 */
uint32_t gui_gdi_object_type(const GuiGdiObjects *objects, uint32_t handle);

/**
 * @brief Told of each object a delete or a release frees, before its slot goes
 */
typedef void (*GuiGdiFreed)(void *context, const GuiGdiObject *object, uint32_t slot);

/**
 * @brief DeleteObject: whether it succeeded
 *
 * A pattern brush takes its bitmap copy with it.
 *
 * @param selected Whether any DC has the object selected, which keeps it
 * @param freed Told of every object freed, or NULL
 */
bool gui_gdi_delete(GuiGdiObjects *objects, uint32_t handle, bool selected, GuiGdiFreed freed,
                    void *context);

/**
 * @brief Free every object a process created
 */
uint32_t gui_gdi_release_owner(GuiGdiObjects *objects, uint32_t owner_pid, GuiGdiFreed freed,
                               void *context);

/**
 * @brief How many created objects are held
 */
uint32_t gui_gdi_live(const GuiGdiObjects *objects);

#define GUI_BITMAP_SIZE 24U
#define GUI_DIBSECTION_SIZE 84U
#define GUI_GDI_DESCRIPTION_SIZE GUI_DIBSECTION_SIZE

/**
 * @brief An object described as GetObjectA describes it
 *
 * @param out Room for GUI_GDI_DESCRIPTION_SIZE bytes, little-endian as the
 * program reads them
 * A bitmap is a DIBSECTION, whose BITMAP is all a DDB fills in (bmBits
 * NULL; GetObjectA answers 84 for any bitmap, Q52BMP2 objsize); a DIB
 * section's header filled in, with its bit fields if it has them (Q34BMP
 * dibsec, Q52BMP2 fields); a palette its entry count as a WORD, in four
 * bytes.
 *
 * @return How many bytes the description takes, or 0 for a handle that names
 * nothing described
 */
uint32_t gui_gdi_describe(const GuiGdiObjects *objects, uint32_t handle, uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_GDI_H_ */
