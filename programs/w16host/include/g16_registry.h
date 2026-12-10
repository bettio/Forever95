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
    X(9, SETTEXTCOLOR, W16Pascal, 6, g16_SetTextColor)                                             \
    X(30, SAVEDC, W16Pascal, 2, g16_SaveDC)                                                        \
    X(39, RESTOREDC, W16Pascal, 4, g16_RestoreDC)                                                  \
    X(44, SELECTCLIPRGN, W16Pascal, 4, g16_SelectClipRgn)                                          \
    X(45, SELECTOBJECT, W16Pascal, 4, g16_SelectObject)                                            \
    X(48, CREATEBITMAP, W16Pascal, 12, g16_CreateBitmap)                                           \
    X(52, CREATECOMPATIBLEDC, W16Pascal, 2, g16_CreateCompatibleDC)                                \
    X(57, CREATEFONTINDIRECT, W16Pascal, 4, g16_CreateFontIndirect)                                \
    X(61, CREATEPEN, W16Pascal, 8, g16_CreatePen)                                                  \
    X(64, CREATERECTRGN, W16Pascal, 8, g16_CreateRectRgn)                                          \
    X(66, CREATESOLIDBRUSH, W16Pascal, 4, g16_CreateSolidBrush)                                    \
    X(68, DELETEDC, W16Pascal, 2, g16_DeleteDC)                                                    \
    X(69, DELETEOBJECT, W16Pascal, 2, g16_DeleteObject)                                            \
    X(75, GETBKCOLOR, W16Pascal, 2, g16_GetBkColor)                                                \
    X(76, GETBKMODE, W16Pascal, 2, g16_GetBkMode)                                                  \
    X(80, GETDEVICECAPS, W16Pascal, 4, g16_GetDeviceCaps)                                          \
    X(82, GETOBJECT, W16Pascal, 8, g16_GetObject)                                                  \
    X(87, GETSTOCKOBJECT, W16Pascal, 2, g16_GetStockObject)                                        \
    X(90, GETTEXTCOLOR, W16Pascal, 2, g16_GetTextColor)                                            \
    X(150, UNREALIZEOBJECT, W16Pascal, 2, g16_UnrealizeObject)

#endif /* _W16HOST_G16_REGISTRY_H_ */
