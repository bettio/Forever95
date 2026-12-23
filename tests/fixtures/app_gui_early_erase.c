/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window erased before its paint comes. When it refuses, its paint asks again,
 * whether an erase was owed or not (PROVISIONAL). The erase draws inside what is
 * owed, not in its box. Under an open menu it is not undone by the pixels the
 * menu puts back as it closes, the place behind a child whose frame changes
 * there neither. And a window with no client at all is sent one paint, not one
 * after the other. One bit a rule, by the exit status (ADR-029).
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

#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_POPUP 0x80000000UL
#define WS_BORDER 0x00800000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_FRAMECHANGED 0x0020U
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_ENTERIDLE 0x0121U
#define PM_REMOVE 0x0001U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002UL
#define GCL_HBRBACKGROUND (-10)
#define RDW_VALIDATE 0x0008U
#define RDW_NOFRAME 0x0800U
#define WHITE 0x00FFFFFFUL
#define BLUE 0x00FF0000UL
/* GetPixel's answer for a point the DC does not reach. */
#define CLR_INVALID 0xFFFFFFFFUL
/* Paints a pump takes at most, for one that would never end. */
#define PAINTS_AT_MOST 5

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRgn(void *hWnd, void *hRgn, int bErase);
__declspec(dllimport) int __stdcall RedrawWindow(void *hWnd, const RECT *lprcUpdate,
                                                 void *hrgnUpdate, unsigned int flags);
__declspec(dllimport) unsigned long __stdcall SetClassLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const RECT *prcRect);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                    int nBottomRect);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

static const RECT some = {10, 10, 60, 40};
static const RECT more = {100, 50, 180, 90};

/* A point in no part of the two above, but in the box of both. */
#define BETWEEN_X 80
#define BETWEEN_Y 45
/* The child's place in the window, and a point of it that the menu covers. */
#define CHILD_X 120
#define CHILD_Y 60
#define UNDER_X 140
#define UNDER_Y 80

static void *window;
static void *child;
static void *menu;
static void *white;
static void *blue;
static int refusing;
static int erases;
static int paints;
static int asked;
/* What is done once, as the menu waits, and whether the menu lies over the point then. */
static void (*in_menu)(void);
static int covered;

