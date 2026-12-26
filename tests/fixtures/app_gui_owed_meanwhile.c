/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a window comes to owe while it is being told to draw. Its procedure
 * runs then, and so may another thread, which may uncover more of it: a
 * taskbar lowered under a popup over the whole screen as the popup erased
 * itself was never drawn over. Here the procedure itself invalidates another
 * part, from inside WM_ERASEBKGND, in each way there is to be sent one, or the
 * frame from inside WM_NCPAINT. That is owed still when the message is over,
 * and the next paint draws it, as on Windows 95 (PROVISIONAL). So is all of
 * it, the erase too, when there is no DC to paint with; and a window may end
 * itself as it is erased. One bit a way, by the exit status (ADR-029).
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
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define WS_POPUP 0x80000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_HIDE 0
#define SW_SHOW 5
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_FRAMECHANGED 0x0020U
#define COLOR_WINDOW 5
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_NCPAINT 0x0085U
#define RDW_INVALIDATE 0x0001U
#define RDW_FRAME 0x0400U
/* More than there can be. */
#define MANY_DCS 16384

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRgn(void *hWnd, void *hRgn, int bErase);
__declspec(dllimport) int __stdcall RedrawWindow(void *hWnd, const RECT *lprcUpdate,
                                                 void *hrgnUpdate, unsigned int flags);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                    int nBottomRect);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

static const RECT some = {10, 10, 60, 40};
static const RECT more = {100, 50, 180, 90};
/* The box of both. */
static const RECT both = {10, 10, 180, 90};

static void *window;
/* The message from inside which the window comes to owe more, once; 0 when none does. */
static unsigned int owing;
/* The window is to end itself from inside its next WM_ERASEBKGND. */
static int going;
static int erases;
static int frames;
static int refusals;
static RECT painted;

