/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window shown or hidden by a SetWindowPos that moves, sizes or raises it
 * too is told all of it, as one placed where it shows is (Q41MDIB, max_next):
 * where it is asked to go, which its program may change, its client reckoned,
 * and then where it went, with WM_MOVE and WM_SIZE after it. One shown where
 * it was is told no more than that it shows. What one hidden leaves is painted
 * where it was, not where it goes. It reports what it found in its exit status
 * (ADR-029).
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
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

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
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetStockObject(int i);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_VISIBLE 0x10000000UL
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_HIDEWINDOW 0x0080U
#define SWP_NOCLIENTSIZE 0x0800U
#define SWP_NOCLIENTMOVE 0x1000U
#define QUIETLY (SWP_NOZORDER | SWP_NOACTIVATE)
#define HWND_BOTTOM ((void *) 1)
#define GW_HWNDNEXT 2U
#define GW_CHILD 5U
#define WHITE_BRUSH 0
#define BLACK_BRUSH 4
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_CHILDACTIVATE 0x0022U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCCALCSIZE 0x0083U

/* What the traced window heard of its placement, in order, and with what. */
#define HEARD_MOST 12
static void *traced;
static unsigned int heard[HEARD_MOST];
static int heard_count;
static WINDOWPOS asked;
static WINDOWPOS placed;
static long sized_to;
static long moved_to;
static int activated;
/* The height its program gives itself while it is asked, or 0. */
static int own_height;

