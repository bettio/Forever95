/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GDI32_H_
#define _GDI32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "gdi32_registry.h"
#include "user32_abi.h"

/* GetTextExtentPointA's answer. */
typedef struct
{
    LONG cx;
    LONG cy;
} SIZE;

/* GetTextMetricsA's answer, laid out as the SDK has it. */
typedef struct
{
    LONG tmHeight;
    LONG tmAscent;
    LONG tmDescent;
    LONG tmInternalLeading;
    LONG tmExternalLeading;
    LONG tmAveCharWidth;
    LONG tmMaxCharWidth;
    LONG tmWeight;
    LONG tmOverhang;
    LONG tmDigitizedAspectX;
    LONG tmDigitizedAspectY;
    uint8_t tmFirstChar;
    uint8_t tmLastChar;
    uint8_t tmDefaultChar;
    uint8_t tmBreakChar;
    uint8_t tmItalic;
    uint8_t tmUnderlined;
    uint8_t tmStruckOut;
    uint8_t tmPitchAndFamily;
    uint8_t tmCharSet;
} TEXTMETRICA;

_Static_assert(sizeof(TEXTMETRICA) == 56, "TEXTMETRICA is 53 bytes padded to 56");

#define FW_NORMAL 400
#define FF_MODERN 0x30U
#define ANSI_CHARSET 0U

/* GetDeviceCaps's indexes that have an answer, and its one technology. */
#define TECHNOLOGY 2
#define HORZRES 8
#define VERTRES 10
#define BITSPIXEL 12
#define PLANES 14
#define NUMCOLORS 24
#define LOGPIXELSX 88
#define LOGPIXELSY 90
#define DT_RASDISPLAY 1

/* The screen: 32 bits a pixel is the one depth a surface has, and 96 dpi (Q06METR). */
#define SCREEN_BITS_PER_PIXEL 32
#define SCREEN_DPI 96

/*
 * The GDI32 exports that have a body, which the syscall table is built from;
 * one with none is refused at the gate like an unknown ID (user32.h).
 */
#define GDI32_BODIES(X)                                                                            \
    X(TextOutA)                                                                                    \
    X(MoveToEx)                                                                                    \
    X(LineTo)                                                                                      \
    X(Rectangle)                                                                                   \
    X(Ellipse)                                                                                     \
    X(CreatePen)                                                                                   \
    X(CreateSolidBrush)                                                                            \
    X(SelectObject)                                                                                \
    X(DeleteObject)                                                                                \
    X(GetStockObject)                                                                              \
    X(SetTextColor)                                                                                \
    X(SetBkMode)                                                                                   \
    X(GetPixel)                                                                                    \
    X(GetTextColor)                                                                                \
    X(GetBkColor)                                                                                  \
    X(SetBkColor)                                                                                  \
    X(GetBkMode)                                                                                   \
    X(GetTextAlign)                                                                                \
    X(GetMapMode)                                                                                  \
    X(GetDeviceCaps)                                                                               \
    X(GetTextMetricsA)                                                                             \
    X(GetTextExtentPointA)                                                                         \
    X(CreateDCA)                                                                                   \
    X(GetTextCharset)                                                                              \
    X(DeleteDC)                                                                                    \
    X(AbortDoc)                                                                                    \
    X(StartPage)                                                                                   \
    X(StartDocA)                                                                                   \
    X(EndPage)                                                                                     \
    X(SetAbortProc)                                                                                \
    X(CreateFontA)                                                                                 \
    X(LPtoDP)                                                                                      \
    X(SetWindowExtEx)                                                                              \
    X(SetMapMode)                                                                                  \
    X(EndDoc)                                                                                      \
    X(SetViewportExtEx)                                                                            \
    X(GetObjectA)

BOOL WINAPI g32_TextOutA(DWORD hdc, LONG nXStart, LONG nYStart, const char *lpString,
                         LONG cchString);
BOOL WINAPI g32_MoveToEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint);
BOOL WINAPI g32_LineTo(DWORD hdc, LONG nXEnd, LONG nYEnd);
BOOL WINAPI g32_Rectangle(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                          LONG nBottomRect);
BOOL WINAPI g32_Ellipse(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                        LONG nBottomRect);
DWORD WINAPI g32_CreatePen(LONG fnPenStyle, LONG nWidth, DWORD crColor);
DWORD WINAPI g32_CreateSolidBrush(DWORD crColor);
DWORD WINAPI g32_SelectObject(DWORD hdc, DWORD hgdiobj);
DWORD WINAPI g32_DeleteObject(DWORD hObject);
DWORD WINAPI g32_GetStockObject(LONG fnObject);
DWORD WINAPI g32_SetTextColor(DWORD hdc, DWORD crColor);
DWORD WINAPI g32_SetBkMode(DWORD hdc, LONG iBkMode);
DWORD WINAPI g32_GetPixel(DWORD hdc, LONG nXPos, LONG nYPos);
DWORD WINAPI g32_GetTextColor(DWORD hdc);
DWORD WINAPI g32_GetBkColor(DWORD hdc);
DWORD WINAPI g32_SetBkColor(DWORD hdc, DWORD crColor);
DWORD WINAPI g32_GetBkMode(DWORD hdc);
DWORD WINAPI g32_GetTextAlign(DWORD hdc);
LONG WINAPI g32_GetMapMode(DWORD hdc);
LONG WINAPI g32_GetDeviceCaps(DWORD hdc, LONG nIndex);
BOOL WINAPI g32_GetTextMetricsA(DWORD hdc, TEXTMETRICA *lptm);
BOOL WINAPI g32_GetTextExtentPointA(DWORD hdc, const char *lpString, LONG cbString, SIZE *lpSize);
DWORD WINAPI g32_CreateFontA(LONG nHeight, LONG nWidth, LONG nEscapement, LONG nOrientation,
                             LONG fnWeight, DWORD fdwItalic, DWORD fdwUnderline, DWORD fdwStrikeOut,
                             DWORD fdwCharSet, DWORD fdwOutputPrecision, DWORD fdwClipPrecision,
                             DWORD fdwQuality, DWORD fdwPitchAndFamily, const char *lpszFace);
LONG WINAPI g32_GetTextCharset(DWORD hdc);
LONG WINAPI g32_SetMapMode(DWORD hdc, LONG fnMapMode);
BOOL WINAPI g32_SetWindowExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize);
BOOL WINAPI g32_SetViewportExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize);
BOOL WINAPI g32_LPtoDP(DWORD hdc, POINT *lpPoints, LONG nCount);
DWORD WINAPI g32_CreateDCA(const char *lpszDriver, const char *lpszDevice, const char *lpszOutput,
                           const void *lpInitData);
BOOL WINAPI g32_DeleteDC(DWORD hdc);
LONG WINAPI g32_StartDocA(DWORD hdc, const void *lpdi);
LONG WINAPI g32_EndDoc(DWORD hdc);
LONG WINAPI g32_StartPage(DWORD hdc);
LONG WINAPI g32_EndPage(DWORD hdc);
LONG WINAPI g32_AbortDoc(DWORD hdc);
LONG WINAPI g32_SetAbortProc(DWORD hdc, DWORD lpAbortProc);
LONG WINAPI g32_GetObjectA(DWORD hgdiobj, LONG cbBuffer, void *lpvObject);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_H_ */
