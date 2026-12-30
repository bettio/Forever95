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

/* SetTextAlign's flags, and the bits of them a DC keeps. */
#define TA_UPDATECP 1U
#define TA_RIGHT 2U
#define TA_CENTER 6U
#define TA_BOTTOM 8U
#define TA_BASELINE 24U
#define TEXT_ALIGN_BITS 0x1FU

/* ExtTextOutA's options. */
#define ETO_OPAQUE 2U
#define ETO_CLIPPED 4U

/* GetDeviceCaps's indexes that have an answer, and its one technology. */
#define DRIVERVERSION 0
#define TECHNOLOGY 2
#define HORZSIZE 4
#define VERTSIZE 6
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

/* More of GetDeviceCaps' indexes (Q34BMP caps), and the screen's raster capabilities. */
#define RASTERCAPS 38
#define SIZEPALETTE 104
#define NUMRESERVED 106
#define COLORRES 108
#define SCREEN_RASTER_CAPS 0xFFFFEEB9U
#define RC_PALETTE 0x0100U

/* A screen of 256 colours: its palette, the system's part of it, and an entry's bits (Q122PAL). */
#define PALETTE_COLOURS 256
#define PALETTE_RESERVED 20
#define PALETTE_COLOUR_BITS 18

/* GetObjectA's BITMAP, as the SDK has it. */
typedef struct
{
    LONG bmType;
    LONG bmWidth;
    LONG bmHeight;
    LONG bmWidthBytes;
    WORD bmPlanes;
    WORD bmBitsPixel;
    DWORD bmBits;
} BITMAP;

_Static_assert(sizeof(BITMAP) == 24, "BITMAP is 24 bytes");

