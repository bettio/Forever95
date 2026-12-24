/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window moved and resized in one step takes along the pixels of it that
 * show. What it has no pixels for is painted, and its children there too, each
 * only where it needs it: a child whose pixels went along hears nothing. It is
 * tried with a part of the window under another one, and from past the
 * screen's edge, where a taskbar is once the screen has become smaller; with a
 * window that clips its children and with one that erases over them. The
 * window's own procedure leaves the children where they are, as they stay.
 */

#include "app_answers.h"

#define WM_PAINT 0x000FU

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL

#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_STILL (SWP_NOZORDER | SWP_NOACTIVATE)
#define PM_REMOVE 1U

#define GREEN 0x0000FF00UL
#define GRAY 0x00C0C0C0UL
#define RED 0x000000FFUL

/* The children: one that shows, one half under the cover, one wholly under it. */
#define CHILDREN 3
#define CHILD_TOP 10
#define CHILD_WIDTH 40
#define CHILD_HEIGHT 20
#define COVERED_HALF 20
/* A place below the screen of 640x480 the tests have. */
#define PAST_THE_SCREEN 500

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);

__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpmsg);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);

static const int child_left[CHILDREN] = {10, 140, 220};

static void *children[CHILDREN];
/* What each child was asked to paint since it was last forgotten. */
static unsigned long paints[CHILDREN];
static RECT painted[CHILDREN];

static long __stdcall child_procedure(void *window, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        for (int child = 0; child < CHILDREN; child++) {
            if (children[child] == window) {
                paints[child]++;
                painted[child] = paint.rcPaint;
            }
        }
        EndPaint(window, &paint);
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void register_class(const char *name, void *procedure, unsigned long color)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(color);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void forget_paints(void)
{
    pump();
    for (int child = 0; child < CHILDREN; child++) {
        paints[child] = 0;
        app_fill(&painted[child], 0, sizeof(painted[child]));
    }
}

/* @p child was asked once, to paint from @p left to its right side, over its whole height. */
static void expect_painted(const char *what, int child, long left)
{
    expect(what, paints[child], 1);
    expect(what, (unsigned long) painted[child].left, (unsigned long) left);
    expect(what, (unsigned long) painted[child].top, 0);
    expect(what, (unsigned long) painted[child].right, CHILD_WIDTH);
    expect(what, (unsigned long) painted[child].bottom, CHILD_HEIGHT);
}

/* Every child shows whole on the screen, in the window at @p left and @p top. */
static void expect_shown(const char *what, int left, int top)
{
    void *screen = GetDC(0);

    for (int child = 0; child < CHILDREN; child++) {
        int x = left + child_left[child];
        int y = top + CHILD_TOP;

        expect(what, GetPixel(screen, x + 2, y + 2), GREEN);
        expect(what, GetPixel(screen, x + CHILD_WIDTH - 2, y + CHILD_HEIGHT - 2), GREEN);
    }
    ReleaseDC(0, screen);
}

static void try_window(unsigned long more_style)
{
    void *instance = GetModuleHandleA(0);
    void *cover;
    void *window = CreateWindowExA(0, "F95_MOVED", "", WS_POPUP | WS_VISIBLE | more_style, 20, 20,
                                   300, 60, 0, 0, instance, 0);

    for (int child = 0; child < CHILDREN; child++) {
        children[child] =
            CreateWindowExA(0, "F95_CARRIED", "", WS_CHILD | WS_VISIBLE, child_left[child],
                            CHILD_TOP, CHILD_WIDTH, CHILD_HEIGHT, window, 0, instance, 0);
    }
    pump();
    cover = CreateWindowExA(0, "F95_COVER", "", WS_POPUP | WS_VISIBLE,
                            20 + child_left[1] + CHILD_WIDTH - COVERED_HALF, 10, 200, 100, 0, 0,
                            instance, 0);

    /* Out from under the cover, larger. */
    forget_paints();
    SetWindowPos(window, 0, 30, 200, 320, 70, SWP_STILL);
    pump();
    expect("uncovered, the one that showed", paints[0], 0);
    expect_painted("uncovered, the one half covered", 1, CHILD_WIDTH - COVERED_HALF);
    expect_painted("uncovered, the one covered", 2, 0);
    expect_shown("uncovered, the picture", 30, 200);

    /* From past the screen, smaller, as a taskbar follows a screen that shrinks. */
    SetWindowPos(window, 0, 30, PAST_THE_SCREEN, 0, 0, SWP_NOSIZE | SWP_STILL);
    forget_paints();
    SetWindowPos(window, 0, 20, 300, 280, 50, SWP_STILL);
    pump();
    for (int child = 0; child < CHILDREN; child++) {
        expect_painted("brought in, resized", child, 0);
    }
    expect_shown("brought in, resized, the picture", 20, 300);

    /* The same with the size it has. */
    SetWindowPos(window, 0, 30, PAST_THE_SCREEN, 0, 0, SWP_NOSIZE | SWP_STILL);
    forget_paints();
    SetWindowPos(window, 0, 20, 200, 0, 0, SWP_NOSIZE | SWP_STILL);
    pump();
    for (int child = 0; child < CHILDREN; child++) {
        expect_painted("brought in", child, 0);
    }
    expect_shown("brought in, the picture", 20, 200);

    /* All of it shows and goes along: no child hears of it. */
    forget_paints();
    SetWindowPos(window, 0, 40, 300, 330, 80, SWP_STILL);
    pump();
    for (int child = 0; child < CHILDREN; child++) {
        expect("taken along", paints[child], 0);
    }
    expect_shown("taken along, the picture", 40, 300);

    DestroyWindow(cover);
    DestroyWindow(window);
    pump();
}

void mainCRTStartup(void)
{
    register_class("F95_MOVED", (void *) DefWindowProcA, GRAY);
    register_class("F95_CARRIED", (void *) child_procedure, GREEN);
    register_class("F95_COVER", (void *) DefWindowProcA, RED);

    try_window(WS_CLIPCHILDREN);
    try_window(0);

    answers_end();
}
