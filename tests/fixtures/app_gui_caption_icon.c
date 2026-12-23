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
 * answering only what the program set; a big one given beside it changes
 * nothing that shows. A dialog's frame has no icon, and its caption's left end
 * is caption, until the window or its class is given one (PROVISIONAL). The
 * icons are black and white, the class's black, the window's white. It reports
 * through its exit status (ADR-029).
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
#define WM_NCHITTEST 0x0084U
#define HTCAPTION 2
#define HTSYSMENU 3
#define WS_EX_DLGMODALFRAME 0x00000001UL
#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define ICON_SMALL 0U
#define ICON_BIG 1U
#define SM_CXDLGFRAME 7
#define SM_CYDLGFRAME 8
#define SM_CXFRAME 32
#define SM_CYFRAME 33
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
/* A 32x32 monochrome icon's mask and picture, four bytes a row. */
#define ICON_BYTES 128

static unsigned char opaque[ICON_BYTES];
static unsigned char dark[ICON_BYTES];
static unsigned char light[ICON_BYTES];

/* What is hit at the middle of the last window looked at's icon. */
static long icon_hit;

/* The middle of the caption's icon: 16x16 at the caption's (2, 1). */
static unsigned long icon_middle(void *window, int wide, int high)
{
    RECT frame;
    void *screen = GetDC(0);
    unsigned long colour;
    int x;
    int y;

    UpdateWindow(window);
    GetWindowRect(window, &frame);
    x = frame.left + GetSystemMetrics(wide) + 2 + 8;
    y = frame.top + GetSystemMetrics(high) + 1 + 8;
    colour = GetPixel(screen, x, y);
    icon_hit = SendMessageA(window, WM_NCHITTEST, 0, (y << 16) | x);
    ReleaseDC(0, screen);

    return colour;
}

static unsigned long sizing_middle(void *window)
{
    return icon_middle(window, SM_CXFRAME, SM_CYFRAME);
}

static unsigned long modal_middle(void *window)
{
    return icon_middle(window, SM_CXDLGFRAME, SM_CYDLGFRAME);
}

/* A dialog's frame round a window with no title, whose ink would lie where an icon does. */
static void *modal_window(const char *kind, int y)
{
    return CreateWindowExA(WS_EX_DLGMODALFRAME, kind, "",
                           WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 40, y, 240, 80, 0, 0,
                           GetModuleHandleA(0), 0);
}

static int without_icon(void *window)
{
    unsigned long colour = modal_middle(window);

    return colour != BLACK && colour != WHITE && icon_hit == HTCAPTION;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_PLAIN"};
    unsigned long checks = 0;
    void *black;
    void *white;
    void *window;
    void *modal;
    int index;

    for (index = 0; index < ICON_BYTES; index++) {
        opaque[index] = 0;
        dark[index] = 0;
        light[index] = 0xFF;
    }
    black = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, opaque, dark);
    white = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, opaque, light);
    (void) RegisterClassA(&kind);
    kind.hIcon = black;
    kind.lpszClassName = "F95_ICONS";
    (void) RegisterClassA(&kind);
    window = CreateWindowExA(0, "F95_ICONS", "Icons", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             240, 120, 0, 0, GetModuleHandleA(0), 0);
    if (black == 0 || white == 0 || window == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (sizing_middle(window) == BLACK && icon_hit == HTSYSMENU) {
        checks |= APP_GUI_CAPTION_ICON_CLASS;
    }
    (void) SendMessageA(window, WM_SETICON, ICON_BIG, (long) white);
    if (sizing_middle(window) == WHITE) {
        checks |= APP_GUI_CAPTION_ICON_BIG;
    }
    if (SendMessageA(window, WM_GETICON, ICON_SMALL, 0) == 0 &&
        SendMessageA(window, WM_GETICON, ICON_BIG, 0) == (long) white) {
        checks |= APP_GUI_CAPTION_ICON_ASKED;
    }
    (void) SendMessageA(window, WM_SETICON, ICON_SMALL, (long) black);
    if (sizing_middle(window) == BLACK) {
        checks |= APP_GUI_CAPTION_ICON_SMALL;
    }
    if (SendMessageA(window, WM_SETICON, ICON_BIG, (long) black) == (long) white &&
        SendMessageA(window, WM_SETICON, ICON_BIG, (long) white) == (long) black &&
        sizing_middle(window) == BLACK) {
        checks |= APP_GUI_CAPTION_ICON_BESIDE;
    }
    (void) DestroyWindow(window);

    modal = modal_window("F95_PLAIN", 40);
    if (without_icon(modal)) {
        checks |= APP_GUI_CAPTION_ICON_MODAL;
    }
    (void) SendMessageA(modal, WM_SETICON, ICON_BIG, (long) white);
    if (modal_middle(modal) == WHITE && icon_hit == HTSYSMENU) {
        checks |= APP_GUI_CAPTION_ICON_MODAL_GIVEN;
    }
    if (SendMessageA(modal, WM_SETICON, ICON_BIG, 0) == (long) white && without_icon(modal)) {
        checks |= APP_GUI_CAPTION_ICON_MODAL_TAKEN;
    }
    (void) DestroyWindow(modal);
    modal = modal_window("F95_ICONS", 40);
    if (modal_middle(modal) == BLACK && icon_hit == HTSYSMENU) {
        checks |= APP_GUI_CAPTION_ICON_MODAL_CLASS;
    }
    (void) DestroyWindow(modal);
    (void) DestroyIcon(white);
    (void) DestroyIcon(black);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
