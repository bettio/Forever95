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
 * styles give it.
 *
 * A window whose procedure leaves the rectangle as it came is all client,
 * though its style has a caption, as a player's is that draws its own
 * (Q100NCP cs0): made with no size, as that player makes it, and sized later;
 * a point where its caption would be is its client's, what its WM_PAINT
 * fills shows there, before and after DefWindowProcA is told WM_NCPAINT, and
 * a child at 0,0 is at its corner. Framed anew, it is told nothing to draw;
 * but one that had its styles' frame until then is painted over it. It is all
 * client again when another thread opens it, minimized by its own, though it
 * is not asked then: the taskbar's buttons open a program's windows so.
 *
 * Where a client goes on past its window's edge nothing shows: a child out there
 * is told to draw nothing when the one that lay over it moves away (PROVISIONAL).
 *
 * It reports what it found in its exit status (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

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
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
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
#define WS_CAPTION 0x00C00000UL
#define WS_BORDER 0x00800000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_SYSMENU 0x00080000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define PM_REMOVE 1
#define LONG_ENOUGH 20000UL
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_FRAMECHANGED 0x0020U
#define WM_PAINT 0x000FU
#define WM_GETTEXT 0x000DU
#define WM_ERASEBKGND 0x0014U
#define WM_NCCALCSIZE 0x0083U
#define WS_CLIPSIBLINGS 0x04000000UL
#define WM_NCHITTEST 0x0084U
#define WM_NCPAINT 0x0085U
#define HTCLIENT 1
#define WVR_ALIGNED 0xF0
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

static int ncpainted;
static int leaves_frame;
static int told_to_draw;
static int asked_title;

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

/* All client, whatever its style has: a player's window with a caption of its own. */
static long __stdcall whole_procedure(void *window, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_NCCALCSIZE && !leaves_frame) {
        return WVR_ALIGNED;
    }
    if (message == WM_NCPAINT || message == WM_ERASEBKGND || message == WM_PAINT) {
        told_to_draw++;
    }
    if (message == WM_GETTEXT) {
        asked_title++;
    }
    if (message == WM_PAINT) {
        return own_procedure(window, message, wparam, lparam);
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* A client that goes on 80 pixels past its window's right edge. */
static long __stdcall past_procedure(void *window, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    if (message == WM_NCCALCSIZE) {
        ((RECT *) lparam)->right += 80;
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* A window framed anew where it is: how much it is told to draw, by its paint too. */
static int told_as_framed(void *window)
{
    told_to_draw = 0;
    SetWindowPos(window, 0, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    UpdateWindow(window);

    return told_to_draw;
}

/* The same for a child that is all client, in a parent of @p style. */
static int told_as_child(unsigned long style)
{
    void *instance = GetModuleHandleA(0);
    void *holder = CreateWindowExA(0, "PlainFrame", "", WS_POPUP | WS_VISIBLE | style, 400, 100, 200,
                                   200, 0, 0, instance, 0);
    void *child = CreateWindowExA(0, "WholeClient", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10,
                                  120, 80, holder, (void *) 1, instance, 0);

    UpdateWindow(holder);
    UpdateWindow(child);

    int told = told_as_framed(child);

    DestroyWindow(holder);

    return told;
}

/* Whether the window shows blue at both corners and where a caption and a menu would be. */
static int all_blue(void *window)
{
    void *dc = GetWindowDC(window);
    int blue = GetPixel(dc, 0, 0) == BLUE && GetPixel(dc, 60, 10) == BLUE &&
               GetPixel(dc, 60, 28) == BLUE && GetPixel(dc, 119, 79) == BLUE;

    ReleaseDC(window, dc);

    return blue;
}

static unsigned long __stdcall open_it(void *window)
{
    ShowWindow(window, SW_RESTORE);

    return 0;
}

static int client_is(void *window, long width, long height, long x, long y)
{
    RECT client;
    POINT origin = {0, 0};

    return window != 0 && GetClientRect(window, &client) && ClientToScreen(window, &origin) &&
           client.left == 0 && client.top == 0 && client.right == width &&
           client.bottom == height && origin.x == x && origin.y == y;
}

/* Minimized here, opened by another thread, and as it was once this one looks at its messages. */
static int opened_by_another(void *window)
{
    MSG message;
    void *thread;

    ShowWindow(window, SW_MINIMIZE);
    if (!IsIconic(window)) {
        return 0;
    }
    thread = CreateThread(0, 0, (void *) open_it, window, 0, 0);
    if (WaitForSingleObject(thread, LONG_ENOUGH) != 0) {
        return 0;
    }
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }

    return !IsIconic(window) && client_is(window, 120, 80, 40, 200) && all_blue(window);
}

/* What a child past its parent's edge is told to draw once the one over it has moved in. */
static int told_past_edge(void *instance)
{
    unsigned long style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS;
    void *parent = CreateWindowExA(0, "PastFrame", "", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 300,
                                   300, 100, 60, 0, 0, instance, 0);
    void *over = CreateWindowExA(0, "PlainFrame", "", style, 110, 10, 30, 20, parent, (void *) 1,
                                 instance, 0);
    void *bare = CreateWindowExA(0, "WholeClient", "", style, 110, 10, 30, 20, parent, (void *) 2,
                                 instance, 0);
    int past = client_is(parent, 180, 60, 300, 300) && client_is(bare, 30, 20, 410, 310);

    UpdateWindow(bare);
    told_to_draw = 0;
    MoveWindow(over, 10, 10, 30, 20, 1);
    UpdateWindow(bare);
    DestroyWindow(parent);

    return past ? told_to_draw : -1;
}

void mainCRTStartup(void)
{
    void *instance = GetModuleHandleA(0);
    unsigned long checks = 0;
    WNDCLASSA own_class = {0};
    WNDCLASSA plain_class = {0};
    WNDCLASSA whole_class = {0};
    WNDCLASSA past_class = {0};

    own_class.lpfnWndProc = own_procedure;
    own_class.hInstance = instance;
    own_class.lpszClassName = "OwnFrame";
    plain_class.lpfnWndProc = DefWindowProcA;
    plain_class.hInstance = instance;
    plain_class.lpszClassName = "PlainFrame";
    whole_class.lpfnWndProc = whole_procedure;
    whole_class.hInstance = instance;
    whole_class.lpszClassName = "WholeClient";
    past_class.lpfnWndProc = past_procedure;
    past_class.hInstance = instance;
    past_class.lpszClassName = "PastFrame";
    if (RegisterClassA(&own_class) == 0 || RegisterClassA(&plain_class) == 0 ||
        RegisterClassA(&whole_class) == 0 || RegisterClassA(&past_class) == 0) {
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

    /* Made at 40,200 with no size, a caption and a menu, then 120x80: all of it is client. */
    void *menu = CreateMenu();

    AppendMenuA(menu, 0, 1, "Bar");

    void *whole = CreateWindowExA(0, "WholeClient", "Whole",
                                  WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 40, 200, 0, 0, 0, menu,
                                  instance, 0);
    int made = client_is(whole, 0, 0, 40, 200);

    SetWindowPos(whole, 0, 0, 0, 120, 80, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    void *corner = CreateWindowExA(0, "PlainFrame", "", WS_CHILD, 0, 0, 10, 10, whole, (void *) 1,
                                   instance, 0);

    if (made && client_is(whole, 120, 80, 40, 200) && client_is(corner, 10, 10, 40, 200)) {
        checks |= APP_OWN_FRAME_WHOLE;
    }

    /* Points where the caption would be, its menu bar and its left edge. */
    if (SendMessageA(whole, WM_NCHITTEST, 0, (210L << 16) | 100L) == HTCLIENT &&
        SendMessageA(whole, WM_NCHITTEST, 0, (228L << 16) | 50L) == HTCLIENT &&
        SendMessageA(whole, WM_NCHITTEST, 0, (260L << 16) | 40L) == HTCLIENT) {
        checks |= APP_OWN_FRAME_WHOLE_HIT;
    }

    /* Shown and painted; its frame drawn again by DefWindowProcA is no pixel, and asks no title. */
    ShowWindow(whole, SW_SHOW);
    UpdateWindow(whole);

    int blue = all_blue(whole);

    asked_title = 0;
    SendMessageA(whole, WM_NCPAINT, 1, 0);
    if (blue && all_blue(whole) && asked_title == 0) {
        checks |= APP_OWN_FRAME_WHOLE_PAINTED;
    }

    /* Framed anew where it is, it has nothing to draw, and neither has such a child. */
    if (told_as_framed(whole) == 0 && client_is(whole, 120, 80, 40, 200) &&
        told_as_child(0) == 0 && told_as_child(WS_CLIPCHILDREN) == 0) {
        checks |= APP_OWN_FRAME_WHOLE_REFRAMED;
    }
    if (opened_by_another(whole)) {
        checks |= APP_OWN_FRAME_WHOLE_OPENED;
    }
    DestroyWindow(whole);

    /* Its styles' frame at first, and none from the next time it is framed. */
    leaves_frame = 1;

    void *later = CreateWindowExA(0, "WholeClient", "Later", WS_CAPTION | WS_SYSMENU, 200, 200, 120,
                                  80, 0, 0, instance, 0);

    ShowWindow(later, SW_SHOW);
    UpdateWindow(later);

    int framed = !all_blue(later) && !client_is(later, 120, 80, 200, 200);

    leaves_frame = 0;
    if (told_as_framed(later) > 0 && framed && client_is(later, 120, 80, 200, 200) &&
        all_blue(later)) {
        checks |= APP_OWN_FRAME_WHOLE_LATER;
    }
    DestroyWindow(later);
    if (told_past_edge(instance) == 0) {
        checks |= APP_OWN_FRAME_PAST;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
