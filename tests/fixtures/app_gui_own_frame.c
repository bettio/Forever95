/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A frame a window keeps of its own (ADR-235): a window whose procedure
 * answers WM_NCCALCSIZE with DefWindowProcA's client less 2 at its top and 1
 * at its left, as COMCTL32's toolbar keeps room for its divider (run 11's
 * SHOTSW14), has that client when it is made, as a pop-up and as a child,
 * and again once it is moved and sized; told WM_NCPAINT, what it draws there
 * through GetWindowDC stays outside its client, which its WM_PAINT fills. A
 * window that leaves the answer to DefWindowProcA keeps the client its
 * styles give it. It reports what it found in its exit status (ADR-029).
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
    long x;
    long y;
} POINT;

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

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
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_PAINT 0x000FU
#define WM_NCCALCSIZE 0x0083U
#define WM_NCPAINT 0x0085U
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

static int ncpainted;

static long __stdcall own_procedure(void *window, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    if (message == WM_NCCALCSIZE) {
        long result = DefWindowProcA(window, message, wparam, lparam);
        RECT *client = (RECT *) lparam;

        client->top += 2;
        client->left += 1;
        return result;
    }
    if (message == WM_NCPAINT) {
        void *dc = GetWindowDC(window);
        void *red = CreateSolidBrush(RED);
        RECT top = {0, 0, 400, 2};

        FillRect(dc, &top, red);
        DeleteObject(red);
        ReleaseDC(window, dc);
        ncpainted++;
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        void *dc = BeginPaint(window, &paint);
        void *blue = CreateSolidBrush(BLUE);
        RECT all = {0, 0, 400, 400};

        FillRect(dc, &all, blue);
        DeleteObject(blue);
        EndPaint(window, &paint);
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static int client_is(void *window, long width, long height, long x, long y)
{
    RECT client;
    POINT origin = {0, 0};

    return window != 0 && GetClientRect(window, &client) && ClientToScreen(window, &origin) &&
           client.left == 0 && client.top == 0 && client.right == width &&
           client.bottom == height && origin.x == x && origin.y == y;
}

void mainCRTStartup(void)
{
    void *instance = GetModuleHandleA(0);
    unsigned long checks = 0;
    WNDCLASSA own_class = {0};
    WNDCLASSA plain_class = {0};

    own_class.lpfnWndProc = own_procedure;
    own_class.hInstance = instance;
    own_class.lpszClassName = "OwnFrame";
    plain_class.lpfnWndProc = DefWindowProcA;
    plain_class.hInstance = instance;
    plain_class.lpszClassName = "PlainFrame";
    if (RegisterClassA(&own_class) == 0 || RegisterClassA(&plain_class) == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    /* A pop-up of 100x50 at 10,10: 99x48 from 11,12. */
    void *popup = CreateWindowExA(0, "OwnFrame", "", WS_POPUP | WS_VISIBLE, 10, 10, 100, 50, 0, 0,
                                  instance, 0);

    if (client_is(popup, 99, 48, 11, 12)) {
        checks |= APP_OWN_FRAME_MADE;
    }

    /* A child of 80x28 at 5,5 in a plain parent at 200,100: 79x26 from 206,107. */
    void *parent = CreateWindowExA(0, "PlainFrame", "", WS_POPUP | WS_VISIBLE, 200, 100, 300, 200,
                                   0, 0, instance, 0);
    void *child = CreateWindowExA(0, "OwnFrame", "", WS_CHILD | WS_VISIBLE, 5, 5, 80, 28, parent,
                                  (void *) 1, instance, 0);

    if (client_is(child, 79, 26, 206, 107) && client_is(parent, 300, 200, 200, 100)) {
        checks |= APP_OWN_FRAME_CHILD;
    }

    /* Moved to 7,9 and sized 120x40: 119x38 from 208,111. */
    MoveWindow(child, 7, 9, 120, 40, 1);
    if (client_is(child, 119, 38, 208, 111)) {
        checks |= APP_OWN_FRAME_MOVED;
    }

    /* Its frame's red at the top, outside the client's blue. */
    ncpainted = 0;
    UpdateWindow(child);

    void *window_dc = GetWindowDC(child);
    unsigned long top = GetPixel(window_dc, 20, 1);
    unsigned long below = GetPixel(window_dc, 20, 2);
    unsigned long side = GetPixel(window_dc, 0, 10);

    ReleaseDC(child, window_dc);
    if (ncpainted > 0 && top == RED && below == BLUE && side != BLUE) {
        checks |= APP_OWN_FRAME_PAINTED;
    }

    DestroyWindow(child);
    DestroyWindow(parent);
    DestroyWindow(popup);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
