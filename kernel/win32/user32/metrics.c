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
#include "libk.h"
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

/* SystemParametersInfoA's actions that are answered. */
#define SPI_GETBEEP 1U
#define SPI_GETMOUSE 3U
#define SPI_GETBORDER 5U
#define SPI_GETKEYBOARDSPEED 10U
#define SPI_ICONHORIZONTALSPACING 13U
#define SPI_GETSCREENSAVEACTIVE 16U
#define SPI_GETGRIDGRANULARITY 18U
#define SPI_GETKEYBOARDDELAY 22U
#define SPI_ICONVERTICALSPACING 24U
#define SPI_GETMENUDROPALIGNMENT 27U
#define SPI_GETICONTITLELOGFONT 31U
#define SPI_GETFASTTASKSWITCH 35U
#define SPI_GETDRAGFULLWINDOWS 38U
#define SPI_GETNONCLIENTMETRICS 41U
#define SPI_GETMINIMIZEDMETRICS 43U
#define SPI_GETICONMETRICS 45U
#define SPI_GETWORKAREA 48U

#define LOGFONT_SIZE 60U
#define NONCLIENTMETRICS_SIZE 340U
#define MINIMIZEDMETRICS_SIZE 20U
#define ICONMETRICS_SIZE 76U
#define FONT_HEIGHT_8_POINT (-11)
/* What Windows 95 described its icon titles' and small captions' faces as (Q31DLGX, spi). */
#define FONT_HEIGHT_ICON (-8)
#define FONT_HEIGHT_SMALL_CAPTION (-5)
#define FONT_WEIGHT_NORMAL 400
#define FONT_WEIGHT_BOLD 700

/* A LOGFONTA of MS Sans Serif at @p at, as Windows 95 describes its interface's faces. */
static void put_font(uint8_t *at, int32_t height, int32_t weight)
{
    int32_t fields[5] = {height, 0, 0, 0, weight};
    static const char face[] = "MS Sans Serif";

    memset(at, 0, LOGFONT_SIZE);
    memcpy(at, fields, sizeof(fields));
    memcpy(at + 28, face, sizeof(face));
}

static void put_int(uint8_t *at, int32_t value)
{
    memcpy(at, &value, sizeof(value));
}

/*
 * The answer to an action, built in @p out: how many bytes, or 0 for an
 * action that is not answered. Windows 95's settings as Q31DLGX read them,
 * with no taskbar, so the work area is the screen.
 */
static uint32_t parameter(uint32_t action, uint32_t size_asked, uint8_t *out)
{
    switch (action) {
    case SPI_GETBEEP:
    case SPI_GETFASTTASKSWITCH:
    case SPI_GETBORDER:
    case SPI_GETGRIDGRANULARITY:
        put_int(out, 1);
        return 4;
    case SPI_GETSCREENSAVEACTIVE:
    case SPI_GETKEYBOARDDELAY:
    case SPI_GETMENUDROPALIGNMENT:
        put_int(out, 0);
        return 4;
    case SPI_GETKEYBOARDSPEED:
        put_int(out, 15);
        return 4;
    case SPI_ICONHORIZONTALSPACING:
    case SPI_ICONVERTICALSPACING:
        put_int(out, 75);
        return 4;
    case SPI_GETMOUSE:
        put_int(out, 2);
        put_int(out + 4, 0);
        put_int(out + 8, 1);
        return 12;
    case SPI_GETWORKAREA:
        put_int(out, 0);
        put_int(out + 4, 0);
        put_int(out + 8, GUI_SCREEN_WIDTH);
        put_int(out + 12, GUI_SCREEN_HEIGHT);
        return 16;
    case SPI_GETICONTITLELOGFONT:
        put_font(out, FONT_HEIGHT_ICON, FONT_WEIGHT_NORMAL);
        return LOGFONT_SIZE;
    case SPI_GETNONCLIENTMETRICS: {
        if (size_asked != NONCLIENTMETRICS_SIZE) {
            return 0;
        }
        int32_t sizes[6] = {NONCLIENTMETRICS_SIZE, 1, 16, 16, 18, 18};

        memcpy(out, sizes, sizeof(sizes));
        put_font(out + 24, FONT_HEIGHT_8_POINT, FONT_WEIGHT_BOLD);
        put_int(out + 84, 13);
        put_int(out + 88, 15);
        put_font(out + 92, FONT_HEIGHT_SMALL_CAPTION, FONT_WEIGHT_NORMAL);
        put_int(out + 152, 18);
        put_int(out + 156, 18);
        put_font(out + 160, FONT_HEIGHT_8_POINT, FONT_WEIGHT_NORMAL);
        put_font(out + 220, FONT_HEIGHT_8_POINT, FONT_WEIGHT_NORMAL);
        put_font(out + 280, FONT_HEIGHT_8_POINT, FONT_WEIGHT_NORMAL);
        return NONCLIENTMETRICS_SIZE;
    }
    case SPI_GETMINIMIZEDMETRICS:
        if (size_asked != MINIMIZEDMETRICS_SIZE) {
            return 0;
        }
        put_int(out, MINIMIZEDMETRICS_SIZE);
        put_int(out + 4, 154);
        put_int(out + 8, 0);
        put_int(out + 12, 0);
        /*
         * Minimized windows stay on the desktop as icons, arranged from the
         * bottom left, as under Program Manager (Q31DLGX); Explorer's
         * taskbar hides them instead (ARW_HIDE).
         */
        put_int(out + 16, 0);
        return MINIMIZEDMETRICS_SIZE;
    case SPI_GETICONMETRICS:
        if (size_asked != ICONMETRICS_SIZE) {
            return 0;
        }
        put_int(out, ICONMETRICS_SIZE);
        put_int(out + 4, 75);
        put_int(out + 8, 75);
        put_int(out + 12, 1);
        put_font(out + 16, FONT_HEIGHT_ICON, FONT_WEIGHT_NORMAL);
        return ICONMETRICS_SIZE;
    default:
        return 0;
    }
}

/*
 * Only actions that read are answered; one that would change a setting is
 * refused (PROVISIONAL). SPI_GETDRAGFULLWINDOWS, which Windows 95 without
 * its Plus! pack lacks, writes 0 and is refused all the same (Q31DLGX, spi).
 */
BOOL WINAPI u32_SystemParametersInfoA(DWORD uiAction, DWORD uiParam, void *pvParam, DWORD fWinIni)
{
    GuiCall call;
    static uint8_t answer[NONCLIENTMETRICS_SIZE];
    BOOL answered = FALSE;

    (void) fWinIni;

    gui_gateway_enter(&call, GuiOpQuery);

    if (uiAction == SPI_GETDRAGFULLWINDOWS) {
        uint32_t none = 0;

        (void) process_copy_out(pvParam, &none, sizeof(none));
        gui_gateway_leave(&call);
        return FALSE;
    }

    uint32_t size = parameter(uiAction, uiParam, answer);

    if (size != 0 && process_copy_out(pvParam, answer, size)) {
        answered = TRUE;
    }

    gui_gateway_leave(&call);

    return answered;
}
