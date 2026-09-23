/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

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
        GfxSurface *surface = user32_surface();
        const GuiWindow *window = user32_window(dc->hwnd);

        if (surface != NULL && window != NULL) {
            const GfxColor *background =
                dc->background_mode == GUI_BK_OPAQUE ? &dc->background_color : NULL;
            GuiRegion visible;

            user32_visible(window, dc->clip, &visible);
            user32_draw_begin(&visible);
            gui_paint_text(surface, &visible, dc->origin_x + nXStart, dc->origin_y + nYStart, text,
                           length, dc->text_color, background);
            user32_draw_end();
        }
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}
