/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

#define PS_NULL 5U

/* What SetBkMode leaves: anything but OPAQUE reads back as TRANSPARENT (Q14GDI bkmode). */
#define OPAQUE_MODE GUI_BK_OPAQUE

GfxColor gdi32_color(DWORD colorref)
{
    return GFX_RGB(colorref & 0xFFU, (colorref >> 8) & 0xFFU, (colorref >> 16) & 0xFFU);
}

/* A colour PALETTEINDEX names: the high byte 1, the index in the low word. */
#define PALETTE_INDEX_FLAG 0x01000000U

GfxColor gdi32_dc_color(const GuiDc *dc, DWORD colorref)
{
    if ((colorref & 0xFF000000U) == PALETTE_INDEX_FLAG) {
        return gdi32_palette_color(dc->palette, colorref & 0xFFFFU);
    }

    return gdi32_color(colorref);
}

DWORD gdi32_colorref(GfxColor color)
{
    return GFX_COLOR_RED(color) | (GFX_COLOR_GREEN(color) << 8) | (GFX_COLOR_BLUE(color) << 16);
}

GuiDc *gdi32_own_dc(const GuiCall *call, DWORD hdc)
{
    GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (dc == NULL) {
        gdi32_metafile_refuse(call, hdc);
    }

    return dc != NULL && dc->owner_tid == call->context.tid ? dc : NULL;
}

/*
 * PS_NULL draws nothing; every other style is drawn solid (PROVISIONAL: only
 * PS_SOLID was measured). A width of 0 is a one-pixel pen, as is a negative
 * one here (PROVISIONAL).
 */
DWORD WINAPI g32_CreatePen(LONG fnPenStyle, LONG nWidth, DWORD crColor)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD pen =
        gui_gdi_create_pen(&user32_desktop()->gdi, call.context.pid, (DWORD) fnPenStyle != PS_NULL,
                           nWidth > 0 ? (DWORD) nWidth : 1, gdi32_color(crColor));

    gui_gateway_leave(&call);

    return pen;
}

/* ExtCreatePen's style bits. */
#define PS_STYLE_MASK 0x0000000FU
#define PS_TYPE_MASK 0x000F0000U
#define PS_GEOMETRIC 0x00010000U

/*
 * A cosmetic pen is one pixel wide; a geometric one is as wide as asked, its
 * ends and joins those of every wide pen here (PROVISIONAL); PS_NULL draws
 * nothing, and every other style is solid, as CreatePen's are. The colour is
 * the LOGBRUSH's. A cosmetic pen wider than one, or a brush that cannot be
 * read, answers 0 (PROVISIONAL: Q100GDI).
 */
DWORD WINAPI g32_ExtCreatePen(DWORD dwPenStyle, DWORD dwWidth, const void *lplb, DWORD dwStyleCount,
                              const DWORD *lpStyle)
{
    GuiCall call;
    DWORD brush[3];
    bool geometric = (dwPenStyle & PS_TYPE_MASK) == PS_GEOMETRIC;

    (void) dwStyleCount;
    (void) lpStyle;
    if (!process_copy_in(brush, lplb, sizeof(brush)) || (!geometric && dwWidth != 1)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD pen = gui_gdi_create_pen(&user32_desktop()->gdi, call.context.pid,
                                   (dwPenStyle & PS_STYLE_MASK) != PS_NULL,
                                   geometric && dwWidth > 0 ? dwWidth : 1, gdi32_color(brush[1]));

    gui_gateway_leave(&call);

    return pen;
}

DWORD WINAPI g32_CreateSolidBrush(DWORD crColor)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD brush =
        gui_gdi_create_brush(&user32_desktop()->gdi, call.context.pid, gdi32_color(crColor));

    gui_gateway_leave(&call);

    return brush;
}

/* Every failure here leaves the last error alone (Q14GDI). */
DWORD WINAPI g32_GetStockObject(LONG fnObject)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD object = fnObject >= 0 ? gui_gdi_stock((uint32_t) fnObject) : 0;

    gui_gateway_leave(&call);

    return object;
}

/* The DC's slot for an object of that kind, or NULL for one that cannot be selected. */
static uint32_t *slot_of(GuiDc *dc, gui_gdi_kind_t kind)
{
    switch (kind) {
    case GuiGdiPen:
        return &dc->pen;
    case GuiGdiBrush:
        return &dc->brush;
    case GuiGdiFont:
        return &dc->font;
    default:
        return NULL;
    }
}

