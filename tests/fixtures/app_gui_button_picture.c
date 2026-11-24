/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A push button with BS_BITMAP, as a taskbar's Start button is one: it
 * takes a bitmap with BM_SETIMAGE, answering the one it had, refuses an
 * icon, and answers BM_GETIMAGE with its bitmap. It draws the bitmap in its
 * middle instead of its text, and a pixel down and right while pushed.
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define BS_BITMAP 0x00000080UL
#define BM_SETSTATE 0x00F3U
#define BM_GETIMAGE 0x00F6U
#define BM_SETIMAGE 0x00F7U
#define IMAGE_BITMAP 0U
#define IMAGE_ICON 1U
#define PM_REMOVE 0x0001U
#define RED 0x000000FFUL

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Whether the pixel at x, y of the button is the bitmap's red. */
static int red_at(void *button, int x, int y)
{
    void *dc = GetDC(button);
    unsigned long pixel = GetPixel(dc, x, y);

    ReleaseDC(button, dc);

    return pixel == RED;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    RECT whole = {0, 0, 20, 10};
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_PICTURE";
    RegisterClassA(&window_class);

    void *frame = CreateWindowExA(0, "F95_PICTURE", "frame", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                  40, 240, 140, 0, 0, GetModuleHandleA(0), 0);
    void *button = CreateWindowExA(0, "Button", "Start", WS_CHILD | WS_VISIBLE | BS_BITMAP, 10, 10,
                                   60, 30, frame, (void *) 304, GetModuleHandleA(0), 0);
    void *screen = GetDC(button);
    void *bitmap = CreateCompatibleBitmap(screen, 20, 10);
    void *memory = CreateCompatibleDC(screen);
    void *brush = CreateSolidBrush(RED);
    void *old = SelectObject(memory, bitmap);

    FillRect(memory, &whole, brush);
    SelectObject(memory, old);
    DeleteDC(memory);
    DeleteObject(brush);
    ReleaseDC(button, screen);

    long first = SendMessageA(button, BM_SETIMAGE, IMAGE_BITMAP, (long) bitmap);
    long icon = SendMessageA(button, BM_SETIMAGE, IMAGE_ICON, (long) bitmap);
    long kept = SendMessageA(button, BM_GETIMAGE, IMAGE_BITMAP, 0);
    /* A button with neither style keeps no picture (PROVISIONAL, as the rest). */
    void *plain = CreateWindowExA(0, "Button", "Plain", WS_CHILD | WS_VISIBLE, 80, 10, 60, 30,
                                  frame, (void *) 305, GetModuleHandleA(0), 0);
    long plain_set = SendMessageA(plain, BM_SETIMAGE, IMAGE_BITMAP, (long) bitmap);
    long plain_kept = SendMessageA(plain, BM_GETIMAGE, IMAGE_BITMAP, 0);

    if (first == 0 && icon == 0 && kept == (long) bitmap && plain_set == 0 && plain_kept == 0) {
        checks |= APP_BUTTON_PICTURE_IMAGE;
    }

    /* The bitmap's 20x10 in the middle of 60x30: from 20,10 to 39,19. */
    UpdateWindow(button);
    pump();
    if (red_at(button, 20, 10) && red_at(button, 39, 19) && !red_at(button, 19, 10) &&
        !red_at(button, 40, 19)) {
        checks |= APP_BUTTON_PICTURE_DRAWN;
    }

    SendMessageA(button, BM_SETSTATE, 1, 0);
    UpdateWindow(button);
    pump();
    if (!red_at(button, 20, 10) && red_at(button, 21, 11) && red_at(button, 40, 20)) {
        checks |= APP_BUTTON_PICTURE_PUSHED;
    }

    DestroyWindow(frame);
    DeleteObject(bitmap);
    pump();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
