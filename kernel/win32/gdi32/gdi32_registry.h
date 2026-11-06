/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GDI32_REGISTRY_H_
#define _GDI32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The GDI32 names a program may import, as USER32's are listed
 * (user32_registry.h): U02PAINT draws its text and nothing else (ADR-072).
 * The pens, brushes and shapes came with the G programs and Q14GDI, which
 * reads its own drawing back with GetPixel (ADR-093); the bitmaps, blits,
 * DIBs and palettes with Q34BMP (ADR-139..141). Names are only ever
 * appended.
 */
#define GDI32_EXPORTS(X)                                                                           \
    X(TextOutA, 20)                                                                                \
    X(MoveToEx, 16)                                                                                \
    X(LineTo, 12)                                                                                  \
    X(Rectangle, 20)                                                                               \
    X(Ellipse, 20)                                                                                 \
    X(CreatePen, 12)                                                                               \
    X(CreateSolidBrush, 4)                                                                         \
    X(SelectObject, 8)                                                                             \
    X(DeleteObject, 4)                                                                             \
    X(GetStockObject, 4)                                                                           \
    X(SetTextColor, 8)                                                                             \
    X(SetBkMode, 8)                                                                                \
    X(GetPixel, 12)                                                                                \
    X(GetTextColor, 4)                                                                             \
    X(GetBkColor, 4)                                                                               \
    X(SetBkColor, 8)                                                                               \
    X(GetBkMode, 4)                                                                                \
    X(GetTextAlign, 4)                                                                             \
    X(GetMapMode, 4)                                                                               \
    X(GetDeviceCaps, 8)                                                                            \
    X(GetTextMetricsA, 8)                                                                          \
    X(GetTextExtentPointA, 16)                                                                     \
    X(CreateDCA, 16)                                                                               \
    X(GetTextCharset, 4)                                                                           \
    X(DeleteDC, 4)                                                                                 \
    X(AbortDoc, 4)                                                                                 \
    X(StartPage, 4)                                                                                \
    X(StartDocA, 8)                                                                                \
    X(EndPage, 4)                                                                                  \
    X(SetAbortProc, 8)                                                                             \
    X(CreateFontA, 56)                                                                             \
    X(LPtoDP, 12)                                                                                  \
    X(SetWindowExtEx, 16)                                                                          \
    X(SetMapMode, 8)                                                                               \
    X(EndDoc, 4)                                                                                   \
    X(SetViewportExtEx, 16)                                                                        \
    X(GetObjectA, 12)                                                                              \
    X(CreateCompatibleDC, 4)                                                                       \
    X(CreateCompatibleBitmap, 12)                                                                  \
    X(CreateBitmap, 20)                                                                            \
    X(CreateBitmapIndirect, 4)                                                                     \
    X(CreateDIBSection, 24)                                                                        \
    X(GetBitmapBits, 12)                                                                           \
    X(SetBitmapBits, 12)                                                                           \
    X(GetDIBits, 28)                                                                               \
    X(SetDIBits, 28)                                                                               \
    X(SetDIBitsToDevice, 48)                                                                       \
    X(StretchDIBits, 52)                                                                           \
    X(GetDIBColorTable, 16)                                                                        \
    X(SetDIBColorTable, 16)                                                                        \
    X(GdiFlush, 0)                                                                                 \
    X(BitBlt, 36)                                                                                  \
    X(StretchBlt, 44)                                                                              \
    X(PatBlt, 24)                                                                                  \
    X(SetStretchBltMode, 8)                                                                        \
    X(GetStretchBltMode, 4)                                                                        \
    X(SetPixel, 16)                                                                                \
    X(CreatePatternBrush, 4)                                                                       \
    X(CreateHatchBrush, 8)                                                                         \
    X(SetBrushOrgEx, 16)                                                                           \
    X(GetBrushOrgEx, 8)                                                                            \
    X(UnrealizeObject, 4)                                                                          \
    X(GetObjectType, 4)                                                                            \
    X(GetCurrentObject, 8)                                                                         \
    X(CreateHalftonePalette, 4)                                                                    \
    X(SelectPalette, 12)                                                                           \
    X(RealizePalette, 4)                                                                           \
    X(GetPaletteEntries, 16)                                                                       \
    X(GetSystemPaletteEntries, 16)                                                                 \
    X(GetNearestColor, 8)                                                                          \
    X(CreateFontIndirectA, 4)                                                                      \
    X(GetTextExtentPoint32A, 16)                                                                   \
    X(GetCharWidthA, 16)                                                                           \
    X(GetTextFaceA, 12)                                                                            \
    X(ExtTextOutA, 32)                                                                             \
    X(SetTextAlign, 8)                                                                             \
    X(GetCurrentPositionEx, 8)                                                                     \
    X(EnumFontFamiliesA, 16)                                                                       \
    X(CreateRectRgn, 16)                                                                           \
    X(CreateRectRgnIndirect, 4)                                                                    \
    X(CreateEllipticRgn, 16)                                                                       \
    X(CombineRgn, 16)                                                                              \
    X(GetRgnBox, 8)                                                                                \
    X(GetRegionData, 12)                                                                           \
    X(PtInRegion, 12)                                                                              \
    X(RectInRegion, 8)                                                                             \
    X(EqualRgn, 8)                                                                                 \
    X(OffsetRgn, 12)                                                                               \
    X(SetRectRgn, 20)                                                                              \
    X(SaveDC, 4)                                                                                   \
    X(RestoreDC, 8)                                                                                \
    X(SetROP2, 8)                                                                                  \
    X(GetROP2, 4)                                                                                  \
    X(SetWindowOrgEx, 16)                                                                          \
    X(GetWindowOrgEx, 8)                                                                           \
    X(OffsetWindowOrgEx, 16)                                                                       \
    X(SetViewportOrgEx, 16)                                                                        \
    X(DPtoLP, 12)                                                                                  \
    X(SelectClipRgn, 8)                                                                            \
    X(GetClipRgn, 8)                                                                               \
    X(GetClipBox, 8)                                                                               \
    X(IntersectClipRect, 20)                                                                       \
    X(ExcludeClipRect, 20)                                                                         \
    X(OffsetClipRgn, 12)                                                                           \
    X(PtVisible, 12)                                                                               \
    X(RectVisible, 8)                                                                              \
    X(CreateICA, 16)                                                                               \
    X(GetDCOrgEx, 8)                                                                               \
    X(LineDDA, 24)                                                                                 \
    X(Polygon, 12)                                                                                 \
    X(Arc, 36)                                                                                     \
    X(SetObjectOwner, 8)

/* Windows 95's GDI32 lives here, as Q07HANDL measured. */
#define GDI32_IMAGE_BASE 0xBFF30000U

#define GDI32_INDEX(name, arg_bytes) Gdi32Index##name,

typedef enum
{
    GDI32_EXPORTS(GDI32_INDEX) Gdi32IndexCount
} gdi32_index_t;

/**
 * @brief Number of registered GDI32 names
 */
uint32_t gdi32_registry_count(void);

/**
 * @brief Name registered at an index, or NULL
 */
const char *gdi32_registry_name(uint32_t index);

/**
 * @brief Argument bytes the callee at an index removes
 */
uint32_t gdi32_registry_arg_bytes(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_REGISTRY_H_ */
