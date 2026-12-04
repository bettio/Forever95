/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Saved bits that went stale (ADR-107): a pop-up of a CS_SAVEBITS class keeps
 * the pixels under it as it is shown, and puts them back when it goes, so
 * that the windows it covered need not paint. A window under it that painted
 * meanwhile, clipped by it, must not get the old pixels back: one shown under
 * it after it kept them ("shown"), and one whose paint was still owed when it
 * kept them ("owed"), as the shell's group window was under WinRAR's
 * installer's last box. A window that did not change under it gets its
 * pixels back and paints nothing ("kept"). Each way of painting counts on
 * its own: a paint whose update lies all under the pop-up, so that it draws
 * nothing ("painted"); a background its window's class draws, the window
 * validating its paint without drawing ("erased"); a caption, all that a
 * window shows under it ("frame"); and the desktop, where a window under it
 * went ("desktop"). A pop-up SetWindowPos shows keeps its bits and gives them
 * back as it hides it ("swp"), as COMCTL32's tooltips come and go, and one
 * ShowWindow showed gives them back to SetWindowPos's hide, its slot free
 * again ("swp_hide"). What a window draws through GetDC under the pop-up,
 * which clips it there ("getdc"), and a window moved further under it
 * ("carried") make the bits stale; a pop-up moved while it keeps them gives
 * its slot back ("moved"); and a
 * window above the pop-up keeps its pixels as the pop-up goes ("above"). It
 * reports what it found in its exit status (ADR-029).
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
    long pt_x;
    long pt_y;
} MSG;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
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
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall ValidateRect(void *hWnd, const RECT *lpRect);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, void *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CAPTION 0x00C00000UL
#define WS_EX_TOPMOST 0x00000008UL
#define CS_SAVEBITS 0x0800U
#define WM_PAINT 0x000FU
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_HIDEWINDOW 0x0080U
#define SWP_IN_PLACE (SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE)
#define SWP_MOVE_ONLY (SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE)
#define PM_REMOVE 0x0001U
#define RED 0x000000FFUL
#define GREEN 0x0000FF00UL
#define BLUE 0x00FF0000UL
#define YELLOW 0x0000FFFFUL

/*
 * The frame at 100,100, 300x200, all its client one child; the pop-up from
 * 300,150 to 450,250, over the frame's right part, and a point under both.
 */
#define FRAME_X 100
#define FRAME_Y 100
#define BOX_X 300
#define BOX_Y 150
#define UNDER_X 350
#define UNDER_Y 200
#define POLL_MS 20UL

/* What the painted windows fill their paint with: red, then green. */
static void *ink;
static int paints;

static long __stdcall painted_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                        long lParam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        void *dc = BeginPaint(hwnd, &paint);

        if (dc != 0) {
            FillRect(dc, &paint.rcPaint, ink);
            EndPaint(hwnd, &paint);
        }
        paints++;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