/* The header every DIB starts with. */
typedef struct
{
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

_Static_assert(sizeof(BITMAPINFOHEADER) == 40, "BITMAPINFOHEADER is 40 bytes");

typedef struct
{
    DWORD bcSize;
    WORD bcWidth;
    WORD bcHeight;
    WORD bcPlanes;
    WORD bcBitCount;
} BITMAPCOREHEADER;

_Static_assert(sizeof(BITMAPCOREHEADER) == 12, "BITMAPCOREHEADER is 12 bytes");

#define BI_RGB 0U
#define BI_RLE8 1U
#define BI_RLE4 2U
#define BI_BITFIELDS 3U
#define DIB_RGB_COLORS 0U
#define DIB_PAL_COLORS 1U

/* GetObjectType's and GetCurrentObject's kinds. */
#define OBJ_PEN 1U
#define OBJ_BRUSH 2U
#define OBJ_DC 3U
#define OBJ_PAL 5U
#define OBJ_FONT 6U
#define OBJ_BITMAP 7U
#define OBJ_MEMDC 10U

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
    X(GetObjectA)                                                                                  \
    X(CreateCompatibleDC)                                                                          \
    X(CreateCompatibleBitmap)                                                                      \
    X(CreateBitmap)                                                                                \
    X(CreateBitmapIndirect)                                                                        \
    X(CreateDIBSection)                                                                            \
    X(GetBitmapBits)                                                                               \
    X(SetBitmapBits)                                                                               \
    X(GetDIBits)                                                                                   \
    X(SetDIBits)                                                                                   \
    X(SetDIBitsToDevice)                                                                           \
    X(StretchDIBits)                                                                               \
    X(GetDIBColorTable)                                                                            \
    X(SetDIBColorTable)                                                                            \
    X(GdiFlush)                                                                                    \
    X(BitBlt)                                                                                      \
    X(StretchBlt)                                                                                  \
    X(PatBlt)                                                                                      \
    X(SetStretchBltMode)                                                                           \
    X(GetStretchBltMode)                                                                           \
    X(SetPixel)                                                                                    \
    X(CreatePatternBrush)                                                                          \
    X(CreateHatchBrush)                                                                            \
    X(SetBrushOrgEx)                                                                               \
    X(GetBrushOrgEx)                                                                               \
    X(UnrealizeObject)                                                                             \
    X(GetObjectType)                                                                               \
    X(GetCurrentObject)                                                                            \
    X(CreateHalftonePalette)                                                                       \
    X(SelectPalette)                                                                               \
    X(RealizePalette)                                                                              \
    X(GetPaletteEntries)                                                                           \
    X(GetSystemPaletteEntries)                                                                     \
    X(GetNearestColor)                                                                             \
    X(CreateFontIndirectA)                                                                         \
    X(GetTextExtentPoint32A)                                                                       \
    X(GetCharWidthA)                                                                               \
    X(GetTextFaceA)                                                                                \
    X(ExtTextOutA)                                                                                 \
    X(SetTextAlign)                                                                                \
    X(GetCurrentPositionEx)                                                                        \
    X(EnumFontFamiliesA)                                                                           \
    X(CreateRectRgn)                                                                               \
    X(CreateRectRgnIndirect)                                                                       \
    X(CreateEllipticRgn)                                                                           \
    X(CombineRgn)                                                                                  \
    X(GetRgnBox)                                                                                   \
    X(GetRegionData)                                                                               \
    X(PtInRegion)                                                                                  \
    X(RectInRegion)                                                                                \
    X(EqualRgn)                                                                                    \
    X(OffsetRgn)                                                                                   \
    X(SetRectRgn)                                                                                  \
    X(SaveDC)                                                                                      \
    X(RestoreDC)                                                                                   \
    X(SetROP2)                                                                                     \
    X(GetROP2)                                                                                     \
    X(SetWindowOrgEx)                                                                              \
    X(GetWindowOrgEx)                                                                              \
    X(OffsetWindowOrgEx)                                                                           \
    X(SetViewportOrgEx)                                                                            \
    X(DPtoLP)                                                                                      \
    X(SelectClipRgn)                                                                               \
    X(GetClipRgn)                                                                                  \
    X(GetClipBox)                                                                                  \
    X(IntersectClipRect)                                                                           \
    X(ExcludeClipRect)                                                                             \
    X(OffsetClipRgn)                                                                               \
    X(PtVisible)                                                                                   \
    X(RectVisible)                                                                                 \
    X(CreateICA)                                                                                   \
    X(GetDCOrgEx)                                                                                  \
    X(LineDDA)                                                                                     \
    X(Polygon)                                                                                     \
    X(Arc)                                                                                         \
    X(SetObjectOwner)                                                                              \
    X(CreatePalette)                                                                               \
    X(SetPaletteEntries)                                                                           \
    X(ResizePalette)                                                                               \
    X(GetNearestPaletteIndex)                                                                      \
    X(CreateDIBitmap)                                                                              \
    X(Polyline)                                                                                    \
    X(PolylineTo)                                                                                  \
    X(SetPolyFillMode)                                                                             \
    X(GetPolyFillMode)                                                                             \
    X(CreatePolygonRgn)                                                                            \
    X(FillRgn)                                                                                     \
    X(ExtSelectClipRgn)                                                                            \
    X(RoundRect)                                                                                   \
    X(PolyBezier)                                                                                  \
    X(PolyBezierTo)                                                                                \
    X(ExtFloodFill)                                                                                \
    X(ExtCreatePen)                                                                                \
    X(SetArcDirection)                                                                             \
    X(ArcTo)                                                                                       \
    X(PolyDraw)                                                                                    \
    X(SetColorAdjustment)                                                                          \
    X(SelectClipPath)                                                                              \
    X(GetViewportOrgEx)                                                                            \
    X(OffsetViewportOrgEx)                                                                         \
    X(GetViewportExtEx)                                                                            \
    X(GetWindowExtEx)                                                                              \
    X(ScaleViewportExtEx)                                                                          \
    X(ScaleWindowExtEx)                                                                            \
    X(SetTextCharacterExtra)                                                                       \
    X(SetTextJustification)                                                                        \
    X(SetMapperFlags)                                                                              \
    X(Escape)                                                                                      \
    X(EnumFontFamiliesExA)                                                                         \
    X(CreateMetaFileA)                                                                             \
    X(CloseMetaFile)                                                                               \
    X(CopyMetaFileA)                                                                               \
    X(DeleteMetaFile)                                                                              \
    X(EnumMetaFile)                                                                                \
    X(PlayMetaFile)                                                                                \
    X(PlayMetaFileRecord)                                                                          \
    X(UpdateColors)                                                                                \
    X(InvertRgn)                                                                                   \
    X(SetMetaFileBitsEx)                                                                           \
    X(GetMetaFileBitsEx)                                                                           \
    X(GetCharABCWidthsA)                                                                           \
    X(TranslateCharsetInfo)                                                                        \
    X(GetOutlineTextMetricsA)                                                                      \
    X(EnumFontsA)                                                                                  \
    X(GetMetaFileA)                                                                                \
    X(SetSystemPaletteUse)                                                                         \
    X(GetSystemPaletteUse)                                                                         \
    X(CreateBrushIndirect)                                                                         \
    X(CreateDIBPatternBrushPt)                                                                     \
    X(CreatePolyPolygonRgn)                                                                        \
    X(SetICMMode)                                                                                  \
    X(ResetDCA)                                                                                    \
    X(CloseEnhMetaFile)                                                                            \
    X(CreateEnhMetaFileA)                                                                          \
    X(DeleteEnhMetaFile)                                                                           \
    X(GetEnhMetaFileA)                                                                             \
    X(GetEnhMetaFileHeader)                                                                        \
    X(GetEnhMetaFilePaletteEntries)                                                                \
    X(GetEnhMetaFileW)                                                                             \
    X(PlayEnhMetaFile)                                                                             \
    X(SetWinMetaFileBits)                                                                          \
    X(AnimatePalette)                                                                              \
    X(CreateDiscardableBitmap)                                                                     \
    X(CreateDIBPatternBrush)                                                                       \
    X(CreateEllipticRgnIndirect)                                                                   \
    X(CreatePenIndirect)                                                                           \
    X(CreateRoundRectRgn)                                                                          \
    X(DeviceCapabilitiesExA)                                                                       \
    X(GetTextFaceW)                                                                                \
    X(GetTextMetricsW)                                                                             \
    X(Pie)                                                                                         \
    X(GetBitmapDimensionEx)                                                                        \
    X(SetBitmapDimensionEx)                                                                        \
    X(CopyEnhMetaFileA)                                                                            \
    X(GetEnhMetaFileBits)                                                                          \
    X(GetWinMetaFileBits)                                                                          \
    X(SetEnhMetaFileBits)                                                                          \
    X(PolyPolygon)                                                                                 \
    X(SetPixelV)                                                                                   \
    X(ExtCreateRegion)                                                                             \
    X(BeginPath)                                                                                   \
    X(EndPath)                                                                                     \
    X(PathToRegion)                                                                                \
    X(WidenPath)

BOOL WINAPI g32_TextOutA(DWORD hdc, LONG nXStart, LONG nYStart, const char *lpString,
                         LONG cchString);
BOOL WINAPI g32_BeginPath(DWORD hdc);
BOOL WINAPI g32_EndPath(DWORD hdc);
DWORD WINAPI g32_PathToRegion(DWORD hdc);
BOOL WINAPI g32_WidenPath(DWORD hdc);
BOOL WINAPI g32_MoveToEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint);
BOOL WINAPI g32_LineTo(DWORD hdc, LONG nXEnd, LONG nYEnd);

