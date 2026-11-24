/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A GDI handle cut to 16 bits, as TASKMAN answers WM_CTLCOLORLISTBOX with its
 * brush: once the pool has been round, so the brush's handle has a high word,
 * its cut still names it, and the list box is drawn in it. Deleted, neither
 * the handle nor its cut names anything. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);

#define WM_CTLCOLORLISTBOX 0x0134U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define OBJ_BRUSH 2UL
#define LIST_ID 201
/* More than the GDI pool's 512 objects, so every slot has been used and freed once. */
#define CYCLE_ROUNDS 600
#define PAINTED 0x001EC80AUL

static unsigned long cut_brush;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CTLCOLORLISTBOX) {
        return (long) cut_brush;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;
    void *brush;
    void *parent;
    void *list;
    void *dc;
    unsigned long pixel;
    int round;

    for (round = 0; round < CYCLE_ROUNDS; round++) {
        DeleteObject(CreateSolidBrush(0x00030201UL));
    }
    brush = CreateSolidBrush(PAINTED);
    cut_brush = (unsigned long) brush & 0xFFFFUL;
    if (brush != 0 && ((unsigned long) brush >> 16) != 0 &&
        GetObjectType((void *) cut_brush) == OBJ_BRUSH) {
        checks |= APP_CUT_BRUSH_NAMED;
    }

    window_class.style = 0;
    window_class.lpfnWndProc = parent_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_CUT_BRUSH";
    RegisterClassA(&window_class);
    parent = CreateWindowExA(0, "F95_CUT_BRUSH", "cut brush", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                             40, 240, 200, 0, 0, GetModuleHandleA(0), 0);
    list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE, 10, 10, 120, 100, parent,
                           (void *) LIST_ID, GetModuleHandleA(0), 0);
    UpdateWindow(parent);
    UpdateWindow(list);
    dc = GetDC(list);
    pixel = GetPixel(dc, 60, 50);
    ReleaseDC(list, dc);
    if (list != 0 && pixel == PAINTED) {
        checks |= APP_CUT_BRUSH_DRAWN;
    }

    DestroyWindow(parent);
    DeleteObject(brush);
    if (GetObjectType(brush) == 0 && GetObjectType((void *) cut_brush) == 0) {
        checks |= APP_CUT_BRUSH_GONE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
