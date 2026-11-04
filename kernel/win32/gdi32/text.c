/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "font.h"
#include "gdi32_internal.h"
#include "libk.h"

#include "gui_gateway.h"
#include "gui_paint.h"
#include "process.h"
#include "user32_internal.h"

/* The most text one call draws; the rest of a longer string is not drawn (PROVISIONAL). */
#define TEXT_OUT_LIMIT 256U

/*
 * One call is one semantic drawing operation, never a pixel at a time
 * (documents/02 §16). The text is drawn in the system font with (x, y) as
 * its first cell's top left, as TA_TOP places it (Q06METR), in the DC's text
 * colour on its background colour unless the background is transparent, and
 * only where the DC may draw and no window above covers it (ADR-076). The
 * font is Spleen, not System: the pixels differ from Windows 95's, where the
 * text goes does not (ADR-074).
 */
BOOL WINAPI g32_TextOutA(DWORD hdc, LONG nXStart, LONG nYStart, const char *lpString,
                         LONG cchString)
{
    GuiCall call;
    char text[TEXT_OUT_LIMIT];
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpTextOut);

    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    uint32_t length = cchString < 0 ? 0 : (uint32_t) cchString;

    if (length > TEXT_OUT_LIMIT) {
        length = TEXT_OUT_LIMIT;
    }

    if (dc != NULL && dc->owner_tid == call.context.tid &&
        process_copy_in(text, lpString, length)) {
        GfxSurface *surface = user32_dc_surface(dc);
        GuiRegion visible;

        if (surface != NULL && user32_dc_visible(dc, dc->clip, &visible)) {
            const GfxColor *background =
                dc->background_mode == GUI_BK_OPAQUE ? &dc->background_color : NULL;

            user32_dc_begin(dc, &visible);
            gui_paint_text(surface, &visible, dc->origin_x + nXStart, dc->origin_y + nYStart, text,
                           length, dc->text_color, background);
            user32_dc_end(dc, &visible);
        }
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * The system font's widths are Spleen's, not Windows 95's System: a program
 * that lays text out by them lays it out for what is drawn here (ADR-074).
 * Its heights are Windows 95's System font's (Q06METR), which programs space
 * their rows by (the Calculator its whole button grid); Spleen's shorter
 * glyphs sit in the top of that cell, the rest counting as internal leading.
 * It is a fixed-pitch face, so TMPF_FIXED_PITCH is clear, which is how
 * TEXTMETRIC says fixed.
 */
#define SYSTEM_FONT_HEIGHT GDI32_SYSTEM_FONT_HEIGHT
#define SYSTEM_FONT_ASCENT GDI32_SYSTEM_FONT_ASCENT
BOOL WINAPI g32_GetTextMetricsA(DWORD hdc, TEXTMETRICA *lptm)
{
    GuiCall call;
    BOOL answered = FALSE;
    TEXTMETRICA metrics;

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        const GfxFont *font = gfx_font_system();

        memset(&metrics, 0, sizeof(metrics));
        metrics.tmHeight = SYSTEM_FONT_HEIGHT;
        metrics.tmAscent = SYSTEM_FONT_ASCENT;
        metrics.tmDescent = SYSTEM_FONT_HEIGHT - SYSTEM_FONT_ASCENT;
        metrics.tmInternalLeading = SYSTEM_FONT_HEIGHT - (LONG) font->height;
        metrics.tmAveCharWidth = font->maximum_width;
        metrics.tmMaxCharWidth = font->maximum_width;
        metrics.tmWeight = FW_NORMAL;
        metrics.tmDigitizedAspectX = SCREEN_DPI;
        metrics.tmDigitizedAspectY = SCREEN_DPI;
        metrics.tmFirstChar = ' ';
        metrics.tmLastChar = 0xFF;
        metrics.tmDefaultChar = '?';
        metrics.tmBreakChar = ' ';
        metrics.tmPitchAndFamily = FF_MODERN;
        metrics.tmCharSet = ANSI_CHARSET;
        answered = process_copy_out(lptm, &metrics, sizeof(metrics)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/*
 * Every cell is the same width, so a string's extent is its length in cells;
 * its height is the font's, as GetTextMetricsA tells it (Q06METR: 16 for the
 * System font, where Spleen draws 12).
 */
BOOL WINAPI g32_GetTextExtentPointA(DWORD hdc, const char *lpString, LONG cbString, SIZE *lpSize)
{
    GuiCall call;
    BOOL answered = FALSE;

    (void) lpString;

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL && cbString >= 0) {
        const GfxFont *font = gfx_font_system();
        SIZE size = {cbString * font->maximum_width, SYSTEM_FONT_HEIGHT};

        answered = process_copy_out(lpSize, &size, sizeof(size)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/*
 * What the screen is, for any DC on it, a memory DC included: its size, its
 * depth, one plane and 96 dots per inch (Q06METR; the reference machine's
 * depth was 8, this one's is 32). NUMCOLORS is -1 above 8 bits, as Win32
 * says. RASTERCAPS is what Windows 95's True Color screen answered, a
 * 16-bit value widened with its sign, without RC_PALETTE; it had no palette
 * and no colour resolution either (Q34BMP caps). Anything else was not
 * measured and answers 0 (PROVISIONAL).
 */
LONG WINAPI g32_GetDeviceCaps(DWORD hdc, LONG nIndex)
{
    GuiCall call;
    LONG answer = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    GfxSurface *surface = user32_surface();

    if (gdi32_own_dc(&call, hdc) != NULL && surface != NULL) {
        switch (nIndex) {
        case TECHNOLOGY:
            answer = DT_RASDISPLAY;
            break;
        case HORZRES:
            answer = (LONG) surface->width;
            break;
        case VERTRES:
            answer = (LONG) surface->height;
            break;
        case BITSPIXEL:
            answer = SCREEN_BITS_PER_PIXEL;
            break;
        case PLANES:
            answer = 1;
            break;
        case NUMCOLORS:
            answer = -1;
            break;
        case RASTERCAPS:
            answer = (LONG) SCREEN_RASTER_CAPS;
            break;
        case LOGPIXELSX:
        case LOGPIXELSY:
            answer = SCREEN_DPI;
            break;
        default:
            break;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}