BOOL WINAPI g32_LineDDA(LONG nXStart, LONG nYStart, LONG nXEnd, LONG nYEnd, DWORD lpLineFunc,
                        LONG lpData);
BOOL WINAPI g32_Polygon(DWORD hdc, const POINT *lpPoints, LONG nCount);
BOOL WINAPI g32_PolyPolygon(DWORD hdc, const POINT *lpPoints, const LONG *lpPolyCounts,
                            LONG nCount);
BOOL WINAPI g32_Arc(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                    LONG nXStartArc, LONG nYStartArc, LONG nXEndArc, LONG nYEndArc);
BOOL WINAPI g32_Pie(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                    LONG nXRadial1, LONG nYRadial1, LONG nXRadial2, LONG nYRadial2);
BOOL WINAPI g32_GetBitmapDimensionEx(DWORD hBitmap, SIZE *lpDimension);
BOOL WINAPI g32_SetBitmapDimensionEx(DWORD hBitmap, LONG nWidth, LONG nHeight, SIZE *lpSize);
BOOL WINAPI g32_SetObjectOwner(DWORD hObject, DWORD hOwner);

DWORD WINAPI g32_CreateICA(const char *lpszDriver, const char *lpszDevice, const char *lpszOutput,
                           const void *lpdvmInit);

