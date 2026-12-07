/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The icon a window's caption shows once WM_SETICON has given it a big icon
 * and no small one: the big icon's small picture, not its class's small icon,
 * as WordPad's caption showed its document's icon on Windows 95 (run 12's
 * WordPad shots). A small icon of its own wins again, and WM_GETICON keeps
 * answering only what the program set. The icons are black and white, the
 * class's black, the window's white. It reports through its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                 unsigned char cPlanes, unsigned char cBitsPixel,
                                                 const unsigned char *lpbANDbits,
                                                 const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_GETICON 0x007FU
#define WM_SETICON 0x0080U
#define ICON_SMALL 0U
#define ICON_BIG 1U
#define SM_CXFRAME 32
#define SM_CYFRAME 33
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
/* A 32x32 monochrome icon's mask and picture, four bytes a row. */
#define ICON_BYTES 128

static unsigned char opaque[ICON_BYTES];
static unsigned char dark[ICON_BYTES];
static unsigned char light[ICON_BYTES];

/* The middle of the caption's icon: 16x16 at the caption's (2, 1). */
static unsigned long icon_middle(void *window)
{
    RECT frame;
    void *screen = GetDC(0);
    unsigned long colour;

    UpdateWindow(window);
    GetWindowRect(window, &frame);
    colour = GetPixel(screen, frame.left + GetSystemMetrics(SM_CXFRAME) + 2 + 8,
                      frame.top + GetSystemMetrics(SM_CYFRAME) + 1 + 8);
    ReleaseDC(0, screen);

    return colour;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_ICONS"};
    unsigned long checks = 0;
    void *black;
    void *white;
    void *window;
    int index;

    for (index = 0; index < ICON_BYTES; index++) {
        opaque[index] = 0;
        dark[index] = 0;
        light[index] = 0xFF;
    }
    black = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, opaque, dark);
    white = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, opaque, light);
    kind.hIcon = black;
    (void) RegisterClassA(&kind);
    window = CreateWindowExA(0, "F95_ICONS", "Icons", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             240, 120, 0, 0, GetModuleHandleA(0), 0);
    if (black == 0 || white == 0 || window == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (icon_middle(window) == BLACK) {
        checks |= APP_GUI_CAPTION_ICON_CLASS;
    }
    (void) SendMessageA(window, WM_SETICON, ICON_BIG, (long) white);
    if (icon_middle(window) == WHITE) {
        checks |= APP_GUI_CAPTION_ICON_BIG;
    }
    if (SendMessageA(window, WM_GETICON, ICON_SMALL, 0) == 0 &&
        SendMessageA(window, WM_GETICON, ICON_BIG, 0) == (long) white) {
        checks |= APP_GUI_CAPTION_ICON_ASKED;
    }
    (void) SendMessageA(window, WM_SETICON, ICON_SMALL, (long) black);
    if (icon_middle(window) == BLACK) {
        checks |= APP_GUI_CAPTION_ICON_SMALL;
    }
    (void) DestroyWindow(window);
    (void) DestroyIcon(white);
    (void) DestroyIcon(black);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