/*
 * A bitmap goes only into a memory DC, and only while no other DC has it:
 * the second DC gets NULL (Q34BMP limits). Every memory DC can hold the
 * default bitmap at once. The DC then draws on the whole bitmap.
 */
static DWORD select_bitmap(GuiDc *dc, DWORD bitmap, const GuiGdiObject *object)
{
    const GuiDc *holder = gui_dc_selecting_bitmap(&user32_desktop()->dcs, bitmap);
    DWORD previous = dc->bitmap;
    RECT whole = {0, 0, (int32_t) object->bitmap.width, (int32_t) object->bitmap.height};

    if (!dc->memory || (bitmap != GUI_DEFAULT_BITMAP && holder != NULL && holder != dc)) {
        return 0;
    }
    dc->bitmap = bitmap;
    dc->clip = whole;

    return previous;
}

/*
 * A brush is realized as it is selected, unless it still is: the DC's brush
 * origin of that moment, where that DC lies on its surface, is where its
 * pattern is laid from in any DC after, until UnrealizeObject. Q34BMP showed
 * a new origin waiting for UnrealizeObject and a selection (org35, org35u),
 * and Q51CCD the halftone brush, realized at the screen's corner, laid from
 * there in a window (gui_gdi.c). That a program's own brush laid in another
 * DC keeps where it was realized, and that selecting it again in the same
 * DC without UnrealizeObject keeps the old origin, is the SDK's account of
 * Windows 95, not measured (PROVISIONAL).
 */
static void realize(const GuiDc *dc, DWORD brush)
{
    GuiGdiObject *object = gui_gdi_get(&user32_desktop()->gdi, brush);

    if (object != NULL && object->kind == GuiGdiBrush && !object->realized) {
        object->realized = true;
        object->origin_x = dc->origin_x + dc->brush_origin_x;
        object->origin_y = dc->origin_y + dc->brush_origin_y;
    }
}

/*
 * The previous object of the same kind comes back; text is drawn in the
 * face a selected font maps to. The palette is SelectPalette's business, not
 * this call's. A region is not selected but copied into the clip, as
 * SelectClipRgn does, and the answer is the clip's type (PROVISIONAL:
 * unmeasured; the SDK's account).
 */
DWORD WINAPI g32_SelectObject(DWORD hdc, DWORD hgdiobj)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD previous = 0;

    if (gdi32_metafile_select(hdc, hgdiobj, &previous)) {
        return previous;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t *slot = NULL;
    bool found = dc != NULL && gui_gdi_find(&user32_desktop()->gdi, hgdiobj, &object);

    if (found && object.kind == GuiGdiBitmap) {
        previous = select_bitmap(dc, hgdiobj, &object);
    } else if (found && object.kind == GuiGdiRegion) {
        previous = gdi32_select_clip(dc, hgdiobj);
    } else if (found) {
        slot = slot_of(dc, object.kind);
    }
    if (slot != NULL) {
        previous = *slot;
        *slot = hgdiobj;
        if (object.kind == GuiGdiBrush) {
            realize(dc, hgdiobj);
        }
    }

    gui_gateway_leave(&call);

    return previous;
}

DWORD WINAPI g32_DeleteObject(DWORD hObject)
{
    GuiCall call;

    gdi32_metafile_forget(hObject);

    gui_gateway_enter(&call, GuiOpGdiObject);

    User32Desktop *state = user32_desktop();
    uint32_t deleting = call.context.pid;
    GuiGdiObject object;
    /* A metafile DC or a metafile has calls of its own to end it (PROVISIONAL). */
    bool metafile = gui_gdi_find(&state->gdi, hObject, &object) && gdi32_metafile_kind(&object);
    BOOL deleted =
        !metafile && gui_gdi_delete(&state->gdi, hObject, gui_dc_selects(&state->dcs, hObject),
                                    user32_gdi_freed, &deleting)
            ? TRUE
            : FALSE;

    gui_gateway_leave(&call);

    return deleted;
}

/*
 * A pen as LOGPEN, a brush as LOGBRUSH, a font as LOGFONTA. With no buffer
 * the answer is the size; a shorter buffer gets the start of it (PROVISIONAL:
 * Q24FIND read only a whole font).
 */
LONG WINAPI g32_GetObjectA(DWORD hgdiobj, LONG cbBuffer, void *lpvObject)
{
    GuiCall call;
    uint8_t description[GUI_GDI_DESCRIPTION_SIZE];
    LONG answer = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint32_t size = gui_gdi_describe(&user32_desktop()->gdi, hgdiobj, description);

    if (size != 0 && lpvObject == NULL) {
        answer = (LONG) size;
    } else if (size != 0 && cbBuffer > 0) {
        uint32_t copied = (uint32_t) cbBuffer < size ? (uint32_t) cbBuffer : size;

        answer = process_copy_out(lpvObject, description, copied) ? (LONG) copied : 0;
    }

    gui_gateway_leave(&call);

    return answer;
}