BOOL WINAPI g32_GetDCOrgEx(DWORD hdc, POINT *lpPoint);
BOOL WINAPI g32_Rectangle(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                          LONG nBottomRect);
BOOL WINAPI g32_Ellipse(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                        LONG nBottomRect);
DWORD WINAPI g32_CreatePen(LONG fnPenStyle, LONG nWidth, DWORD crColor);
DWORD WINAPI g32_CreatePenIndirect(const void *lplgpn);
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
DWORD WINAPI g32_ResetDCA(DWORD hdc, const void *lpInitData);
LONG WINAPI g32_StartDocA(DWORD hdc, const void *lpdi);
LONG WINAPI g32_EndDoc(DWORD hdc);
LONG WINAPI g32_StartPage(DWORD hdc);
LONG WINAPI g32_EndPage(DWORD hdc);
LONG WINAPI g32_AbortDoc(DWORD hdc);
LONG WINAPI g32_SetAbortProc(DWORD hdc, DWORD lpAbortProc);
LONG WINAPI g32_GetObjectA(DWORD hgdiobj, LONG cbBuffer, void *lpvObject);
DWORD WINAPI g32_CreateCompatibleDC(DWORD hdc);
DWORD WINAPI g32_CreateCompatibleBitmap(DWORD hdc, LONG nWidth, LONG nHeight);
DWORD WINAPI g32_CreateDiscardableBitmap(DWORD hdc, LONG nWidth, LONG nHeight);
DWORD WINAPI g32_CreateBitmap(LONG nWidth, LONG nHeight, DWORD cPlanes, DWORD cBitsPerPel,
                              const void *lpvBits);
DWORD WINAPI g32_CreateBitmapIndirect(const BITMAP *lpbm);
DWORD WINAPI g32_CreateDIBSection(DWORD hdc, const void *pbmi, DWORD iUsage, DWORD *ppvBits,
                                  DWORD hSection, DWORD dwOffset);
LONG WINAPI g32_GetBitmapBits(DWORD hbmp, LONG cbBuffer, void *lpvBits);
LONG WINAPI g32_SetBitmapBits(DWORD hbmp, DWORD cBytes, const void *lpBits);
LONG WINAPI g32_GetDIBits(DWORD hdc, DWORD hbmp, DWORD uStartScan, DWORD cScanLines, void *lpvBits,
                          void *lpbi, DWORD uUsage);
LONG WINAPI g32_SetDIBits(DWORD hdc, DWORD hbmp, DWORD uStartScan, DWORD cScanLines,
                          const void *lpvBits, const void *lpbmi, DWORD fuColorUse);
DWORD WINAPI g32_CreateDIBitmap(DWORD hdc, const void *lpbmih, DWORD fdwInit, const void *lpbInit,
                                const void *lpbmi, DWORD fuUsage);
BOOL WINAPI g32_Polyline(DWORD hdc, const POINT *lpPoints, LONG nCount);
BOOL WINAPI g32_PolylineTo(DWORD hdc, const POINT *lpPoints, LONG nCount);
LONG WINAPI g32_SetPolyFillMode(DWORD hdc, LONG iPolyFillMode);
LONG WINAPI g32_GetPolyFillMode(DWORD hdc);
DWORD WINAPI g32_CreatePolygonRgn(const POINT *lppt, LONG cPoints, LONG fnPolyFillMode);
DWORD WINAPI g32_CreatePolyPolygonRgn(const POINT *lppt, const LONG *lpPolyCounts, LONG nCount,
                                      LONG fnPolyFillMode);
