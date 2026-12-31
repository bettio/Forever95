/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_dc.h"
#include "gui_gateway.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * A DC's state as a program changes and keeps it: the mix lines and shapes
 * are drawn with, and the states SaveDC keeps (Q36RGN savedc).
 */

/* The level keeps a copy of the DC's clip region, which a restore makes the DC's again. */
LONG WINAPI g32_SaveDC(DWORD hdc)
{
    GuiCall call;
    LONG level = 0;
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SAVEDC, NULL, 0, &recorded)) {
        return (LONG) recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t copy = 0;

    if (dc != NULL && dc->clip_region != 0) {
        copy = user32_region_new();
        if (copy == 0 || !user32_region_copy_rgn(copy, user32_region(dc->clip_region))) {
            user32_region_free(copy);
            dc = NULL;
        }
    }
    if (dc != NULL) {
        level = (LONG) gui_dc_save(&user32_desktop()->dcs, dc);

        GuiDc *kept = gui_dc_saved_state(&user32_desktop()->dcs, dc->hdc, (uint32_t) level);

        if (kept != NULL) {
            kept->clip_region = copy;
        } else {
            user32_region_free(copy);
        }
    }

    gui_gateway_leave(&call);

    return level;
}

BOOL WINAPI g32_RestoreDC(DWORD hdc, LONG nSavedDC)
{
    GuiCall call;
    BOOL restored = FALSE;
    const uint32_t level[] = {(uint32_t) nSavedDC};

    if (gdi32_metafile_record(hdc, META_RESTOREDC, level, 1, &restored)) {
        return restored;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && gui_dc_restore(&user32_desktop()->dcs, dc, nSavedDC)) {
        restored = TRUE;
    }

    gui_gateway_leave(&call);

    return restored;
}

/* The mix before, or 0 for a DC that is not the caller's or a mix out of range (PROVISIONAL). */
LONG WINAPI g32_SetROP2(DWORD hdc, LONG fnDrawMode)
{
    const uint32_t mode[] = {(uint32_t) fnDrawMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETROP2, mode, 1, &recorded)) {
        return recorded;
    }

    GuiCall call;
    LONG previous = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && fnDrawMode >= (LONG) GUI_R2_FIRST && fnDrawMode <= (LONG) GUI_R2_LAST) {
        previous = (LONG) dc->rop2;
        dc->rop2 = (uint32_t) fnDrawMode;
    }

    gui_gateway_leave(&call);

    return previous;
}

/*
 * AD_COUNTERCLOCKWISE or AD_CLOCKWISE, which Arc then draws by; the one before
 * is answered, and any other is refused with 0 (PROVISIONAL: Q100GDI).
 */
LONG WINAPI g32_SetArcDirection(DWORD hdc, LONG ArcDirection)
{
    GuiCall call;
    LONG previous = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && (ArcDirection == (LONG) GUI_AD_COUNTERCLOCKWISE ||
                       ArcDirection == (LONG) GUI_AD_CLOCKWISE)) {
        previous = (LONG) dc->arc_direction;
        dc->arc_direction = (uint32_t) ArcDirection;
    } else {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
    }

    gui_gateway_leave(&call);

    return previous;
}

/* Windows 95's own failing stubs: 0, and ERROR_CALL_NOT_IMPLEMENTED. */
BOOL WINAPI g32_ArcTo(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                      LONG nXRadial1, LONG nYRadial1, LONG nXRadial2, LONG nYRadial2)
{
    (void) hdc;
    (void) nLeftRect;
    (void) nTopRect;
    (void) nRightRect;
    (void) nBottomRect;
    (void) nXRadial1;
    (void) nYRadial1;
    (void) nXRadial2;
    (void) nYRadial2;
    thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);

    return FALSE;
}

BOOL WINAPI g32_PolyDraw(DWORD hdc, const POINT *lppt, const BYTE *lpbTypes, LONG cCount)
{
    (void) hdc;
    (void) lppt;
    (void) lpbTypes;
    (void) cCount;
    thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);

    return FALSE;
}

BOOL WINAPI g32_SetColorAdjustment(DWORD hdc, const void *lpca)
{
    (void) hdc;
    (void) lpca;
    thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);

    return FALSE;
}

/*
 * Any mode is kept and read back as given, the one before answered (Q66GDI
 * fill: get0=1, setw=1, getw=2, seta=2, set3=1, get3=3); only WINDING fills
 * by winding.
 */
LONG WINAPI g32_SetPolyFillMode(DWORD hdc, LONG iPolyFillMode)
{
    const uint32_t mode[] = {(uint32_t) iPolyFillMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETPOLYFILLMODE, mode, 1, &recorded)) {
        return recorded;
    }

    GuiCall call;
    LONG previous = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        previous = (LONG) dc->poly_fill_mode;
        dc->poly_fill_mode = (uint32_t) iPolyFillMode;
    }

    gui_gateway_leave(&call);

    return previous;
}

LONG WINAPI g32_GetPolyFillMode(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    LONG mode = dc != NULL ? (LONG) dc->poly_fill_mode : 0;

    gui_gateway_leave(&call);

    return mode;
}

LONG WINAPI g32_GetROP2(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    LONG mix = dc != NULL ? (LONG) dc->rop2 : 0;

    gui_gateway_leave(&call);

    return mix;
}

/* SetICMMode's question; the two answers are modes a DC can be in. */
#define ICM_QUERY 3

/*
 * The mode the DC is in after the call, ICM_OFF to start with, or 0 for a
 * mode there is not; turning it on clears the last error (Q113GDI icm). No
 * colour is matched: there is no profile to match by.
 */
LONG WINAPI g32_SetICMMode(DWORD hdc, LONG iEnableICM)
{
    GuiCall call;
    LONG mode = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && iEnableICM >= (LONG) GUI_ICM_OFF && iEnableICM <= ICM_QUERY) {
        if (iEnableICM != ICM_QUERY) {
            dc->icm_mode = (uint32_t) iEnableICM;
        }
        if (iEnableICM == (LONG) GUI_ICM_ON) {
            thread_set_last_error(ERROR_SUCCESS);
        }
        mode = (LONG) dc->icm_mode;
    }

    gui_gateway_leave(&call);

    return mode;
}
