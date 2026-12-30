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
    X(TextOutA, 20, 423)                                                                           \
    X(MoveToEx, 16, 326)                                                                           \
    X(LineTo, 12, 323)                                                                             \
    X(Rectangle, 20, 355)                                                                          \
    X(Ellipse, 20, 181)                                                                            \
    X(CreatePen, 12, 160)                                                                          \
    X(CreateSolidBrush, 4, 169)                                                                    \
    X(SelectObject, 8, 368)                                                                        \
    X(DeleteObject, 4, 175)                                                                        \
    X(GetStockObject, 4, 294)                                                                      \
    X(SetTextColor, 8, 407)                                                                        \
    X(SetBkMode, 8, 375)                                                                           \
    X(GetPixel, 12, 286)                                                                           \
    X(GetTextColor, 4, 302)                                                                        \
    X(GetBkColor, 4, 223)                                                                          \
    X(SetBkColor, 8, 374)                                                                          \
    X(GetBkMode, 4, 224)                                                                           \
    X(GetTextAlign, 4, 298)                                                                        \
    X(GetMapMode, 4, 271)                                                                          \
    X(GetDeviceCaps, 8, 248)                                                                       \
    X(GetTextMetricsA, 8, 311)                                                                     \
    X(GetTextExtentPointA, 16, 307)                                                                \
    X(CreateDCA, 16, 137)                                                                          \
    X(GetTextCharset, 4, 300)                                                                      \
    X(DeleteDC, 4, 172)                                                                            \
    X(AbortDoc, 4, 105)                                                                            \
    X(StartPage, 4, 417)                                                                           \
    X(StartDocA, 8, 415)                                                                           \
    X(EndPage, 4, 183)                                                                             \
    X(SetAbortProc, 8, 370)                                                                        \
    X(CreateFontA, 56, 148)                                                                        \
    X(LPtoDP, 12, 321)                                                                             \
    X(SetWindowExtEx, 16, 412)                                                                     \
    X(SetMapMode, 8, 390)                                                                          \
    X(EndDoc, 4, 182)                                                                              \
    X(SetViewportExtEx, 16, 409)                                                                   \
    X(GetObjectA, 12, 279)                                                                         \
    X(CreateCompatibleDC, 4, 136)                                                                  \
    X(CreateCompatibleBitmap, 12, 135)                                                             \
    X(CreateBitmap, 20, 130)                                                                       \
    X(CreateBitmapIndirect, 4, 131)                                                                \
    X(CreateDIBSection, 24, 141)                                                                   \
    X(GetBitmapBits, 12, 221)                                                                      \
    X(SetBitmapBits, 12, 372)                                                                      \
    X(GetDIBits, 28, 247)                                                                          \
    X(SetDIBits, 28, 381)                                                                          \
    X(SetDIBitsToDevice, 48, 382)                                                                  \
    X(StretchDIBits, 52, 419)                                                                      \
    X(GetDIBColorTable, 16, 246)                                                                   \
    X(SetDIBColorTable, 16, 380)                                                                   \
    X(GdiFlush, 0, 213)                                                                            \
    X(BitBlt, 36, 114)                                                                             \
    X(StretchBlt, 44, 418)                                                                         \
    X(PatBlt, 24, 332)                                                                             \
    X(SetStretchBltMode, 8, 403)                                                                   \
    X(GetStretchBltMode, 4, 295)                                                                   \
    X(SetPixel, 16, 397)                                                                           \
    X(CreatePatternBrush, 4, 159)                                                                  \
    X(CreateHatchBrush, 8, 153)                                                                    \
    X(SetBrushOrgEx, 16, 377)                                                                      \
    X(GetBrushOrgEx, 8, 226)                                                                       \
    X(UnrealizeObject, 4, 426)                                                                     \
    X(GetObjectType, 4, 280)                                                                       \
    X(GetCurrentObject, 8, 243)                                                                    \
    X(CreateHalftonePalette, 4, 152)                                                               \
    X(SelectPalette, 12, 369)                                                                      \
    X(RealizePalette, 4, 352)                                                                      \
    X(GetPaletteEntries, 16, 284)                                                                  \
    X(GetSystemPaletteEntries, 16, 296)                                                            \
    X(GetNearestColor, 8, 277)                                                                     \
    X(CreateFontIndirectA, 4, 149)                                                                 \
    X(GetTextExtentPoint32A, 16, 305)                                                              \
    X(GetCharWidthA, 16, 233)                                                                      \
    X(GetTextFaceA, 12, 309)                                                                       \
    X(ExtTextOutA, 32, 204)                                                                        \
    X(SetTextAlign, 8, 405)                                                                        \
    X(GetCurrentPositionEx, 8, 244)                                                                \
    X(EnumFontFamiliesA, 16, 186)                                                                  \
    X(CreateRectRgn, 16, 164)                                                                      \
    X(CreateRectRgnIndirect, 4, 165)                                                               \
    X(CreateEllipticRgn, 16, 144)                                                                  \
    X(CombineRgn, 16, 124)                                                                         \
    X(GetRgnBox, 8, 293)                                                                           \
    X(GetRegionData, 12, 292)                                                                      \
    X(PtInRegion, 12, 350)                                                                         \
    X(RectInRegion, 8, 353)                                                                        \
    X(EqualRgn, 8, 196)                                                                            \
    X(OffsetRgn, 12, 328)                                                                          \
    X(SetRectRgn, 20, 402)                                                                         \
    X(SaveDC, 4, 363)                                                                              \
    X(RestoreDC, 8, 361)                                                                           \
    X(SetROP2, 8, 401)                                                                             \
    X(GetROP2, 4, 289)                                                                             \
    X(SetWindowOrgEx, 16, 413)                                                                     \
    X(GetWindowOrgEx, 8, 317)                                                                      \
    X(OffsetWindowOrgEx, 16, 330)                                                                  \
    X(SetViewportOrgEx, 16, 410)                                                                   \
    X(DPtoLP, 12, 170)                                                                             \
    X(SelectClipRgn, 8, 367)                                                                       \
    X(GetClipRgn, 8, 240)                                                                          \
    X(GetClipBox, 8, 239)                                                                          \
    X(IntersectClipRect, 20, 319)                                                                  \
    X(ExcludeClipRect, 20, 198)                                                                    \
    X(OffsetClipRgn, 12, 327)                                                                      \
    X(PtVisible, 12, 351)                                                                          \
    X(RectVisible, 8, 354)                                                                         \
    X(CreateICA, 16, 154)                                                                          \
    X(GetDCOrgEx, 8, 245)                                                                          \
    X(LineDDA, 24, 322)                                                                            \
    X(Polygon, 12, 347)                                                                            \
    X(Arc, 36, 111)                                                                                \
    X(SetObjectOwner, 8, 395)                                                                      \
    X(CreatePalette, 4, 158)                                                                       \
    X(SetPaletteEntries, 16, 396)                                                                  \
    X(ResizePalette, 8, 360)                                                                       \
    X(GetNearestPaletteIndex, 8, 278)                                                              \
    X(CreateDIBitmap, 24, 142)                                                                     \
    X(Polyline, 12, 348)                                                                           \
    X(PolylineTo, 12, 349)                                                                         \
    X(SetPolyFillMode, 8, 400)                                                                     \
    X(GetPolyFillMode, 4, 288)                                                                     \
    X(CreatePolygonRgn, 12, 163)                                                                   \
    X(FillRgn, 12, 207)                                                                            \
    X(ExtSelectClipRgn, 12, 203)                                                                   \
    X(RoundRect, 28, 362)                                                                          \
    X(PolyBezier, 12, 340)                                                                         \
    X(PolyBezierTo, 12, 341)                                                                       \
    X(ExtFloodFill, 20, 202)                                                                       \
    X(ExtCreatePen, 20, 199)                                                                       \
    X(SetArcDirection, 8, 371)                                                                     \
    X(ArcTo, 36, 112)                                                                              \
    X(PolyDraw, 16, 342)                                                                           \
    X(SetColorAdjustment, 8, 378)                                                                  \
    X(SelectClipPath, 8, 366)                                                                      \
    X(GetViewportOrgEx, 8, 314)                                                                    \
    X(OffsetViewportOrgEx, 16, 329)                                                                \
    X(GetViewportExtEx, 8, 313)                                                                    \
    X(GetWindowExtEx, 8, 316)                                                                      \
    X(ScaleViewportExtEx, 24, 364)                                                                 \
    X(ScaleWindowExtEx, 24, 365)                                                                   \
    X(SetTextCharacterExtra, 8, 406)                                                               \
    X(SetTextJustification, 12, 408)                                                               \
    X(SetMapperFlags, 8, 391)                                                                      \
    X(Escape, 20, 197)                                                                             \
    X(EnumFontFamiliesExA, 20, 187)                                                                \
    X(CreateMetaFileA, 4, 156)                                                                     \
    X(CloseMetaFile, 4, 122)                                                                       \
    X(CopyMetaFileA, 8, 128)                                                                       \
    X(DeleteMetaFile, 4, 174)                                                                      \
    X(EnumMetaFile, 16, 194)                                                                       \
    X(PlayMetaFile, 8, 337)                                                                        \
    X(PlayMetaFileRecord, 16, 338)                                                                 \
    X(UpdateColors, 4, 427)                                                                        \
    X(InvertRgn, 8, 320)                                                                           \
    X(SetMetaFileBitsEx, 8, 392)                                                                   \
    X(GetMetaFileBitsEx, 12, 273)                                                                  \
    X(GetCharABCWidthsA, 16, 227)                                                                  \
    X(TranslateCharsetInfo, 12, 425)                                                               \
    X(GetOutlineTextMetricsA, 12, 282)                                                             \
    X(EnumFontsA, 16, 190)                                                                         \
    X(GetMetaFileA, 4, 272)                                                                        \
    X(SetSystemPaletteUse, 8, 404)                                                                 \
    X(GetSystemPaletteUse, 4, 297)                                                                 \
    X(CreateBrushIndirect, 4, 132)                                                                 \
    X(CreateDIBPatternBrushPt, 8, 140)                                                             \
    X(CreatePolyPolygonRgn, 16, 162)                                                               \
    X(SetICMMode, 8, 387)                                                                          \
    X(ResetDCA, 8, 358)                                                                            \
    X(CloseEnhMetaFile, 4, 120)                                                                    \
    X(CreateEnhMetaFileA, 16, 146)                                                                 \
    X(DeleteEnhMetaFile, 4, 173)                                                                   \
    X(GetEnhMetaFileA, 4, 250)                                                                     \
    X(GetEnhMetaFileHeader, 12, 254)                                                               \
    X(GetEnhMetaFilePaletteEntries, 12, 255)                                                       \
    X(GetEnhMetaFileW, 4, 256)                                                                     \
    X(PlayEnhMetaFile, 12, 335)                                                                    \
    X(SetWinMetaFileBits, 16, 411)                                                                 \
    X(AnimatePalette, 16, 110)                                                                     \
    X(CreateDiscardableBitmap, 12, 143)                                                            \
    X(CreateDIBPatternBrush, 8, 139)                                                               \
    X(CreateEllipticRgnIndirect, 4, 145)                                                           \
    X(CreatePenIndirect, 4, 161)                                                                   \
    X(CreateRoundRectRgn, 24, 166)                                                                 \
    X(DeviceCapabilitiesExA, 24, 178)                                                              \
    X(GetTextFaceW, 12, 310)                                                                       \
    X(GetTextMetricsW, 8, 312)                                                                     \
    X(Pie, 36, 334)                                                                                \
    X(GetBitmapDimensionEx, 8, 222)                                                                \
    X(SetBitmapDimensionEx, 16, 373)                                                               \
    X(CopyEnhMetaFileA, 8, 126)                                                                    \
    X(GetEnhMetaFileBits, 12, 251)                                                                 \
    X(GetWinMetaFileBits, 20, 315)                                                                 \
    X(SetEnhMetaFileBits, 8, 384)                                                                  \
    X(PolyPolygon, 16, 343)                                                                        \
    X(SetPixelV, 16, 399)                                                                          \
    X(ExtCreateRegion, 12, 200)                                                                    \
    X(BeginPath, 4, 113)                                                                           \
    X(EndPath, 4, 184)                                                                             \
    X(PathToRegion, 4, 333)                                                                        \
    X(WidenPath, 4, 431)

/* Windows 95's GDI32 lives here, as Q07HANDL measured. */
#define GDI32_IMAGE_BASE 0xBFF30000U

/*
 * Windows 95's GDI32 numbers 335 functions from 100, and a program may
 * import any of them by its number (ADR-164): this one's export table has a
 * slot for each, empty where it has nothing to give.
 */
#define GDI32_REGISTRY_ORDINAL_BASE 100U
#define GDI32_REGISTRY_ORDINALS 335U

#define GDI32_INDEX(name, arg_bytes, ordinal) Gdi32Index##name,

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

/**
 * @brief Windows 95's ordinal for the export at an index, or 0
 */
uint32_t gdi32_registry_ordinal(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_REGISTRY_H_ */
