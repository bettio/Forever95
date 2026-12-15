/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* GDI's built entries, as KERNEL's are listed (k16_registry.h). */
#ifndef _W16HOST_G16_REGISTRY_H_
#define _W16HOST_G16_REGISTRY_H_

#define W16_GDI_ENTRIES(X)                                                                         \
    X(1, SETBKCOLOR, W16Pascal, 6, g16_SetBkColor)                                                 \
    X(2, SETBKMODE, W16Pascal, 4, g16_SetBkMode)                                                   \
    X(3, SETMAPMODE, W16Pascal, 4, g16_SetMapMode)                                                 \
    X(4, SETROP2, W16Pascal, 4, g16_SetROP2)                                                       \
    X(7, SETSTRETCHBLTMODE, W16Pascal, 4, g16_SetStretchBltMode)                                   \
    X(9, SETTEXTCOLOR, W16Pascal, 6, g16_SetTextColor)                                             \
    X(19, LINETO, W16Pascal, 6, g16_LineTo)                                                        \
    X(20, MOVETO, W16Pascal, 6, g16_MoveTo)                                                        \
    X(21, EXCLUDECLIPRECT, W16Pascal, 10, g16_ExcludeClipRect)                                     \
    X(22, INTERSECTCLIPRECT, W16Pascal, 10, g16_IntersectClipRect)                                 \
    X(24, ELLIPSE, W16Pascal, 10, g16_Ellipse)                                                     \
    X(27, RECTANGLE, W16Pascal, 10, g16_Rectangle)                                                 \
    X(28, ROUNDRECT, W16Pascal, 14, g16_RoundRect)                                                 \
    X(29, PATBLT, W16Pascal, 14, g16_PatBlt)                                                       \
    X(30, SAVEDC, W16Pascal, 2, g16_SaveDC)                                                        \
    X(31, SETPIXEL, W16Pascal, 10, g16_SetPixel)                                                   \
    X(33, TEXTOUT, W16Pascal, 12, g16_TextOut)                                                     \
    X(34, BITBLT, W16Pascal, 20, g16_BitBlt)                                                       \
    X(35, STRETCHBLT, W16Pascal, 24, g16_StretchBlt)                                               \
    X(36, POLYGON, W16Pascal, 8, g16_Polygon)                                                      \
    X(37, POLYLINE, W16Pascal, 8, g16_Polyline)                                                    \
    X(39, RESTOREDC, W16Pascal, 4, g16_RestoreDC)                                                  \
    X(44, SELECTCLIPRGN, W16Pascal, 4, g16_SelectClipRgn)                                          \
    X(45, SELECTOBJECT, W16Pascal, 4, g16_SelectObject)                                            \
    X(47, COMBINERGN, W16Pascal, 8, g16_CombineRgn)                                                \
    X(48, CREATEBITMAP, W16Pascal, 12, g16_CreateBitmap)                                           \
    X(50, CREATEBRUSHINDIRECT, W16Pascal, 4, g16_CreateBrushIndirect)                              \
    X(51, CREATECOMPATIBLEBITMAP, W16Pascal, 6, g16_CreateCompatibleBitmap)                        \
    X(52, CREATECOMPATIBLEDC, W16Pascal, 2, g16_CreateCompatibleDC)                                \
    X(56, CREATEFONT, W16Pascal, 30, g16_CreateFont)                                               \
    X(57, CREATEFONTINDIRECT, W16Pascal, 4, g16_CreateFontIndirect)                                \
    X(58, CREATEHATCHBRUSH, W16Pascal, 6, g16_CreateHatchBrush)                                    \
    X(60, CREATEPATTERNBRUSH, W16Pascal, 2, g16_CreatePatternBrush)                                \
    X(61, CREATEPEN, W16Pascal, 8, g16_CreatePen)                                                  \
    X(62, CREATEPENINDIRECT, W16Pascal, 4, g16_CreatePenIndirect)                                  \
    X(64, CREATERECTRGN, W16Pascal, 8, g16_CreateRectRgn)                                          \
    X(66, CREATESOLIDBRUSH, W16Pascal, 4, g16_CreateSolidBrush)                                    \
    X(68, DELETEDC, W16Pascal, 2, g16_DeleteDC)                                                    \
    X(69, DELETEOBJECT, W16Pascal, 2, g16_DeleteObject)                                            \
    X(75, GETBKCOLOR, W16Pascal, 2, g16_GetBkColor)                                                \
    X(76, GETBKMODE, W16Pascal, 2, g16_GetBkMode)                                                  \
    X(77, GETCLIPBOX, W16Pascal, 6, g16_GetClipBox)                                                \
    X(78, GETCURRENTPOSITION, W16Pascal, 2, g16_GetCurrentPosition)                                \
    X(79, GETDCORG, W16Pascal, 2, g16_GetDCOrg)                                                    \
    X(80, GETDEVICECAPS, W16Pascal, 4, g16_GetDeviceCaps)                                          \
    X(81, GETMAPMODE, W16Pascal, 2, g16_GetMapMode)                                                \
    X(82, GETOBJECT, W16Pascal, 8, g16_GetObject)                                                  \
    X(83, GETPIXEL, W16Pascal, 6, g16_GetPixel)                                                    \
    X(87, GETSTOCKOBJECT, W16Pascal, 2, g16_GetStockObject)                                        \
    X(90, GETTEXTCOLOR, W16Pascal, 2, g16_GetTextColor)                                            \
    X(91, GETTEXTEXTENT, W16Pascal, 8, g16_GetTextExtent)                                          \
    X(92, GETTEXTFACE, W16Pascal, 8, g16_GetTextFace)                                              \
    X(93, GETTEXTMETRICS, W16Pascal, 6, g16_GetTextMetrics)                                        \
    X(100, LINEDDA, W16Pascal, 16, g16_LineDDA)                                                    \
    X(103, PTVISIBLE, W16Pascal, 6, g16_PtVisible)                                                 \
    X(104, RECTVISIBLE, W16Pascal, 6, g16_RectVisible)                                             \
    X(128, MULDIV, W16Pascal, 6, g16_MulDiv)                                                       \
    X(148, SETBRUSHORG, W16Pascal, 6, g16_SetBrushOrg)                                             \
    X(150, UNREALIZEOBJECT, W16Pascal, 2, g16_UnrealizeObject)                                     \
    X(153, CREATEIC, W16Pascal, 16, g16_CreateIC)                                                  \
    X(154, GETNEARESTCOLOR, W16Pascal, 6, g16_GetNearestColor)                                     \
    X(172, SETRECTRGN, W16Pascal, 10, g16_SetRectRgn)                                              \
    X(345, GETTEXTALIGN, W16Pascal, 2, g16_GetTextAlign)                                           \
    X(346, SETTEXTALIGN, W16Pascal, 4, g16_SetTextAlign)                                           \
    X(351, EXTTEXTOUT, W16Pascal, 22, g16_ExtTextOut)                                              \
    X(360, CREATEPALETTE, W16Pascal, 4, g16_CreatePalette)                                         \
    X(363, GETPALETTEENTRIES, W16Pascal, 10, g16_GetPaletteEntries)                                \
    X(375, GETSYSTEMPALETTEENTRIES, W16Pascal, 10, g16_GetSystemPaletteEntries)                    \
    X(442, CREATEDIBITMAP, W16Pascal, 20, g16_CreateDIBitmap)                                      \
    X(443, SETDIBITSTODEVICE, W16Pascal, 28, g16_SetDIBitsToDevice)                                \
    X(471, GETTEXTEXTENTPOINT, W16Pascal, 12, g16_GetTextExtentPoint)

#endif /* _W16HOST_G16_REGISTRY_H_ */
