/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The GDI32 calls COMCTL32 imports that Q52BMP2 does not reach: Arc from
 * the right of a circle to its left, which draws its upper half and the one
 * pixel below that it starts from, as Q66GDI's arc_q1 and arc_q2 do; Polygon
 * refusing too few points or points it cannot read; and SetObjectOwner,
 * TRUE for an object GDI knows. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall Arc(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                        int nBottomRect, int nXStartArc, int nYStartArc,
                                        int nXEndArc, int nYEndArc);
__declspec(dllimport) int __stdcall Polygon(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall SetObjectOwner(void *hObject, void *hOwner);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define BLACK_PEN 7
#define BLACK 0x00000000UL

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    POINT points[2] = {{10, 10}, {20, 20}};
    unsigned long checks = 0;
    unsigned long upper = 0;
    unsigned long lower = 0;
    void *window;
    void *dc;
    long x;
    long y;
    int drawn;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_ARC";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_ARC", "arc", WS_OVERLAPPEDWINDOW, 20, 20, 300, 200, 0, 0,
                             GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    dc = GetDC(window);

    drawn = Arc(dc, 10, 10, 50, 50, 50, 30, 10, 30);
    for (y = 10; y < 50; y++) {
        for (x = 10; x < 50; x++) {
            if (GetPixel(dc, x, y) == BLACK) {
                if (y < 30) {
                    upper++;
                } else {
                    lower++;
                }
            }
        }
    }
    if (drawn == 1 && upper != 0 && lower == 1 && GetPixel(dc, 49, 30) == BLACK) {
        checks |= APP_GUI_ARC_UPPER_HALF;
    }

    if (Polygon(dc, points, 1) == 0 && Polygon(dc, (const POINT *) 16, 3) == 0 &&
        Polygon(dc, points, 2) == 1) {
        checks |= APP_GUI_ARC_POLYGON_REFUSED;
    }

    if (SetObjectOwner(GetStockObject(BLACK_PEN), 0) == 1 &&
        SetObjectOwner((void *) 0x1234, 0) == 0) {
        checks |= APP_GUI_ARC_OWNER;
    }

    ReleaseDC(window, dc);
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
