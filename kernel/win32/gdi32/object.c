/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "process.h"
#include "user32_internal.h"

#define PS_NULL 5U

/* What SetBkMode leaves: anything but OPAQUE reads back as TRANSPARENT (Q14GDI bkmode). */
#define OPAQUE_MODE GUI_BK_OPAQUE

GfxColor gdi32_color(DWORD colorref)
{
    return GFX_RGB(colorref & 0xFFU, (colorref >> 8) & 0xFFU, (colorref >> 16) & 0xFFU);
}

DWORD gdi32_colorref(GfxColor color)
{
    return GFX_COLOR_RED(color) | (GFX_COLOR_GREEN(color) << 8) | (GFX_COLOR_BLUE(color) << 16);
}

GuiDc *gdi32_own_dc(const GuiCall *call, DWORD hdc)
{
    GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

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
 * The previous object of the same kind comes back. A font is kept, but text
 * is still drawn in the one font there is (PROVISIONAL); the palette is
 * SelectPalette's business, not this call's.
 */
DWORD WINAPI g32_SelectObject(DWORD hdc, DWORD hgdiobj)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD previous = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t *slot = NULL;

    if (dc != NULL && gui_gdi_find(&user32_desktop()->gdi, hgdiobj, &object)) {
        slot = slot_of(dc, object.kind);
    }
    if (slot != NULL) {
        previous = *slot;
        *slot = hgdiobj;
    }

    gui_gateway_leave(&call);

    return previous;
}

DWORD WINAPI g32_DeleteObject(DWORD hObject)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    User32Desktop *state = user32_desktop();
    BOOL deleted =
        gui_gdi_delete(&state->gdi, hObject, gui_dc_selects(&state->dcs, hObject), NULL, NULL)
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

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = gdi32_colorref(dc->text_color);
        dc->text_color = gdi32_color(crColor);
    }

    gui_gateway_leave(&call);

    return previous;
}

DWORD WINAPI g32_SetBkMode(DWORD hdc, LONG iBkMode)
{
    GuiCall call;
    DWORD previous = 0;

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

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = gdi32_colorref(dc->background_color);
        dc->background_color = gdi32_color(crColor);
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

/*
 * Text is only ever aligned TA_LEFT | TA_TOP and mapped MM_TEXT here, which
 * is what a DC starts with (Q06METR); nothing can change either yet.
 */
DWORD WINAPI g32_GetTextAlign(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    DWORD align = gdi32_own_dc(&call, hdc) != NULL ? TA_LEFT_TOP : GDI_ERROR;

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