static unsigned long pixel(int x, int y)
{
    void *dc = GetDC(window);
    unsigned long color = GetPixel(dc, x, y);

    ReleaseDC(window, dc);

    return color;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(hwnd, &paint);
        EndPaint(hwnd, &paint);
        paints++;
        asked = paint.fErase;
        return 0;
    }
    if (message == WM_ERASEBKGND && hwnd == window) {
        erases++;
        if (refusing) {
            return 0;
        }
    }
    /* The child draws nothing of itself: what is behind it shows. */
    if (message == WM_ERASEBKGND && hwnd == child) {
        return 1;
    }
    if (message == WM_ENTERIDLE && in_menu != 0) {
        void (*now)(void) = in_menu;

        in_menu = 0;
        covered = pixel(UNDER_X, UNDER_Y) == CLR_INVALID;
        now();
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *made(const char *title, unsigned long style, int x, int y, int width, int height,
                  void *parent)
{
    return CreateWindowExA(0, "F95_EARLY", title, style, x, y, width, height, parent, 0,
                           GetModuleHandleA(0), 0);
}

static void pump(void)
{
    MSG message;
    int left = PAINTS_AT_MOST;

    while (left > 0 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        left -= message.message == WM_PAINT;
        DispatchMessageA(&message);
    }
}

/* What the default erase fills the windows with from now on. */
static void set_ground(void *brush)
{
    SetClassLongA(window, GCL_HBRBACKGROUND, (long) brush);
}

/* The window whole again, on white. */
static void start(void)
{
    refusing = 0;
    set_ground(white);
    InvalidateRect(window, 0, 1);
    pump();
    erases = 0;
    paints = 0;
}

/* What is owed erased now, before any paint. */
static void erase_early(void)
{
    void *region = CreateRectRgn(0, 0, 0, 0);

    GetUpdateRgn(window, region, 1);
    DeleteObject(region);
}

static void change_frame(void *hwnd)
{
    SetWindowPos(hwnd, 0, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

/* Refused before the paint, the erase is asked for again by it; taken, it is not. */
static int refused(void)
{
    int ok;

    start();
    refusing = 1;
    InvalidateRect(window, &some, 1);
    erase_early();
    ok = erases == 1;
    pump();
    ok = ok && erases == 2 && paints == 1 && asked != 0;

    start();
    InvalidateRect(window, &some, 1);
    erase_early();
    ok = ok && erases == 1;
    pump();

    return ok && erases == 1 && paints == 1 && asked == 0;
}

/* The same of one that nothing had asked for, as a frame that changes sends it. */
static int refused_unasked(void)
{
    int ok;

    start();
    refusing = 1;
    change_frame(window);
    ok = erases == 1 && paints == 0;
    InvalidateRect(window, &some, 0);
    pump();

    return ok && erases == 2 && paints == 1 && asked != 0;
}

static int inside(void)
{
    start();
    set_ground(blue);
    InvalidateRect(window, &some, 1);
    InvalidateRect(window, &more, 1);
    erase_early();
    pump();

    return erases == 1 && pixel(some.left, some.top) == BLUE &&
           pixel(more.left, more.top) == BLUE && pixel(BETWEEN_X, BETWEEN_Y) == WHITE;
}

/* No paint is owed any more, for the frame neither: one would say by itself that it drew. */
static void settle(void *hwnd)
{
    RedrawWindow(hwnd, 0, 0, RDW_VALIDATE | RDW_NOFRAME);
}

static void erase_window(void)
{
    set_ground(blue);
    InvalidateRect(window, 0, 1);
    erase_early();
    settle(window);
}

static void erase_behind(void)
{
    set_ground(blue);
    change_frame(child);
    settle(child);
    settle(window);
}

/* What @p told has erased under an open menu is there once the menu is closed. */
static int under_menu(void (*told)(void))
{
    POINT at = {UNDER_X - 10, UNDER_Y - 10};
    int before;
    int unpainted;

    start();
    before = pixel(UNDER_X, UNDER_Y) == WHITE;
    covered = 0;
    in_menu = told;
    ClientToScreen(window, &at);
    TrackPopupMenu(menu, 0, (int) at.x, (int) at.y, 0, window, 0);
    unpainted = paints == 0;
    pump();

    return before && covered && unpainted && erases >= 1 && pixel(UNDER_X, UNDER_Y) == BLUE;
}

/* A window with a frame and no client is sent its paint once. */
static int no_client(void)
{
    void *flat;

    start();
    flat = made("flat", WS_POPUP | WS_BORDER, 400, 40, 60, 2, 0);
    ShowWindow(flat, SW_SHOW);
    pump();
    DestroyWindow(flat);

    return paints == 1;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0};
    unsigned long checks = 0;

    kind.lpfnWndProc = (void *) window_proc;
    kind.hInstance = GetModuleHandleA(0);
    kind.lpszClassName = "F95_EARLY";
    white = CreateSolidBrush(WHITE);
    blue = CreateSolidBrush(BLUE);
    kind.hbrBackground = white;
    menu = CreatePopupMenu();
    AppendMenuA(menu, 0, 1, "A menu over the child");
    AppendMenuA(menu, 0, 2, "and its second line");
    if (!RegisterClassA(&kind) ||
        (window = made("early", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, 0)) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);
    pump();

    checks |= refused() ? APP_GUI_EARLY_REFUSED : 0;
    checks |= refused_unasked() ? APP_GUI_EARLY_UNASKED : 0;
    checks |= inside() ? APP_GUI_EARLY_INSIDE : 0;
    checks |= under_menu(erase_window) ? APP_GUI_EARLY_MENU : 0;
    child = made("", WS_CHILD | WS_VISIBLE | WS_BORDER, CHILD_X, CHILD_Y, 60, 40, window);
    checks |= under_menu(erase_behind) ? APP_GUI_EARLY_BEHIND : 0;
    checks |= no_client() ? APP_GUI_EARLY_FLAT : 0;

    DestroyWindow(window);
    DestroyMenu(menu);
    DeleteObject(white);
    DeleteObject(blue);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