BOOL WINAPI g32_FillRgn(DWORD hdc, DWORD hrgn, DWORD hbr);
LONG WINAPI g32_ExtSelectClipRgn(DWORD hdc, DWORD hrgn, LONG fnMode);
BOOL WINAPI g32_RoundRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                          LONG nBottomRect, LONG nWidth, LONG nHeight);
BOOL WINAPI g32_PolyBezier(DWORD hdc, const POINT *lppt, LONG cPoints);
BOOL WINAPI g32_PolyBezierTo(DWORD hdc, const POINT *lppt, LONG cCount);
BOOL WINAPI g32_ExtFloodFill(DWORD hdc, LONG nXStart, LONG nYStart, DWORD crColor,
                             DWORD fuFillType);
DWORD WINAPI g32_ExtCreatePen(DWORD dwPenStyle, DWORD dwWidth, const void *lplb, DWORD dwStyleCount,
                              const DWORD *lpStyle);
LONG WINAPI g32_SetArcDirection(DWORD hdc, LONG ArcDirection);
BOOL WINAPI g32_ArcTo(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                      LONG nXRadial1, LONG nYRadial1, LONG nXRadial2, LONG nYRadial2);
BOOL WINAPI g32_PolyDraw(DWORD hdc, const POINT *lppt, const BYTE *lpbTypes, LONG cCount);
BOOL WINAPI g32_SetColorAdjustment(DWORD hdc, const void *lpca);
BOOL WINAPI g32_SelectClipPath(DWORD hdc, LONG iMode);
BOOL WINAPI g32_GetViewportOrgEx(DWORD hdc, POINT *lpPoint);
BOOL WINAPI g32_OffsetViewportOrgEx(DWORD hdc, LONG nXOffset, LONG nYOffset, POINT *lpPoint);
BOOL WINAPI g32_GetViewportExtEx(DWORD hdc, SIZE *lpSize);
BOOL WINAPI g32_GetWindowExtEx(DWORD hdc, SIZE *lpSize);
BOOL WINAPI g32_ScaleViewportExtEx(DWORD hdc, LONG Xnum, LONG Xdenom, LONG Ynum, LONG Ydenom,
                                   SIZE *lpSize);
BOOL WINAPI g32_ScaleWindowExtEx(DWORD hdc, LONG Xnum, LONG Xdenom, LONG Ynum, LONG Ydenom,
                                 SIZE *lpSize);
LONG WINAPI g32_SetTextCharacterExtra(DWORD hdc, LONG nCharExtra);
BOOL WINAPI g32_SetTextJustification(DWORD hdc, LONG nBreakExtra, LONG nBreakCount);
DWORD WINAPI g32_SetMapperFlags(DWORD hdc, DWORD dwFlag);
LONG WINAPI g32_Escape(DWORD hdc, LONG nEscape, LONG cbInput, const void *lpvInData,
                       void *lpvOutData);
LONG WINAPI g32_EnumFontFamiliesExA(DWORD hdc, const void *lpLogfont, DWORD lpEnumFontFamExProc,
                                    LONG lParam, DWORD dwFlags);
DWORD WINAPI g32_CreateMetaFileA(const char *lpszFile);
DWORD WINAPI g32_CloseMetaFile(DWORD hdc);
DWORD WINAPI g32_CopyMetaFileA(DWORD hmfSrc, const char *lpszFile);
BOOL WINAPI g32_DeleteMetaFile(DWORD hmf);
BOOL WINAPI g32_EnumMetaFile(DWORD hdc, DWORD hmf, DWORD lpMetaFunc, LONG lParam);
BOOL WINAPI g32_PlayMetaFile(DWORD hdc, DWORD hmf);
BOOL WINAPI g32_PlayMetaFileRecord(DWORD hdc, void *lpHandletable, const void *lpMetaRecord,
                                   DWORD nHandles);
