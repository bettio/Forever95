/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A control bar hidden and shown again as MFC's RecalcLayout does it, as
 * Paint's colour box goes and comes back: a frame holds a bottom dock with
 * the bar in it, two pixels past the dock's corner, and a tool dock beside;
 * the bar hidden, one batch makes the bottom dock nothing high and the tool
 * dock tall; the bar shown, one batch gives the bottom dock its height back
 * and the tool dock its own. Once painted, the bar shows its colour where
 * the tool dock had been too. It reports through its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall BeginDeferWindowPos(int nNumWindows);
__declspec(dllimport) void *__stdcall DeferWindowPos(void *hWinPosInfo, void *hWnd,
                                                    void *hWndInsertAfter, int x, int y, int cx,
                                                    int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall EndDeferWindowPos(void *hWinPosInfo);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_HIDEWINDOW 0x0080U
#define PM_REMOVE 0x0001U
#define COLOR_BTNFACE 15
#define BLUE 0x00FF0000UL

/* In the frame's client: the tool dock left, the bottom dock under it, the bar in that. */
#define TOOLS_WIDTH 60
#define DOCK_TOP 200
#define DOCK_HEIGHT 50
#define DOCK_WIDTH 300

static void pump(void)
{
    MSG message;
    int rounds = 0;

    while (rounds++ < 64 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static long __stdcall plain_proc(void *window, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void register_class(const char *name, void *brush)
{
    WNDCLASSA window_class = {0, (void *) plain_proc, 0, 0, 0, 0, 0, 0, 0, 0};

    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = brush;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/* Whether the bar shows blue across its left part, under where the tool dock reached. */
static int bar_blue(void *bar)
{
    void *screen = GetDC(0);
    RECT rect;
    int blue = 1;

    GetWindowRect(bar, &rect);
    for (long x = rect.left + 3; x < rect.left + TOOLS_WIDTH + 10; x += 4) {
        for (long y = rect.top + 3; y < rect.bottom - 2; y += 4) {
            blue = blue && GetPixel(screen, (int) x, (int) y) == BLUE;
        }
    }
    ReleaseDC(0, screen);

    return blue;
}

/* One batch, as RecalcLayout's: the bottom dock first, then the tool dock. */
static void lay_out(void *dock, void *tools, int dock_top, int dock_height)
{
    void *batch = BeginDeferWindowPos(2);

    batch = DeferWindowPos(batch, dock, 0, 0, dock_top, DOCK_WIDTH, dock_height,
                           SWP_NOZORDER | SWP_NOACTIVATE);
    batch = DeferWindowPos(batch, tools, 0, 0, 0, TOOLS_WIDTH, dock_top,
                           SWP_NOZORDER | SWP_NOACTIVATE);
    EndDeferWindowPos(batch);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *blue = CreateSolidBrush(BLUE);
    void *frame;
    void *dock;
    void *tools;
    void *bar;

    register_class("F95_FRAME", (void *) (COLOR_BTNFACE + 1));
    register_class("F95_DOCK", (void *) (COLOR_BTNFACE + 1));
    register_class("F95_BAR", blue);
    frame = CreateWindowExA(0, "F95_FRAME", "bars", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 360,
                            320, 0, 0, GetModuleHandleA(0), 0);
    dock = frame != 0 ? CreateWindowExA(0, "F95_DOCK", "",
                                        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                                        0, DOCK_TOP, DOCK_WIDTH, DOCK_HEIGHT, frame, (void *) 1,
                                        GetModuleHandleA(0), 0)
                      : 0;
    tools = frame != 0 ? CreateWindowExA(0, "F95_DOCK", "",
                                         WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                                         0, 0, TOOLS_WIDTH, DOCK_TOP, frame, (void *) 2,
                                         GetModuleHandleA(0), 0)
                       : 0;
    bar = dock != 0 ? CreateWindowExA(0, "F95_BAR", "", WS_CHILD | WS_VISIBLE, -2, -2,
                                      DOCK_WIDTH - 10, DOCK_HEIGHT + 2, dock, (void *) 3,
                                      GetModuleHandleA(0), 0)
                    : 0;
    if (frame == 0 || dock == 0 || tools == 0 || bar == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    UpdateWindow(frame);
    pump();
    if (bar_blue(bar)) {
        checks |= APP_GUI_BAR_FIRST;
    }

    SetWindowPos(bar, 0, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    lay_out(dock, tools, DOCK_TOP + DOCK_HEIGHT, 0);
    pump();

    SetWindowPos(bar, 0, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    lay_out(dock, tools, DOCK_TOP, DOCK_HEIGHT);
    pump();
    if (bar_blue(bar)) {
        checks |= APP_GUI_BAR_SHOWN;
    }

    DestroyWindow(frame);
    DeleteObject(blue);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