static void hear(unsigned int message)
{
    if (heard_count < HEARD_MOST) {
        heard[heard_count] = message;
    }
    heard_count++;
}

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (window != 0 && window == traced) {
        if (message == WM_WINDOWPOSCHANGING) {
            hear(message);
            asked = *(const WINDOWPOS *) lparam;
            if (own_height != 0) {
                ((WINDOWPOS *) lparam)->cy = own_height;
            }
        } else if (message == WM_WINDOWPOSCHANGED) {
            hear(message);
            placed = *(const WINDOWPOS *) lparam;
        } else if (message == WM_CHILDACTIVATE) {
            activated++;
        } else if (message == WM_NCCALCSIZE || message == WM_SIZE || message == WM_MOVE) {
            hear(message);
            if (message == WM_SIZE) {
                sized_to = lparam;
            } else if (message == WM_MOVE) {
                moved_to = lparam;
            }
        }
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void place(void *window, void *after, int x, int y, int cx, int cy, unsigned int flags)
{
    traced = window;
    heard_count = 0;
    activated = 0;
    sized_to = -1;
    moved_to = -1;
    SetWindowPos(window, after, x, y, cx, cy, flags);
    traced = 0;
}

static void show(void *window, int x, int y, int cx, int cy, unsigned int flags)
{
    place(window, 0, x, y, cx, cy, flags | SWP_SHOWWINDOW);
}

static void hide(void *window)
{
    place(window, 0, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | QUIETLY);
}

static unsigned long screen_pixel(int x, int y)
{
    void *dc = GetDC(0);
    unsigned long pixel = GetPixel(dc, x, y);

    ReleaseDC(0, dc);

    return pixel;
}

static int heard_are(int count, unsigned int first, unsigned int second, unsigned int third,
                     unsigned int fourth, unsigned int fifth)
{
    const unsigned int wanted[5] = {first, second, third, fourth, fifth};
    int index;

    for (index = 0; index < count; index++) {
        if (heard[index] != wanted[index]) {
            return 0;
        }
    }

    return heard_count == count;
}

/* A window with no frame, so that its client is its window. */
static int told_all(int x, int y, int cx, int cy, unsigned int flags)
{
    return heard_are(5, WM_WINDOWPOSCHANGING, WM_NCCALCSIZE, WM_WINDOWPOSCHANGED, WM_MOVE,
                     WM_SIZE) &&
           asked.x == x && asked.y == y && asked.cx == cx && asked.flags == (flags | QUIETLY) &&
           placed.x == x && placed.y == y && placed.cx == cx && placed.cy == cy &&
           placed.flags == (flags | QUIETLY) && moved_to == ((long) y << 16 | x) &&
           sized_to == ((long) cy << 16 | cx);
}

static int shown_there(void *window, int x, int y, int cx, int cy)
{
    return IsWindowVisible(window) && told_all(x, y, cx, cy, SWP_SHOWWINDOW);
}

static int at_bottom(void *parent, void *window)
{
    return GetWindow(window, GW_HWNDNEXT) == 0 && GetWindow(parent, GW_CHILD) != window;
}

/* A window that does not show, at the bottom of its siblings, shown there and on their top. */
static int comes_up(void *parent, void *window)
{
    unsigned int still = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
    int under;

    place(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_HIDEWINDOW | still);
    under = !IsWindowVisible(window) && at_bottom(parent, window);
    place(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_SHOWWINDOW | still);
    under = under && IsWindowVisible(window) && at_bottom(parent, window);
    hide(window);
    show(window, 0, 0, 0, 0, still);

    return under && IsWindowVisible(window) && GetWindow(parent, GW_CHILD) == window &&
           placed.flags == (SWP_SHOWWINDOW | still | SWP_NOCLIENTSIZE | SWP_NOCLIENTMOVE);
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    void *instance = GetModuleHandleA(0);
    void *popup;
    void *parent;
    void *clipping;
    void *child;
    void *clipped;
    RECT rect;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = instance;
    window_class.hbrBackground = GetStockObject(WHITE_BRUSH);
    window_class.lpszClassName = "ShownPlaced";
    RegisterClassA(&window_class);
    window_class.hbrBackground = GetStockObject(BLACK_BRUSH);
    window_class.lpszClassName = "ShownPlacedDark";
    RegisterClassA(&window_class);
    parent = CreateWindowExA(0, "ShownPlaced", "parent", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 40,
                             300, 300, 0, 0, instance, 0);
    clipping = CreateWindowExA(0, "ShownPlaced", "clipping",
                               WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 20, 240, 260,
                               200, 0, 0, instance, 0);
    popup =
        CreateWindowExA(0, "ShownPlacedDark", "popup", WS_POPUP, 0, 0, 0, 0, 0, 0, instance, 0);
    child = CreateWindowExA(0, "ShownPlaced", "child", WS_CHILD, 0, 0, 0, 0, parent, (void *) 1,
                            instance, 0);
    clipped = CreateWindowExA(0, "ShownPlaced", "clipped", WS_CHILD, 0, 0, 0, 0, clipping,
                              (void *) 2, instance, 0);
    CreateWindowExA(0, "ShownPlaced", "beside", WS_CHILD | WS_VISIBLE, 10, 10, 60, 60, parent,
                    (void *) 3, instance, 0);
    CreateWindowExA(0, "ShownPlaced", "beside", WS_CHILD | WS_VISIBLE, 10, 10, 60, 60, clipping,
                    (void *) 4, instance, 0);

    show(popup, 60, 50, 200, 120, QUIETLY);
    if (shown_there(popup, 60, 50, 200, 120)) {
        checks |= APP_SHOWN_TOP;
    }
    show(child, 20, 30, 80, 60, QUIETLY);
    if (shown_there(child, 20, 30, 80, 60)) {
        checks |= APP_SHOWN_CHILD;
    }
    show(clipped, 10, 15, 70, 40, QUIETLY);
    if (shown_there(clipped, 10, 15, 70, 40)) {
        checks |= APP_SHOWN_CLIPPED;
    }

    /* Asked, its program takes another height, and is told that one. */
    hide(popup);
    own_height = 90;
    show(popup, 70, 60, 210, 140, QUIETLY);
    own_height = 0;
    if (shown_there(popup, 70, 60, 210, 90) && asked.cy == 140 && GetWindowRect(popup, &rect) &&
        rect.right - rect.left == 210 && rect.bottom - rect.top == 90) {
        checks |= APP_SHOWN_ITS_OWN;
    }

    /* Moved alone, it is not reckoned again; and one shown where it was hears of no change. */
    hide(popup);
    show(popup, 80, 70, 0, 0, QUIETLY | SWP_NOSIZE);
    if (IsWindowVisible(popup) &&
        heard_are(3, WM_WINDOWPOSCHANGING, WM_WINDOWPOSCHANGED, WM_MOVE, 0, 0) &&
        moved_to == (70L << 16 | 80) &&
        placed.flags == (SWP_SHOWWINDOW | QUIETLY | SWP_NOSIZE | SWP_NOCLIENTSIZE)) {
        checks |= APP_SHOWN_MOVED;
    }
    hide(popup);
    show(popup, 0, 0, 0, 0, QUIETLY | SWP_NOMOVE | SWP_NOSIZE);
    if (IsWindowVisible(popup) &&
        heard_are(2, WM_WINDOWPOSCHANGING, WM_WINDOWPOSCHANGED, 0, 0, 0) &&
        placed.flags == (SWP_SHOWWINDOW | QUIETLY | SWP_NOMOVE | SWP_NOSIZE | SWP_NOCLIENTSIZE |
                         SWP_NOCLIENTMOVE)) {
        checks |= APP_SHOWN_IN_PLACE;
    }

    /* In the order too, which one hidden takes as well; and a child is told of its activation. */
    if (comes_up(parent, child) && comes_up(clipping, clipped)) {
        checks |= APP_SHOWN_ON_TOP;
    }
    hide(child);
    show(child, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
    if (activated == 1) {
        hide(clipped);
        show(clipped, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
        if (activated == 1) {
            checks |= APP_SHOWN_ACTIVE;
        }
    }

    /*
     * Hidden and placed at once: gone from where it was, and there when it is shown again. The
     * window under it is painted first: what it still owed would be erased with what is uncovered.
     */
    show(popup, 400, 150, 100, 100, QUIETLY);
    hide(popup);
    show(popup, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    UpdateWindow(parent);
    if (screen_pixel(450, 200) == BLACK) {
        place(popup, 0, 420, 170, 50, 40, SWP_HIDEWINDOW | QUIETLY);
        if (!IsWindowVisible(popup) && told_all(420, 170, 50, 40, SWP_HIDEWINDOW) &&
            screen_pixel(405, 155) == WHITE && screen_pixel(450, 200) == WHITE &&
            screen_pixel(495, 245) == WHITE && GetWindowRect(popup, &rect) && rect.left == 420 &&
            rect.top == 170 && rect.right == 470 && rect.bottom == 210) {
            checks |= APP_SHOWN_HIDDEN;
        }
    }

    DestroyWindow(popup);
    DestroyWindow(clipping);
    DestroyWindow(parent);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
