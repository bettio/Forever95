/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "process.h"
#include "user32_internal.h"

/*
 * Palettes on a screen that has none (Q34BMP palette, nearest). Every
 * palette here holds the twenty static colours: the default one, and a
 * halftone one, which on Windows 95's True Color screen was those twenty
 * too. Realizing changes nothing, and a colour is its own nearest.
 */

/* What GetSystemPaletteEntries answers on such a screen (Q34BMP sys=256). */
#define SYSTEM_PALETTE_SIZE 256U
#define STATIC_HALF (GUI_PALETTE_STATIC / 2U)

static bool is_palette(DWORD handle, GuiGdiObject *object_out)
{
    return gui_gdi_find(&user32_desktop()->gdi, handle, object_out) &&
           object_out->kind == GuiGdiPalette;
}

/* A PALETTEENTRY: red, green, blue, flags. */
static bool write_entry(void *entries, uint32_t at, GfxColor color)
{
    uint8_t entry[4] = {(uint8_t) GFX_COLOR_RED(color), (uint8_t) GFX_COLOR_GREEN(color),
                        (uint8_t) GFX_COLOR_BLUE(color), 0};

    return process_copy_out((uint8_t *) entries + at * 4U, entry, sizeof(entry));
}

DWORD WINAPI g32_CreateHalftonePalette(DWORD hdc)
{
    GuiCall call;
    DWORD palette = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        palette =
            gui_gdi_create_palette(&user32_desktop()->gdi, call.context.pid, GUI_PALETTE_STATIC);
    }

    gui_gateway_leave(&call);

    return palette;
}

/* The previous palette comes back: the default one for a new DC (Q34BMP oldstock). */
DWORD WINAPI g32_SelectPalette(DWORD hdc, DWORD hpal, BOOL bForceBackground)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD previous = 0;

    (void) bForceBackground;
    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && is_palette(hpal, &object)) {
        previous = dc->palette;
        dc->palette = hpal;
    }

    gui_gateway_leave(&call);

    return previous;
}

/* No entry ever changes on a screen with no palette (Q34BMP real=0). */
DWORD WINAPI g32_RealizePalette(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    DWORD answer = gdi32_own_dc(&call, hdc) != NULL ? 0 : GDI_ERROR;

    gui_gateway_leave(&call);

    return answer;
}

/* With no buffer, the entry count; otherwise as many as fit from @p iStartIndex. */
DWORD WINAPI g32_GetPaletteEntries(DWORD hpal, DWORD iStartIndex, DWORD nEntries, void *lppe)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (is_palette(hpal, &object)) {
        if (lppe == NULL) {
            copied = object.colors;
        }
        for (uint32_t index = iStartIndex;
             lppe != NULL && index < object.colors && index < iStartIndex + nEntries; index++) {
            if (!write_entry(lppe, index - iStartIndex, gui_gdi_default_palette()[index])) {
                break;
            }
            copied++;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

/*
 * A palette screen's system palette has the static colours at both ends;
 * this one answers 256 entries laid out that way, black between
 * (PROVISIONAL: Q34BMP printed only the count).
 */
DWORD WINAPI g32_GetSystemPaletteEntries(DWORD hdc, DWORD iStartIndex, DWORD nEntries, void *lppe)
{
    GuiCall call;
    DWORD copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        if (lppe == NULL) {
            copied = SYSTEM_PALETTE_SIZE;
        }
        for (uint32_t index = iStartIndex;
             lppe != NULL && index < SYSTEM_PALETTE_SIZE && index < iStartIndex + nEntries;
             index++) {
            GfxColor color = GFX_RGB(0, 0, 0);

            if (index < STATIC_HALF) {
                color = gui_gdi_default_palette()[index];
            } else if (index >= SYSTEM_PALETTE_SIZE - STATIC_HALF) {
                color =
                    gui_gdi_default_palette()[index - (SYSTEM_PALETTE_SIZE - GUI_PALETTE_STATIC)];
            }
            if (!write_entry(lppe, index - iStartIndex, color)) {
                break;
            }
            copied++;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

/*
 * The colour itself, except in a memory DC whose bitmap keeps black and
 * white only (Q34BMP nearest: 100 grey black, 160 grey white).
 */
DWORD WINAPI g32_GetNearestColor(DWORD hdc, DWORD crColor)
{
    GuiCall call;
    GuiGdiObject object;
    DWORD nearest = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GfxColor color = gdi32_color(crColor);
        bool mono = dc->memory && gui_gdi_find(&user32_desktop()->gdi, dc->bitmap, &object) &&
                    object.kind == GuiGdiBitmap &&
                    (object.bitmap.section ? object.bitmap.section_bpp
                                           : object.bitmap.planes * object.bitmap.bits) == 1U;

        nearest = gdi32_colorref(mono ? gfx_mono_of(color) : color);
    }

    gui_gateway_leave(&call);

    return nearest;
}