/* Its class's yellow background is all it shows: its paint is validated, not drawn. */
static long __stdcall erased_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                       long lParam)
{
    if (message == WM_PAINT) {
        ValidateRect(hwnd, 0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void pump(unsigned long milliseconds)
{
    MSG message;

    for (unsigned long waited = 0; waited < milliseconds; waited += POLL_MS) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(POLL_MS);
    }
}

static void register_class(const char *name, unsigned int style, void *procedure, void *brush)
{
    WNDCLASSA window_class = {0};

    window_class.style = style;
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = brush;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/* The pop-up keeping its bits, above every window made after it. */
static void *box(void)
{
    void *window = CreateWindowExA(WS_EX_TOPMOST, "StaleBox", "", WS_POPUP | WS_VISIBLE, BOX_X,
                                   BOX_Y, 150, 100, 0, 0, GetModuleHandleA(0), 0);

    UpdateWindow(window);

    return window;
}

/* The frame and its child, which paints itself red. */
static void *frame(void **child)
{
    void *made = CreateWindowExA(0, "StaleFrame", "Under",
                                 WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, FRAME_X,
                                 FRAME_Y, 300, 200, 0, 0, GetModuleHandleA(0), 0);

    *child = CreateWindowExA(0, "StalePainted", "", WS_CHILD | WS_VISIBLE, 0, 0, 2000, 2000, made,
                             (void *) 1, GetModuleHandleA(0), 0);

    return made;
}

/* What the screen shows at a point. */
static unsigned long screen(int x, int y)
{
    void *dc = GetDC(0);
    unsigned long colour = GetPixel(dc, x, y);

    ReleaseDC(0, dc);

    return colour;
}

/* The pop-up keeping bits while each case changes what lies under it. */
static void *keeping;

static void box_up(void)
{
    keeping = box();
    pump(200);
}

static void box_gone(void)
{
    DestroyWindow(keeping);
    pump(300);
}

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *child;
    void *made;
    void *other;
    int before;
    RECT spot;
    void *dc;

    ink = CreateSolidBrush(RED);
    register_class("StaleBox", CS_SAVEBITS, DefWindowProcA, CreateSolidBrush(BLUE));
    register_class("StaleFrame", 0, DefWindowProcA, CreateSolidBrush(0x00C0C0C0UL));
    register_class("StalePainted", 0, painted_procedure, 0);
    register_class("StaleErased", 0, erased_procedure, CreateSolidBrush(YELLOW));

    /* Shown under the pop-up after it kept the bits. */
    box_up();
    made = frame(&child);
    pump(200);
    box_gone();
    if (screen(UNDER_X, UNDER_Y) == RED) {
        checks |= APP_SAVED_BITS_STALE_SHOWN;
    }
    DestroyWindow(made);
    pump(100);

    /* Shown first, but painted only once the pop-up kept the bits. */
    made = frame(&child);
    box_up();
    box_gone();
    if (screen(UNDER_X, UNDER_Y) == RED) {
        checks |= APP_SAVED_BITS_STALE_OWED;
    }
    DestroyWindow(made);
    pump(100);

    /* Nothing changed under it: the bits come back, and nothing paints. */
    made = frame(&child);
    pump(200);
    before = paints;
    box_up();
    box_gone();
    if (paints == before && screen(UNDER_X, UNDER_Y) == RED) {
        checks |= APP_SAVED_BITS_STALE_KEPT;
    }

    /*
     * The child turned green and asked to paint only under the pop-up, with
     * no erase: its paint draws nothing, the update all covered.
     */
    box_up();
    GetWindowRect(child, &spot);
    spot = (RECT) {UNDER_X - 10 - spot.left, UNDER_Y - 10 - spot.top, UNDER_X + 10 - spot.left,
                   UNDER_Y + 10 - spot.top};
    ink = CreateSolidBrush(GREEN);
    InvalidateRect(child, &spot, 0);
    pump(200);
    box_gone();
    if (screen(UNDER_X, UNDER_Y) == GREEN) {
        checks |= APP_SAVED_BITS_STALE_PAINTED;
    }

    /* A window that shows only its class's background, shown under the pop-up. */
    box_up();
    other = CreateWindowExA(0, "StaleErased", "", WS_POPUP | WS_VISIBLE, 280, 170, 100, 60, 0, 0,
                            GetModuleHandleA(0), 0);
    pump(200);
    box_gone();
    if (screen(UNDER_X - 10, UNDER_Y) == YELLOW) {
        checks |= APP_SAVED_BITS_STALE_ERASED;
    }
    DestroyWindow(other);
    pump(100);

    /*
     * A captioned window whose client starts where the pop-up ends, so that
     * only its caption shows under it: the caption under it as beside it.
     */
    box_up();
    other = CreateWindowExA(0, "StaleFrame", "", WS_POPUP | WS_CAPTION | WS_VISIBLE, 160, 230, 150,
                            100, 0, 0, GetModuleHandleA(0), 0);
    pump(200);
    box_gone();
    if (screen(305, 240) == screen(250, 240) && screen(305, 240) != RED &&
        screen(305, 240) != GREEN) {
        checks |= APP_SAVED_BITS_STALE_FRAME;
    }
    DestroyWindow(other);
    DestroyWindow(made);
    pump(100);

    /* A window under the pop-up gone while it is up: the desktop there, as elsewhere. */
    other = CreateWindowExA(0, "StaleErased", "", WS_POPUP | WS_VISIBLE, 280, 160, 100, 80, 0, 0,
                            GetModuleHandleA(0), 0);
    pump(200);
    box_up();
    DestroyWindow(other);
    pump(200);
    box_gone();
    if (screen(UNDER_X - 10, UNDER_Y) == screen(5, 5) && screen(5, 5) != YELLOW) {
        checks |= APP_SAVED_BITS_STALE_DESKTOP;
    }

    /* A frame of its own for the rest, its child red to start with. */
    ink = CreateSolidBrush(RED);
    made = frame(&child);
    pump(200);

    /* The child, turned green through GetDC all under the pop-up, which clipped it. */
    box_up();
    ink = CreateSolidBrush(GREEN);
    GetWindowRect(child, &spot);
    spot = (RECT) {UNDER_X - 20 - spot.left, UNDER_Y - 20 - spot.top, UNDER_X + 20 - spot.left,
                   UNDER_Y + 20 - spot.top};
    dc = GetDC(child);
    FillRect(dc, &spot, ink);
    ReleaseDC(child, dc);
    pump(100);
    box_gone();
    if (screen(UNDER_X, UNDER_Y) == GREEN) {
        checks |= APP_SAVED_BITS_STALE_GETDC;
    }

    /*
     * A line drawn through GetDC from right to left, all under the pop-up,
     * which clipped it: what lies under the pop-up there is stale, painted
     * again as the pop-up goes, in the child's colour of then, and not put
     * back as it was kept.
     */
    box_up();
    GetWindowRect(child, &spot);
    dc = GetDC(child);
    MoveToEx(dc, UNDER_X + 15 - spot.left, UNDER_Y + 10 - spot.top, 0);
    LineTo(dc, UNDER_X - 15 - spot.left, UNDER_Y + 10 - spot.top);
    ReleaseDC(child, dc);
    ink = CreateSolidBrush(BLUE);
    pump(100);
    box_gone();
    for (int below = 4; below <= 16; below++) {
        if (screen(UNDER_X, UNDER_Y + below) == BLUE) {
            checks |= APP_SAVED_BITS_STALE_REVERSED;
        }
    }
    ink = CreateSolidBrush(GREEN);

    /* A window shown above the pop-up keeps its own pixels as the pop-up goes. */
    box_up();
    other = CreateWindowExA(WS_EX_TOPMOST, "StaleErased", "", WS_POPUP | WS_VISIBLE, UNDER_X - 20,
                            UNDER_Y - 20, 40, 40, 0, 0, GetModuleHandleA(0), 0);
    pump(200);
    box_gone();
    if (screen(UNDER_X, UNDER_Y) == YELLOW) {
        checks |= APP_SAVED_BITS_STALE_ABOVE;
    }
    DestroyWindow(other);
    pump(200);

    /* A window under the pop-up moved further under it: it shows where it went. */
    box_up();
    other = CreateWindowExA(0, "StaleErased", "", WS_POPUP | WS_VISIBLE, BOX_X - 50, UNDER_Y - 20,
                            80, 40, 0, 0, GetModuleHandleA(0), 0);
    pump(200);
    SetWindowPos(other, 0, UNDER_X - 30, UNDER_Y - 20, 0, 0, SWP_MOVE_ONLY);
    pump(200);
    box_gone();
    if (screen(UNDER_X, UNDER_Y) == YELLOW) {
        checks |= APP_SAVED_BITS_STALE_CARRIED;
    }
    DestroyWindow(other);
    pump(200);

    /* Shown and hidden by SetWindowPos: kept, given back, and nothing paints. */
    before = paints;
    keeping = CreateWindowExA(WS_EX_TOPMOST, "StaleBox", "", WS_POPUP, BOX_X, BOX_Y, 150, 100, 0, 0,
                              GetModuleHandleA(0), 0);
    SetWindowPos(keeping, 0, 0, 0, 0, 0, SWP_IN_PLACE | SWP_SHOWWINDOW);
    pump(200);
    SetWindowPos(keeping, 0, 0, 0, 0, 0, SWP_IN_PLACE | SWP_HIDEWINDOW);
    pump(300);
    if (paints == before && screen(UNDER_X, UNDER_Y) == GREEN) {
        checks |= APP_SAVED_BITS_STALE_SWP;
    }
    DestroyWindow(keeping);
    pump(100);

    /* A pop-up keeping bits, moved: the next pop-up keeps them, and nothing paints. */
    other = CreateWindowExA(WS_EX_TOPMOST, "StaleBox", "", WS_POPUP | WS_VISIBLE, 120, 130, 60, 40,
                            0, 0, GetModuleHandleA(0), 0);
    UpdateWindow(other);
    pump(200);
    SetWindowPos(other, 0, 140, 130, 0, 0, SWP_MOVE_ONLY);
    pump(200);
    before = paints;
    box_up();
    box_gone();
    if (paints == before && screen(UNDER_X, UNDER_Y) == GREEN) {
        checks |= APP_SAVED_BITS_STALE_MOVED;
    }
    DestroyWindow(other);
    pump(200);

    /*
     * Shown by ShowWindow, hidden by SetWindowPos: given back, and its slot
     * free again for the next. Last, as a slot not freed stays taken.
     */
    before = paints;
    box_up();
    SetWindowPos(keeping, 0, 0, 0, 0, 0, SWP_IN_PLACE | SWP_HIDEWINDOW);
    pump(300);
    DestroyWindow(keeping);
    box_up();
    box_gone();
    if (paints == before && screen(UNDER_X, UNDER_Y) == GREEN) {
        checks |= APP_SAVED_BITS_STALE_SWP_HIDE;
    }
    DestroyWindow(made);
    pump(100);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