BOOL WINAPI g32_UpdateColors(DWORD hdc);
BOOL WINAPI g32_InvertRgn(DWORD hdc, DWORD hrgn);
DWORD WINAPI g32_SetMetaFileBitsEx(DWORD nSize, const void *lpData);
DWORD WINAPI g32_GetMetaFileBitsEx(DWORD hmf, DWORD nSize, void *lpvData);
BOOL WINAPI g32_GetCharABCWidthsA(DWORD hdc, DWORD uFirstChar, DWORD uLastChar, void *lpabc);
BOOL WINAPI g32_TranslateCharsetInfo(DWORD *lpSrc, void *lpCs, DWORD dwFlags);
DWORD WINAPI g32_GetOutlineTextMetricsA(DWORD hdc, DWORD cbData, void *lpOTM);

LONG WINAPI g32_EnumFontsA(DWORD hdc, const char *lpFaceName, DWORD lpFontFunc, LONG lParam);

DWORD WINAPI g32_GetMetaFileA(const char *lpszFile);
DWORD WINAPI g32_CloseEnhMetaFile(DWORD hdc);
DWORD WINAPI g32_CreateEnhMetaFileA(DWORD hdcRef, const char *lpFilename, const void *lpRect,
                                    const char *lpDescription);
BOOL WINAPI g32_DeleteEnhMetaFile(DWORD hemf);
DWORD WINAPI g32_CopyEnhMetaFileA(DWORD hemfSrc, const char *lpszFile);
UINT WINAPI g32_GetEnhMetaFileBits(DWORD hemf, UINT cbBuffer, BYTE *lpbBuffer);
UINT WINAPI g32_GetWinMetaFileBits(DWORD hemf, UINT cbBuffer, BYTE *lpbBuffer, int fnMapMode,
                                   DWORD hdcRef);
DWORD WINAPI g32_SetEnhMetaFileBits(UINT cbBuffer, const BYTE *lpData);
DWORD WINAPI g32_GetEnhMetaFileA(const char *lpszMetaFile);
DWORD WINAPI g32_GetEnhMetaFileHeader(DWORD hemf, DWORD cbBuffer, void *lpemh);
DWORD WINAPI g32_GetEnhMetaFilePaletteEntries(DWORD hemf, DWORD cEntries, void *lppe);
BOOL WINAPI g32_PlayEnhMetaFile(DWORD hdc, DWORD hemf, const RECT *lpRect);
DWORD WINAPI g32_SetWinMetaFileBits(DWORD cbBuffer, const void *lpbBuffer, DWORD hdcRef,
                                    const void *lpmfp);
LONG WINAPI g32_SetDIBitsToDevice(DWORD hdc, LONG XDest, LONG YDest, DWORD dwWidth, DWORD dwHeight,
                                  LONG XSrc, LONG YSrc, DWORD uStartScan, DWORD cScanLines,
                                  const void *lpvBits, const void *lpbmi, DWORD fuColorUse);
LONG WINAPI g32_StretchDIBits(DWORD hdc, LONG XDest, LONG YDest, LONG nDestWidth, LONG nDestHeight,
                              LONG XSrc, LONG YSrc, LONG nSrcWidth, LONG nSrcHeight,
                              const void *lpBits, const void *lpBitsInfo, DWORD iUsage,
                              DWORD dwRop);
DWORD WINAPI g32_GetDIBColorTable(DWORD hdc, DWORD uStartIndex, DWORD cEntries, void *pColors);
DWORD WINAPI g32_SetDIBColorTable(DWORD hdc, DWORD uStartIndex, DWORD cEntries,
                                  const void *pColors);
BOOL WINAPI g32_GdiFlush(void);
BOOL WINAPI g32_BitBlt(DWORD hdcDest, LONG nXDest, LONG nYDest, LONG nWidth, LONG nHeight,
                       DWORD hdcSrc, LONG nXSrc, LONG nYSrc, DWORD dwRop);
BOOL WINAPI g32_StretchBlt(DWORD hdcDest, LONG nXOriginDest, LONG nYOriginDest, LONG nWidthDest,
                           LONG nHeightDest, DWORD hdcSrc, LONG nXOriginSrc, LONG nYOriginSrc,
                           LONG nWidthSrc, LONG nHeightSrc, DWORD dwRop);
