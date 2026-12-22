/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

#define DEFAULT_CHARSET 1
#define SP_ERROR (-1)
#define MM_ANISOTROPIC 8

static void put_s32(uint8_t *out, uint32_t offset, int32_t value)
{
    for (uint32_t index = 0; index < 4; index++) {
        out[offset + index] = (uint8_t) ((uint32_t) value >> (8U * index));
    }
}

/*
 * A font from the fourteen arguments, laid out as the LOGFONTA
 * CreateFontIndirectA takes, which GetObjectA gives back; a face that cannot
 * be read is no face.
 */
DWORD WINAPI g32_CreateFontA(LONG nHeight, LONG nWidth, LONG nEscapement, LONG nOrientation,
                             LONG fnWeight, DWORD fdwItalic, DWORD fdwUnderline, DWORD fdwStrikeOut,
                             DWORD fdwCharSet, DWORD fdwOutputPrecision, DWORD fdwClipPrecision,
                             DWORD fdwQuality, DWORD fdwPitchAndFamily, const char *lpszFace)
{
    GuiCall call;
    uint8_t logfont[GUI_LOGFONT_SIZE];
    char face[GUI_LOGFONT_FACE_SIZE];
    DWORD made;

    gui_gateway_enter(&call, GuiOpGdiObject);

    memset(logfont, 0, sizeof(logfont));
    memset(face, 0, sizeof(face));
    if (lpszFace != NULL && process_user_string(face, sizeof(face), lpszFace) != UserAccessOk) {
        memset(face, 0, sizeof(face));
    }
    put_s32(logfont, 0, nHeight);
    put_s32(logfont, 4, nWidth);
    put_s32(logfont, 8, nEscapement);
    put_s32(logfont, 12, nOrientation);
    put_s32(logfont, 16, fnWeight);
    logfont[20] = (uint8_t) fdwItalic;
    logfont[21] = (uint8_t) fdwUnderline;
    logfont[22] = (uint8_t) fdwStrikeOut;
    logfont[23] = (uint8_t) fdwCharSet;
    logfont[24] = (uint8_t) fdwOutputPrecision;
    logfont[25] = (uint8_t) fdwClipPrecision;
    logfont[26] = (uint8_t) fdwQuality;
    logfont[27] = (uint8_t) fdwPitchAndFamily;
    memcpy(logfont + 28, face, sizeof(face) - 1U);
    made = gui_gdi_create_font(&user32_desktop()->gdi, call.context.pid, logfont);

    gui_gateway_leave(&call);

    return made;
}

/* The character set of the face the DC's font maps to. A DC that is not the caller's has none. */
LONG WINAPI g32_GetTextCharset(DWORD hdc)
{
    GuiCall call;
    LONG charset = DEFAULT_CHARSET;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GfxFace face;

        gdi32_dc_face(dc, &face, NULL);
        charset = face.font->charset;
    }

    gui_gateway_leave(&call);

    return charset;
}

/*
 * Every DC draws in MM_TEXT, its two origins aside (state.c). Another mode
 * can be named, which answers the one in force, but nothing is drawn by it,
 * and the extents of MM_TEXT are one by one whatever is asked (PROVISIONAL).
 */
LONG WINAPI g32_SetMapMode(DWORD hdc, LONG fnMapMode)
{
    GuiCall call;
    const uint32_t mode[] = {(uint32_t) fnMapMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETMAPMODE, mode, 1, &recorded)) {
        return recorded;
    }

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
    const uint32_t extent[] = {(uint32_t) nYExtent, (uint32_t) nXExtent};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETWINDOWEXT, extent, 2, &recorded)) {
        return recorded;
    }

    return set_extent(hdc, lpSize);
}

BOOL WINAPI g32_SetViewportExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    const uint32_t extent[] = {(uint32_t) nYExtent, (uint32_t) nXExtent};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETVIEWPORTEXT, extent, 2, &recorded)) {
        return recorded;
    }

    return set_extent(hdc, lpSize);
}

/* Escape's query of the others. */
#define QUERYESCSUPPORT 8

/*
 * The screen's driver here takes no escape: QUERYESCSUPPORT answers 0 for
 * every one asked about, and any other answers 0, as one not supported does
 * (PROVISIONAL: Q100PRN). A DC that is not the caller's answers 0 too.
 */
LONG WINAPI g32_Escape(DWORD hdc, LONG nEscape, LONG cbInput, const void *lpvInData,
                       void *lpvOutData)
{
    GuiCall call;

    (void) nEscape;
    (void) cbInput;
    (void) lpvInData;
    (void) lpvOutData;

    gui_gateway_enter(&call, GuiOpQuery);
    (void) gdi32_own_dc(&call, hdc);
    gui_gateway_leave(&call);

    return 0;
}

/*
 * The display's driver makes a DC of the whole screen, as GetDC(NULL)'s,
 * which DeleteDC frees (MFCO30 asks for one when Paint copies). There is no
 * printer (PROVISIONAL, until there is one): no DC can be made for one, so
 * there is none to delete, and every document call fails, as a printer that
 * stopped would make it.
 */
DWORD WINAPI g32_CreateDCA(const char *lpszDriver, const char *lpszDevice, const char *lpszOutput,
                           const void *lpInitData)
{
    GuiCall call;
    char driver[32];
    DWORD made = 0;

    (void) lpszDevice;
    (void) lpszOutput;
    (void) lpInitData;

    if (lpszDriver == NULL ||
        process_user_string(driver, sizeof(driver), lpszDriver) != UserAccessOk ||
        libk_strcasecmp(driver, "DISPLAY") != 0) {
        return 0;
    }

    gui_gateway_enter(&call, GuiOpGetDC);

    made = user32_screen_dc(&call);

    GuiDc *dc = made != 0 ? gui_dc_find(&user32_desktop()->dcs, made) : NULL;

    if (dc != NULL) {
        dc->created = true;
    }

    gui_gateway_leave(&call);

    return made;
}

/*
 * A memory DC goes, and a metafile DC with its records; a printer DC never
 * existed, and a window's is ReleaseDC's.
 */
BOOL WINAPI g32_DeleteDC(DWORD hdc)
{
    GuiCall call;
    BOOL dropped;

    if (gdi32_metafile_delete_dc(hdc, &dropped)) {
        return dropped;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    BOOL deleted = gdi32_delete_memory_dc(&call, hdc);

    gui_gateway_leave(&call);

    return deleted;
}

/*
 * New settings for a printer's DC, which is what programs call this for,
 * and there is no printer. A DC of the display answers TRUE whatever it is
 * given and stays as it was, and a memory DC FALSE (Q113GDI reset; an
 * information context's is PROVISIONAL). Windows 95's answer is not the
 * DC's handle either.
 */
DWORD WINAPI g32_ResetDCA(DWORD hdc, const void *lpInitData)
{
    GuiCall call;

    (void) lpInitData;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    DWORD reset = dc != NULL && !dc->memory ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return reset;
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
