/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gdi32.h"
#include "gdi32_internal.h"
#include "gui_frame.h"
#include "gui_gdi.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "process.h"
#include "user32_internal.h"

/* Windows 95's metrics, but for the taskbar this desktop does not have (Q06METR). */
LONG WINAPI u32_GetSystemMetrics(LONG nIndex)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    LONG metric = nIndex >= 0 ? gui_metric((uint32_t) nIndex) : 0;

    gui_gateway_leave(&call);

    return metric;
}

/* The colours the frame and controls are drawn in; 0 past COLOR_INFOBK (PROVISIONAL). */
DWORD WINAPI u32_GetSysColor(LONG nIndex)
{
    GuiCall call;
    DWORD colour = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (nIndex >= 0 && (uint32_t) nIndex < GUI_SYSTEM_COLORS) {
        colour = gdi32_colorref(gui_system_color((uint32_t) nIndex));
    }

    gui_gateway_leave(&call);

    return colour;
}

/* A brush of the colour that is nobody's to delete; NULL past the table. */
DWORD WINAPI u32_GetSysColorBrush(LONG nIndex)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    DWORD brush = nIndex >= 0 ? gui_gdi_system_brush((uint32_t) nIndex) : 0;

    gui_gateway_leave(&call);

    return brush;
}

/* The window rectangle a client rectangle needs; a menu bar adds its height. */
BOOL WINAPI u32_AdjustWindowRect(RECT *lpRect, DWORD dwStyle, BOOL bMenu)
{
    GuiCall call;
    BOOL adjusted = FALSE;
    RECT rect;

    gui_gateway_enter(&call, GuiOpQuery);

    if (process_copy_in(&rect, lpRect, sizeof(rect))) {
        rect = gui_metrics_adjust(dwStyle, 0, rect);
        if (bMenu) {
            rect.top -= GUI_MENU_BAR_HEIGHT;
        }
        adjusted = process_copy_out(lpRect, &rect, sizeof(rect)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return adjusted;
}