DWORD WINAPI g32_SetTextColor(DWORD hdc, DWORD crColor)
{
    GuiCall call;
    DWORD previous = CLR_INVALID;
    const uint32_t colour[] = {crColor & 0xFFFFU, crColor >> 16};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETTEXTCOLOR, colour, 2, &recorded)) {
        return (DWORD) recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = gdi32_colorref(dc->text_color);
        dc->text_color = gdi32_dc_color(dc, crColor);
    }

    gui_gateway_leave(&call);

    return previous;
}

DWORD WINAPI g32_SetBkMode(DWORD hdc, LONG iBkMode)
{
    GuiCall call;
    DWORD previous = 0;
    const uint32_t mode[] = {(uint32_t) iBkMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETBKMODE, mode, 1, &recorded)) {
        return (DWORD) recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = dc->background_mode;
        dc->background_mode = (DWORD) iBkMode == OPAQUE_MODE ? GUI_BK_OPAQUE : GUI_BK_TRANSPARENT;
    }

    gui_gateway_leave(&call);

    return previous;
}

/* The DC's colours and modes, CLR_INVALID or 0 for a DC that is not the caller's. */
DWORD WINAPI g32_GetTextColor(DWORD hdc)
{
    GuiCall call;
    DWORD colour = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        colour = gdi32_colorref(dc->text_color);
    }

    gui_gateway_leave(&call);

    return colour;
}

DWORD WINAPI g32_GetBkColor(DWORD hdc)
{
    GuiCall call;
    DWORD colour = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        colour = gdi32_colorref(dc->background_color);
    }

    gui_gateway_leave(&call);

    return colour;
}

/* What an opaque TextOutA fills behind its text with (Q06METR's default is white). */
DWORD WINAPI g32_SetBkColor(DWORD hdc, DWORD crColor)
{
    GuiCall call;
    DWORD previous = CLR_INVALID;
    const uint32_t colour[] = {crColor & 0xFFFFU, crColor >> 16};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETBKCOLOR, colour, 2, &recorded)) {
        return (DWORD) recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = gdi32_colorref(dc->background_color);
        dc->background_color = gdi32_dc_color(dc, crColor);
    }

    gui_gateway_leave(&call);

    return previous;
}

DWORD WINAPI g32_GetBkMode(DWORD hdc)
{
    GuiCall call;
    DWORD mode = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        mode = dc->background_mode;
    }

    gui_gateway_leave(&call);

    return mode;
}

/* SetTextAlign's alignment, TA_LEFT | TA_TOP to start with (Q06METR, Q35FONT cp). */
DWORD WINAPI g32_GetTextAlign(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    DWORD align = dc != NULL ? dc->text_align : GDI_ERROR;

    gui_gateway_leave(&call);

    return align;
}

LONG WINAPI g32_GetMapMode(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    LONG mode = gdi32_own_dc(&call, hdc) != NULL ? MM_TEXT : 0;

    gui_gateway_leave(&call);

    return mode;
}

/* The position is in the DC's own coordinates; the old one is written only when asked for. */
BOOL WINAPI g32_MoveToEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint)
{
    GuiCall call;
    BOOL moved = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        POINT previous = {dc->position_x, dc->position_y};

        if (lpPoint == NULL || process_copy_out(lpPoint, &previous, sizeof(previous))) {
            dc->position_x = X;
            dc->position_y = Y;
            moved = TRUE;
        }
    }

    gui_gateway_leave(&call);

    return moved;
}

/*
 * A pattern brush keeps its own copy of the bitmap's top-left 8 by 8
 * pixels, so the bitmap can go first; a monochrome bitmap stays one, to
 * take the colours of the DC it is drawn in (Q34BMP mpat).
 */
