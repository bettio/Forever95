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
    X(GetPixel)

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

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_H_ */