BOOL WINAPI g32_PatBlt(DWORD hdc, LONG nXLeft, LONG nYLeft, LONG nWidth, LONG nHeight, DWORD dwRop);
LONG WINAPI g32_SetStretchBltMode(DWORD hdc, LONG iStretchMode);
LONG WINAPI g32_GetStretchBltMode(DWORD hdc);
DWORD WINAPI g32_SetPixel(DWORD hdc, LONG X, LONG Y, DWORD crColor);
BOOL WINAPI g32_SetPixelV(DWORD hdc, LONG X, LONG Y, DWORD crColor);
DWORD WINAPI g32_CreatePatternBrush(DWORD hbmp);
DWORD WINAPI g32_CreateHatchBrush(LONG fnStyle, DWORD clrref);
DWORD WINAPI g32_CreateBrushIndirect(const void *lplb);
DWORD WINAPI g32_CreateDIBPatternBrushPt(const void *lpPackedDIB, DWORD iUsage);
DWORD WINAPI g32_CreateDIBPatternBrush(DWORD hglbDIBPacked, DWORD fuColorSpec);
BOOL WINAPI g32_SetBrushOrgEx(DWORD hdc, LONG nXOrg, LONG nYOrg, POINT *lppt);
BOOL WINAPI g32_GetBrushOrgEx(DWORD hdc, POINT *lppt);
BOOL WINAPI g32_UnrealizeObject(DWORD hgdiobj);
DWORD WINAPI g32_GetObjectType(DWORD h);
DWORD WINAPI g32_GetCurrentObject(DWORD hdc, DWORD uObjectType);
DWORD WINAPI g32_CreateHalftonePalette(DWORD hdc);
DWORD WINAPI g32_SelectPalette(DWORD hdc, DWORD hpal, BOOL bForceBackground);
DWORD WINAPI g32_RealizePalette(DWORD hdc);
DWORD WINAPI g32_GetPaletteEntries(DWORD hpal, DWORD iStartIndex, DWORD nEntries, void *lppe);
DWORD WINAPI g32_CreatePalette(const void *plpal);
DWORD WINAPI g32_SetPaletteEntries(DWORD hpal, DWORD iStart, DWORD cEntries, const void *lppe);
BOOL WINAPI g32_ResizePalette(DWORD hpal, DWORD nEntries);
BOOL WINAPI g32_AnimatePalette(DWORD hPal, DWORD iStartIndex, DWORD cEntries, const void *ppe);
DWORD WINAPI g32_GetNearestPaletteIndex(DWORD hpal, DWORD crColor);
DWORD WINAPI g32_GetSystemPaletteEntries(DWORD hdc, DWORD iStartIndex, DWORD nEntries, void *lppe);
DWORD WINAPI g32_SetSystemPaletteUse(DWORD hdc, DWORD uUsage);
DWORD WINAPI g32_GetSystemPaletteUse(DWORD hdc);
DWORD WINAPI g32_GetNearestColor(DWORD hdc, DWORD crColor);
DWORD WINAPI g32_CreateFontIndirectA(const void *lplf);
BOOL WINAPI g32_GetTextExtentPoint32A(DWORD hdc, const char *lpString, LONG cbString, SIZE *lpSize);
BOOL WINAPI g32_GetCharWidthA(DWORD hdc, DWORD iFirstChar, DWORD iLastChar, LONG *lpBuffer);
LONG WINAPI g32_GetTextFaceA(DWORD hdc, LONG nCount, char *lpFaceName);
BOOL WINAPI g32_ExtTextOutA(DWORD hdc, LONG X, LONG Y, DWORD fuOptions, const RECT *lprc,
                            const char *lpString, DWORD cbCount, const LONG *lpDx);
