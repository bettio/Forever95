/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An edit, single-line and multi-line, whose parent answers WM_CTLCOLOREDIT
 * with the hollow brush and a transparent background, as Paint's text tool
 * asks for transparent text: the box fills nothing, so the parent's red
 * shows inside it, and its text is still written. A parent that answers
 * with a brush of its own has the box filled with it. The multi-line box
 * sent WM_PAINT with a memory DC in its wParam, the DC's origin moved,
 * writes its text into that DC there, as Paint's text tool sets its text
 * down. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"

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

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax,
                                                unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int iBkMode);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, void *lpPoint);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define ES_MULTILINE 0x0004UL
#define WM_CTLCOLOREDIT 0x0133U
#define PM_REMOVE 0x0001U
#define NULL_BRUSH 5
#define TRANSPARENT 1
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL
#define WHITE 0x00FFFFFFUL
#define WM_PAINT 0x000FU
#define WHITENESS 0x00FF0062UL

static void *single;
static void *multi;
static void *blue_brush;
/* What the parent answers: the hollow brush, or its blue one. */
static int hollow = 1;

static long __stdcall parent_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CTLCOLOREDIT) {
        SetBkMode((void *) wparam, TRANSPARENT);
        return (long) (hollow ? GetStockObject(NULL_BRUSH) : blue_brush);
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;
    int rounds = 0;

    while (rounds++ < 64 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The colour inside @p edit, near its bottom right corner, past its border and its text. */
static unsigned long inside(void *screen, void *edit)
{
    RECT rect;

    GetWindowRect(edit, &rect);

    return GetPixel(screen, (int) rect.right - 6, (int) rect.bottom - 4);
}

/* Whether any pixel of the first line's start is neither red nor blue: the text written. */
static int written(void *screen, void *edit)
{
    RECT rect;

    GetWindowRect(edit, &rect);
    for (long y = rect.top + 2; y < rect.top + 16; y++) {
        for (long x = rect.left + 2; x < rect.left + 30; x++) {
            unsigned long colour = GetPixel(screen, (int) x, (int) y);

            if (colour != RED && colour != BLUE) {
                return 1;
            }
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA parent_class = {0, (void *) parent_proc, 0, 0, 0, 0, 0, 0, 0, "F95_HOLLOW"};
    unsigned long checks = 0;
    void *parent;
    void *screen;

    parent_class.hInstance = GetModuleHandleA(0);
    parent_class.hbrBackground = CreateSolidBrush(RED);
    blue_brush = CreateSolidBrush(BLUE);
    RegisterClassA(&parent_class);
    parent = CreateWindowExA(0, "F95_HOLLOW", "hollow", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             360, 220, 0, 0, parent_class.hInstance, 0);
    single = parent != 0 ? CreateWindowExA(0, "Edit", "Text", WS_CHILD | WS_VISIBLE | WS_BORDER,
                                           20, 20, 200, 24, parent, (void *) 1,
                                           parent_class.hInstance, 0)
                         : 0;
    multi = parent != 0 ? CreateWindowExA(0, "Edit", "Text",
                                          WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE, 20,
                                          60, 200, 80, parent, (void *) 2,
                                          parent_class.hInstance, 0)
                        : 0;
    if (parent == 0 || single == 0 || multi == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    UpdateWindow(parent);
    pump();

    screen = GetDC(0);
    if (inside(screen, single) == RED && written(screen, single)) {
        checks |= APP_GUI_HOLLOW_SINGLE;
    }
    if (inside(screen, multi) == RED && written(screen, multi)) {
        checks |= APP_GUI_HOLLOW_MULTI;
    }

    {
        void *memory = CreateCompatibleDC(screen);
        void *bitmap = CreateCompatibleBitmap(screen, 120, 60);
        int written_there = 0;
        int untouched = 1;

        if (memory != 0 && bitmap != 0) {
            SelectObject(memory, bitmap);
            PatBlt(memory, 0, 0, 120, 60, WHITENESS);
            SetViewportOrgEx(memory, 20, 10, 0);
            SendMessageA(multi, WM_PAINT, (unsigned int) memory, 0);
            SetViewportOrgEx(memory, 0, 0, 0);
            for (int y = 10; y < 30; y++) {
                for (int x = 20; x < 60; x++) {
                    written_there = written_there || GetPixel(memory, x, y) != WHITE;
                }
            }
            for (int x = 0; x < 120; x++) {
                untouched = untouched && GetPixel(memory, x, 5) == WHITE;
            }
        }
        if (written_there && untouched) {
            checks |= APP_GUI_HOLLOW_PRINTED;
        }
        DeleteDC(memory);
        DeleteObject(bitmap);
    }

    hollow = 0;
    InvalidateRect(single, 0, 1);
    InvalidateRect(multi, 0, 1);
    pump();
    if (inside(screen, single) == BLUE && inside(screen, multi) == BLUE) {
        checks |= APP_GUI_HOLLOW_BRUSH;
    }
    ReleaseDC(0, screen);

    DestroyWindow(parent);
    DeleteObject(blue_brush);
    DeleteObject(parent_class.hbrBackground);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
