/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a scroll bar draws its track with when its parent answers
 * WM_CTLCOLORSCROLLBAR: a checkerboard for no brush, and for a system colour's
 * number and one, which is a brush in other places; the brush's colour between
 * two lines for a white one; and the highlight's own brush from side to side.
 * A bar of a class made of SCROLLBAR, as Visual Basic's are, asks nothing and
 * has the checkerboard. All as Windows 95 drew them. It reports through its
 * exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall GetSysColorBrush(int nIndex);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int X, int Y);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_CTLCOLORSCROLLBAR 0x0137
#define WHITE_BRUSH 0
#define COLOR_WINDOW 5
#define COLOR_BTNFACE 15
#define COLOR_BTNHIGHLIGHT 20
#define COLORS 21

#define WHITE 0xFFFFFFUL
#define FACE 0xC0C0C0UL
#define SHADOW 0x808080UL

/* In the track, past the arrow and the thumb. */
#define AT 60
#define THICK 17

static void *parent;
static void *answer;
static const char *bar_class = "SCROLLBAR";
static int asked;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CTLCOLORSCROLLBAR) {
        asked++;
        return (long) answer;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Whether the track is a checkerboard of the face and white, the face at 0, 0, or the rows told. */
static int drawn(void *brush, int checkered, unsigned long outer, unsigned long next,
                 unsigned long inner)
{
    void *bar;
    void *dc;
    int right = 1;
    int x;
    int y;

    answer = brush;
    bar = CreateWindowExA(0, bar_class, "", WS_CHILD | WS_VISIBLE, 20, 20, 120, THICK, parent, 0,
                          GetModuleHandleA(0), 0);
    (void) UpdateWindow(bar);
    dc = GetDC(bar);
    for (y = 0; y < THICK; y++) {
        int side = y < THICK - 1 - y ? y : THICK - 1 - y;

        for (x = AT; x < AT + 4; x++) {
            unsigned long expected = side == 0 ? outer : side == 1 ? next : inner;

            if (checkered) {
                expected = (x + y) % 2 == 0 ? FACE : WHITE;
            }
            right = right && GetPixel(dc, x, y) == expected;
        }
    }
    (void) ReleaseDC(bar, dc);
    (void) DestroyWindow(bar);
    (void) UpdateWindow(parent);

    return right;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    int numbers = 1;
    int color;

    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "F95_SCROLLBAR_BRUSH";
    (void) RegisterClassA(&window_class);
    parent = CreateWindowExA(0, "F95_SCROLLBAR_BRUSH", "", WS_POPUP | WS_VISIBLE, 30, 30, 200, 100,
                             0, 0, GetModuleHandleA(0), 0);
    (void) UpdateWindow(parent);

    checks |= drawn(0, 1, 0, 0, 0) ? APP_GUI_SCROLLBAR_BRUSH_NONE : 0;
    for (color = 0; color < COLORS; color++) {
        numbers = numbers && drawn((void *) (color + 1), 1, 0, 0, 0);
    }
    checks |= numbers ? APP_GUI_SCROLLBAR_BRUSH_NUMBER : 0;
    checks |= drawn(GetStockObject(WHITE_BRUSH), 0, SHADOW, FACE, WHITE) &&
                      drawn(GetSysColorBrush(COLOR_WINDOW), 0, SHADOW, FACE, WHITE)
                  ? APP_GUI_SCROLLBAR_BRUSH_WHITE
                  : 0;
    checks |= drawn(GetSysColorBrush(COLOR_BTNHIGHLIGHT), 0, WHITE, WHITE, WHITE)
                  ? APP_GUI_SCROLLBAR_BRUSH_HIGHLIGHT
                  : 0;

    /* A class that only takes over SCROLLBAR's, its procedure as it is. */
    (void) GetClassInfoA(0, "SCROLLBAR", &window_class);
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_DERIVED_BAR";
    (void) RegisterClassA(&window_class);
    bar_class = "F95_DERIVED_BAR";
    asked = 0;
    checks |= drawn(GetStockObject(WHITE_BRUSH), 1, 0, 0, 0) && asked == 0
                  ? APP_GUI_SCROLLBAR_BRUSH_DERIVED
                  : 0;
    (void) DestroyWindow(parent);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