DWORD WINAPI g32_CreatePatternBrush(DWORD hbmp)
{
    GuiCall call;
    GuiGdiObject object;
    GfxSurface source;
    GfxSurface copy;
    DWORD brush = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (gui_gdi_find(&user32_desktop()->gdi, hbmp, &object) && object.kind == GuiGdiBitmap &&
        user32_bitmap_surface(hbmp, &source)) {
        bool mono = (object.bitmap.section ? object.bitmap.section_bpp
                                           : object.bitmap.planes * object.bitmap.bits) == 1U;
        GuiGdiBitmapInfo info = {
            .width =
                object.bitmap.width < GFX_PATTERN_SIZE ? object.bitmap.width : GFX_PATTERN_SIZE,
            .height =
                object.bitmap.height < GFX_PATTERN_SIZE ? object.bitmap.height : GFX_PATTERN_SIZE,
            .planes = 1,
            .bits = mono ? 1U : SCREEN_BITS_PER_PIXEL,
            .type = mono ? 0U : GUI_BITMAP_TYPE_DEVICE,
        };

        user32_bitmap_pull(hbmp);

        DWORD bitmap = user32_bitmap_create(call.context.pid, &info);

        if (bitmap != 0 && user32_bitmap_surface(bitmap, &copy)) {
            for (uint32_t y = 0; y < info.height; y++) {
                for (uint32_t x = 0; x < info.width; x++) {
                    gfx_surface_row(&copy, y)[x] = gfx_surface_read(&source, x, y);
                }
            }
            brush = gui_gdi_create_pattern_brush(&user32_desktop()->gdi, call.context.pid, bitmap);
        }
        if (bitmap != 0 && brush == 0) {
            uint32_t deleting = call.context.pid;

            gui_gdi_delete(&user32_desktop()->gdi, bitmap, false, user32_gdi_freed, &deleting);
        }
    }

    gui_gateway_leave(&call);

    return brush;
}

DWORD WINAPI g32_CreateHatchBrush(LONG fnStyle, DWORD clrref)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD brush = fnStyle >= 0
                      ? gui_gdi_create_hatch_brush(&user32_desktop()->gdi, call.context.pid,
                                                   (uint32_t) fnStyle, gdi32_color(clrref))
                      : 0;

    gui_gateway_leave(&call);

    return brush;
}

/* The DC's brush origin, in its device coordinates; the old one written only when asked for. */
BOOL WINAPI g32_SetBrushOrgEx(DWORD hdc, LONG nXOrg, LONG nYOrg, POINT *lppt)
{
    GuiCall call;
    BOOL set = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        POINT previous = {dc->brush_origin_x, dc->brush_origin_y};

        if (lppt == NULL || process_copy_out(lppt, &previous, sizeof(previous))) {
            dc->brush_origin_x = nXOrg;
            dc->brush_origin_y = nYOrg;
            set = TRUE;
        }
    }

    gui_gateway_leave(&call);

    return set;
}

BOOL WINAPI g32_GetBrushOrgEx(DWORD hdc, POINT *lppt)
{
    GuiCall call;
    BOOL got = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        POINT origin = {dc->brush_origin_x, dc->brush_origin_y};

        got = process_copy_out(lppt, &origin, sizeof(origin)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return got;
}

/* A brush takes the DC's origin again at its next selection; a palette has nothing to undo. */
BOOL WINAPI g32_UnrealizeObject(DWORD hgdiobj)
{
    GuiCall call;
    GuiGdiObject object;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    User32Desktop *state = user32_desktop();

    if (gui_gdi_find(&state->gdi, hgdiobj, &object) &&
        (object.kind == GuiGdiBrush || object.kind == GuiGdiPalette)) {
        GuiGdiObject *created = gui_gdi_get(&state->gdi, hgdiobj);

        if (created != NULL) {
            created->realized = false;
        }
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

/* A DC is OBJ_DC or OBJ_MEMDC; anything else as the GDI table says, 0 for nothing (Q34BMP). */
DWORD WINAPI g32_GetObjectType(DWORD h)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    User32Desktop *state = user32_desktop();
    const GuiDc *dc = gui_dc_find(&state->dcs, h);
    DWORD type =
        dc != NULL ? (dc->memory ? OBJ_MEMDC : OBJ_DC) : gui_gdi_object_type(&state->gdi, h);

    gui_gateway_leave(&call);

    return type;
}

/* A window DC answers no bitmap (PROVISIONAL). */
DWORD WINAPI g32_GetCurrentObject(DWORD hdc, DWORD uObjectType)
{
    GuiCall call;
    DWORD object = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        switch (uObjectType) {
        case OBJ_PEN:
            object = dc->pen;
            break;
        case OBJ_BRUSH:
            object = dc->brush;
            break;
        case OBJ_PAL:
            object = dc->palette;
            break;
        case OBJ_FONT:
            object = dc->font;
            break;
        case OBJ_BITMAP:
            object = dc->memory ? dc->bitmap : 0;
            break;
        default:
            break;
        }
    }

    gui_gateway_leave(&call);

    return object;
}