static int same_rect(const RECT *a, const RECT *b)
{
    return a->left == b->left && a->top == b->top && a->right == b->right &&
           a->bottom == b->bottom;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (hwnd != window) {
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
    erases += message == WM_ERASEBKGND;
    frames += message == WM_NCPAINT;
    if (message == owing) {
        owing = 0;
        if (message == WM_NCPAINT) {
            RedrawWindow(hwnd, 0, 0, RDW_INVALIDATE | RDW_FRAME);
        } else {
            InvalidateRect(hwnd, &more, 1);
        }
    }
    if (message == WM_ERASEBKGND && going) {
        DestroyWindow(hwnd);
        return 1;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        if (BeginPaint(hwnd, &paint) == 0) {
            refusals++;
            return 0;
        }
        painted = paint.rcPaint;
        EndPaint(hwnd, &paint);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *made(const char *title, unsigned long style, int x, int y, int width, int height,
                  void *parent)
{
    return CreateWindowExA(0, "F95_OWED", title, style, x, y, width, height, parent, 0,
                           GetModuleHandleA(0), 0);
}

/* The window erased by its own paint. */
static void by_paint(void)
{
    InvalidateRect(window, &some, 1);
    UpdateWindow(window);
}

static void by_show(void)
{
    ShowWindow(window, SW_HIDE);
    ShowWindow(window, SW_SHOW);
}

static void by_size(void)
{
    static int height = 200;

    height += 10;
    SetWindowPos(window, 0, 0, 0, 300, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* Something of the window's own thread that lay over it goes. */
static void by_uncovering(void)
{
    void *cover = made("", WS_POPUP | WS_VISIBLE, 60, 80, 90, 60, 0);

    UpdateWindow(cover);
    DestroyWindow(cover);
}

static void by_activation(void)
{
    void *other = made("other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 80, 90, 200, 100, 0);

    UpdateWindow(other);
    SetActiveWindow(window);
    DestroyWindow(other);
}

static void by_asking(void)
{
    void *region = CreateRectRgn(0, 0, 0, 0);

    InvalidateRect(window, &some, 1);
    GetUpdateRgn(window, region, 1);
    DeleteObject(region);
}

/* Behind a child whose frame changes in its place. */
static void *child;

static void by_child(void)
{
    SetWindowPos(child, 0, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

/* Whether what the window comes to owe as @p told has it erased is erased by its next paint. */
static int erased_after(void (*told)(void))
{
    int once;

    UpdateWindow(window);
    erases = 0;
    owing = WM_ERASEBKGND;
    told();
    once = owing == 0 && erases == 1;
    owing = 0;
    UpdateWindow(window);

    return once && erases == 2;
}

/* The paint draws what was owed as it began, and the rest is owed exactly. */
static int paint_apart(void)
{
    RECT box;
    int left;

    UpdateWindow(window);
    owing = WM_ERASEBKGND;
    by_paint();
    left = GetUpdateRect(window, &box, 0);
    UpdateWindow(window);

    return left != 0 && same_rect(&box, &more) && same_rect(&painted, &more);
}

/* A frame that comes to be owed from inside WM_NCPAINT is told again by the paint. */
static int frame_after(void)
{
    int once;

    UpdateWindow(window);
    ShowWindow(window, SW_HIDE);
    frames = 0;
    owing = WM_NCPAINT;
    ShowWindow(window, SW_SHOW);
    once = owing == 0 && frames == 1;
    owing = 0;
    UpdateWindow(window);

    return once && frames == 2;
}

/*
 * With every DC taken nothing is painted, and what the window owed it owes
 * still, with @p erase the erase too.
 */
static int without_a_dc(int erase)
{
    static void *taken[MANY_DCS];
    int count = 0;
    int owed;
    RECT box;

    UpdateWindow(window);
    erases = 0;
    refusals = 0;
    while (count < MANY_DCS && (taken[count] = GetDC(0)) != 0) {
        count++;
    }
    InvalidateRect(window, &some, erase);
    InvalidateRect(window, &more, erase);
    UpdateWindow(window);
    owed = refusals == 1 && erases == 0 && GetUpdateRect(window, &box, 0) != 0 &&
           same_rect(&box, &both);
    while (count > 0) {
        count--;
        ReleaseDC(0, taken[count]);
    }
    UpdateWindow(window);

    return owed && refusals == 1 && erases == erase && same_rect(&painted, &both);
}

/* A window that ends itself as it is erased has no paint, and nothing of it is kept. */
static int gone_meanwhile(void)
{
    UpdateWindow(window);
    refusals = 0;
    going = 1;
    InvalidateRect(window, &some, 1);
    InvalidateRect(window, &more, 1);
    UpdateWindow(window);

    return refusals == 1 && !IsWindow(window);
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0};
    unsigned long checks = 0;

    kind.lpfnWndProc = (void *) window_proc;
    kind.hInstance = GetModuleHandleA(0);
    kind.hbrBackground = (void *) (COLOR_WINDOW + 1);
    kind.lpszClassName = "F95_OWED";
    if (!RegisterClassA(&kind) ||
        (window = made("owed", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, 0)) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);

    checks |= erased_after(by_paint) ? APP_GUI_OWED_PAINT : 0;
    checks |= paint_apart() ? APP_GUI_OWED_APART : 0;
    checks |= erased_after(by_show) ? APP_GUI_OWED_SHOW : 0;
    checks |= frame_after() ? APP_GUI_OWED_FRAME : 0;
    checks |= erased_after(by_size) ? APP_GUI_OWED_SIZE : 0;
    checks |= erased_after(by_uncovering) ? APP_GUI_OWED_UNCOVERED : 0;
    checks |= erased_after(by_activation) ? APP_GUI_OWED_ACTIVATED : 0;
    checks |= erased_after(by_asking) ? APP_GUI_OWED_ASKED : 0;
    child = made("child", WS_CHILD | WS_VISIBLE | WS_BORDER, 120, 20, 60, 40, window);
    checks |= erased_after(by_child) ? APP_GUI_OWED_BEHIND : 0;
    checks |= without_a_dc(1) && without_a_dc(0) ? APP_GUI_OWED_NO_DC : 0;
    checks |= gone_meanwhile() ? APP_GUI_OWED_GONE : 0;
    ExitProcess(APP_CHECKS_STATUS(checks));
}