DWORD WINAPI g32_SetTextAlign(DWORD hdc, DWORD fMode);
BOOL WINAPI g32_GetCurrentPositionEx(DWORD hdc, POINT *lpPoint);
DWORD WINAPI g32_CreateRectRgn(LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect);
DWORD WINAPI g32_CreateRectRgnIndirect(const RECT *lprc);
DWORD WINAPI g32_CreateEllipticRgn(LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                                   LONG nBottomRect);
DWORD WINAPI g32_CreateEllipticRgnIndirect(const RECT *lprc);
DWORD WINAPI g32_CreateRoundRectRgn(LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                                    LONG nBottomRect, LONG nWidthEllipse, LONG nHeightEllipse);
LONG WINAPI g32_CombineRgn(DWORD hrgnDest, DWORD hrgnSrc1, DWORD hrgnSrc2, LONG fnCombineMode);
LONG WINAPI g32_GetRgnBox(DWORD hrgn, RECT *lprc);
DWORD WINAPI g32_GetRegionData(DWORD hrgn, DWORD dwCount, void *lpRgnData);
DWORD WINAPI g32_ExtCreateRegion(const void *lpXform, DWORD nCount, const void *lpRgnData);
BOOL WINAPI g32_PtInRegion(DWORD hrgn, LONG X, LONG Y);
BOOL WINAPI g32_RectInRegion(DWORD hrgn, const RECT *lprc);
BOOL WINAPI g32_EqualRgn(DWORD hSrcRgn1, DWORD hSrcRgn2);
LONG WINAPI g32_OffsetRgn(DWORD hrgn, LONG nXOffset, LONG nYOffset);
BOOL WINAPI g32_SetRectRgn(DWORD hrgn, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                           LONG nBottomRect);
LONG WINAPI g32_SaveDC(DWORD hdc);
BOOL WINAPI g32_RestoreDC(DWORD hdc, LONG nSavedDC);
LONG WINAPI g32_SetROP2(DWORD hdc, LONG fnDrawMode);
LONG WINAPI g32_GetROP2(DWORD hdc);
LONG WINAPI g32_SetICMMode(DWORD hdc, LONG iEnableICM);
BOOL WINAPI g32_SetWindowOrgEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint);
BOOL WINAPI g32_GetWindowOrgEx(DWORD hdc, POINT *lpPoint);
BOOL WINAPI g32_OffsetWindowOrgEx(DWORD hdc, LONG nXOffset, LONG nYOffset, POINT *lpPoint);
BOOL WINAPI g32_SetViewportOrgEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint);
BOOL WINAPI g32_DPtoLP(DWORD hdc, POINT *lpPoints, LONG nCount);
LONG WINAPI g32_SelectClipRgn(DWORD hdc, DWORD hrgn);
LONG WINAPI g32_GetClipRgn(DWORD hdc, DWORD hrgn);
LONG WINAPI g32_GetClipBox(DWORD hdc, RECT *lprc);
LONG WINAPI g32_IntersectClipRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                                  LONG nBottomRect);
LONG WINAPI g32_ExcludeClipRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                                LONG nBottomRect);
LONG WINAPI g32_OffsetClipRgn(DWORD hdc, LONG nXOffset, LONG nYOffset);
BOOL WINAPI g32_PtVisible(DWORD hdc, LONG X, LONG Y);
BOOL WINAPI g32_RectVisible(DWORD hdc, const RECT *lprc);
LONG WINAPI g32_EnumFontFamiliesA(DWORD hdc, const char *lpszFamily, DWORD lpEnumFontFamProc,
                                  LONG lParam);

/*
 * The names Windows 95's GDI32 exports only as failing stubs, listed as
 * USER32's are (USER32_W95_STUBS in user32.h).
 */
#define GDI32_W95_STUBS(X)                                                                         \
    X(GetEnhMetaFileW, 1, 0)                                                                       \
    X(DeviceCapabilitiesExA, 6, 0)                                                                 \
    X(GetTextFaceW, 3, 0)                                                                          \
    X(GetTextMetricsW, 2, 0)

#define G32_W95_STUB_PARAMS_1 DWORD
#define G32_W95_STUB_PARAMS_2 DWORD, DWORD
#define G32_W95_STUB_PARAMS_3 DWORD, DWORD, DWORD
#define G32_W95_STUB_PARAMS_6 DWORD, DWORD, DWORD, DWORD, DWORD, DWORD

#define GDI32_DECLARE_W95_STUB(name, dwords, answer)                                               \
    DWORD WINAPI g32_##name(G32_W95_STUB_PARAMS_##dwords);

GDI32_W95_STUBS(GDI32_DECLARE_W95_STUB)

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_H_ */
