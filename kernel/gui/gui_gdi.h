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
#define GUI_GDI_CAPACITY 64U

#define GUI_OBJECT_PEN 3U
#define GUI_OBJECT_BRUSH 4U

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

typedef enum
{
    GuiGdiPen = 1,
    GuiGdiBrush,
    /* A font can be selected, but text is drawn in the one font there is. */
    GuiGdiFont,
    /* Stock object 9 and DEFAULT_PALETTE: handles a program can hold, nothing more. */
    GuiGdiOther
} gui_gdi_kind_t;

typedef struct GuiGdiObject
{
    uint32_t handle;
    gui_gdi_kind_t kind;
    /* False for NULL_PEN, NULL_BRUSH and a PS_NULL pen: they draw nothing. */
    bool visible;
    /* A pen's width in pixels, 1 for a cosmetic one; 0 for a brush. */
    uint32_t width;
    GfxColor color;
    /* The halftone brush: its colours are the DC's, not its own. */
    bool pattern;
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
 * @brief DeleteObject: whether it succeeded
 *
 * @param selected Whether any DC has the object selected, which keeps it
 */
bool gui_gdi_delete(GuiGdiObjects *objects, uint32_t handle, bool selected);

/**
 * @brief Free every object a process created
 */
uint32_t gui_gdi_release_owner(GuiGdiObjects *objects, uint32_t owner_pid);

/**
 * @brief How many created objects are held
 */
uint32_t gui_gdi_live(const GuiGdiObjects *objects);

/* GetObjectA's answers, laid out as LOGPEN, LOGBRUSH and LOGFONTA are. */
#define GUI_LOGPEN_SIZE 16U
#define GUI_LOGBRUSH_SIZE 12U
#define GUI_LOGFONT_SIZE 60U
#define GUI_LOGFONT_FACE_SIZE 32U
#define GUI_GDI_DESCRIPTION_SIZE GUI_LOGFONT_SIZE

/**
 * @brief An object described as GetObjectA describes it
 *
 * @param out Room for GUI_GDI_DESCRIPTION_SIZE bytes, little-endian as the
 * program reads them
 * @return How many bytes the description takes, or 0 for a handle that names
 * no pen, brush or font
 */
uint32_t gui_gdi_describe(const GuiGdiObjects *objects, uint32_t handle, uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_GDI_H_ */
