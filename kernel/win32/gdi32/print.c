/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "process.h"

#define SYSTEM_FONT 13
#define DEFAULT_CHARSET 1
#define SP_ERROR (-1)
#define MM_ANISOTROPIC 8

/*
 * Text is drawn in one face whatever font is asked for, so a font a program
 * makes is the system font, which selecting works for and deleting leaves
 * alone (PROVISIONAL).
 */
DWORD WINAPI g32_CreateFontA(LONG nHeight, LONG nWidth, LONG nEscapement, LONG nOrientation,
                             LONG fnWeight, DWORD fdwItalic, DWORD fdwUnderline, DWORD fdwStrikeOut,
                             DWORD fdwCharSet, DWORD fdwOutputPrecision, DWORD fdwClipPrecision,
                             DWORD fdwQuality, DWORD fdwPitchAndFamily, const char *lpszFace)
{
    (void) nHeight;
    (void) nWidth;
    (void) nEscapement;
    (void) nOrientation;
    (void) fnWeight;
    (void) fdwItalic;
    (void) fdwUnderline;
    (void) fdwStrikeOut;
    (void) fdwCharSet;
    (void) fdwOutputPrecision;
    (void) fdwClipPrecision;
    (void) fdwQuality;
    (void) fdwPitchAndFamily;
    (void) lpszFace;

    return g32_GetStockObject(SYSTEM_FONT);
}

/* The one face is ANSI's. A DC that is not the caller's has none. */
LONG WINAPI g32_GetTextCharset(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    LONG charset = gdi32_own_dc(&call, hdc) != NULL ? (LONG) ANSI_CHARSET : DEFAULT_CHARSET;

    gui_gateway_leave(&call);

    return charset;
}

/*
 * Every DC draws in MM_TEXT. Another mode can be named, which answers the
 * one in force, but nothing is drawn by it, and the extents of MM_TEXT are
 * one by one whatever is asked (PROVISIONAL).
 */
LONG WINAPI g32_SetMapMode(DWORD hdc, LONG fnMapMode)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    LONG previous =
        gdi32_own_dc(&call, hdc) != NULL && fnMapMode >= MM_TEXT && fnMapMode <= MM_ANISOTROPIC
            ? MM_TEXT
            : 0;

    gui_gateway_leave(&call);

    return previous;
}

static BOOL set_extent(DWORD hdc, SIZE *lpSize)
{
    GuiCall call;
    SIZE extent = {1, 1};
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        answered =
            lpSize == NULL || process_copy_out(lpSize, &extent, sizeof(extent)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

BOOL WINAPI g32_SetWindowExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    (void) nXExtent;
    (void) nYExtent;

    return set_extent(hdc, lpSize);
}

BOOL WINAPI g32_SetViewportExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    (void) nXExtent;
    (void) nYExtent;

    return set_extent(hdc, lpSize);
}

/* MM_TEXT with both origins at 0: a logical point is the device point. */
BOOL WINAPI g32_LPtoDP(DWORD hdc, POINT *lpPoints, LONG nCount)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    BOOL converted = gdi32_own_dc(&call, hdc) != NULL && nCount >= 0 &&
                             process_user_writable(lpPoints, (uint32_t) nCount * sizeof(POINT))
                         ? TRUE
                         : FALSE;

    gui_gateway_leave(&call);

    return converted;
}

/*
 * There is no printer (PROVISIONAL, until there is one): no DC can be made
 * for one, so there is none to delete, and every document call fails, as a
 * printer that stopped would make it.
 */
DWORD WINAPI g32_CreateDCA(const char *lpszDriver, const char *lpszDevice, const char *lpszOutput,
                           const void *lpInitData)
{
    (void) lpszDriver;
    (void) lpszDevice;
    (void) lpszOutput;
    (void) lpInitData;

    return 0;
}

/* A memory DC goes; a printer DC never existed, and a window's is ReleaseDC's. */
BOOL WINAPI g32_DeleteDC(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    BOOL deleted = gdi32_delete_memory_dc(&call, hdc);

    gui_gateway_leave(&call);

    return deleted;
}

LONG WINAPI g32_StartDocA(DWORD hdc, const void *lpdi)
{
    (void) hdc;
    (void) lpdi;

    return SP_ERROR;
}

LONG WINAPI g32_EndDoc(DWORD hdc)
{
    (void) hdc;

    return SP_ERROR;
}

LONG WINAPI g32_StartPage(DWORD hdc)
{
    (void) hdc;

    return SP_ERROR;
}

LONG WINAPI g32_EndPage(DWORD hdc)
{
    (void) hdc;

    return SP_ERROR;
}

LONG WINAPI g32_AbortDoc(DWORD hdc)
{
    (void) hdc;

    return SP_ERROR;
}

LONG WINAPI g32_SetAbortProc(DWORD hdc, DWORD lpAbortProc)
{
    (void) hdc;
    (void) lpAbortProc;

    return SP_ERROR;
}
