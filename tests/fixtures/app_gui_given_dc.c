/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A button's and a static's WM_PAINT with a DC in wParam, as Windows 95's take
 * it: they draw through that DC, from its (0, 0) on, ask their parent for
 * colours with it, give it back with the font it had, and leave what their
 * window owes. Each control is drawn into a memory DC and compared with itself
 * on the screen; a static keeps to that DC's clip region. A program that wraps
 * a group box, paints what is in it and hands the box its own BeginPaint's DC,
 * as Visual Basic's frames do, sees the frame. It reports through its exit
 * status (ADR-029).
 */

#include "app_checks.h"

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

typedef long(__stdcall *WNDPROC)(void *hWnd, unsigned int uMsg, unsigned int wParam, long lParam);

typedef struct
{
    unsigned int style;
    WNDPROC lpfnWndProc;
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
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall CallWindowProcA(WNDPROC lpPrevWndFunc, void *hWnd,
                                                     unsigned int Msg, unsigned int wParam,
                                                     long lParam);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) void *__stdcall GetCurrentObject(void *hdc, unsigned int uObjectType);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateRectRgn(int x1, int y1, int x2, int y2);
__declspec(dllimport) int __stdcall CombineRgn(void *hrgnDest, void *hrgnSrc1, void *hrgnSrc2,
                                               int fnCombineMode);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);

#define WM_PAINT 0x000F
#define WM_SETFONT 0x0030
#define WM_CTLCOLORBTN 0x0135
#define WM_CTLCOLORSTATIC 0x0138
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define BS_PUSHBUTTON 0x0000UL
#define BS_AUTOCHECKBOX 0x0003UL
#define BS_GROUPBOX 0x0007UL
#define BS_RADIOBUTTON 0x0004UL
#define SS_LEFT 0x0000UL
#define SS_GRAYRECT 0x0005UL
#define SS_ETCHEDFRAME 0x0012UL
#define GWL_WNDPROC (-4)
#define OBJ_FONT 6
#define RGN_DIFF 4
#define ANSI_VAR_FONT 12
#define COLOR_BTNFACE 15

/* The control, and where it is on the screen. */
#define WIDE 90
#define HIGH 40
#define PARENT_LEFT 100
#define PARENT_TOP 60
#define LEFT 20
#define TOP 20
/* The memory DC. */
#define PAPER_WIDE 160
#define PAPER_HIGH 100
#define PAPER 0x00C864FAUL

static void *given;
static int asked_with;

static long __stdcall parent_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                       long lParam)
{
    if (message == WM_CTLCOLORBTN || message == WM_CTLCOLORSTATIC) {
        asked_with = (void *) wParam == given;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void *parent_window(void)
{
    return CreateWindowExA(0, "GivenDc", 0, WS_POPUP | WS_VISIBLE, PARENT_LEFT, PARENT_TOP, 200,
                           120, 0, 0, GetModuleHandleA(0), 0);
}

static void clear(void *dc, void *paper)
{
    RECT all = {0, 0, PAPER_WIDE, PAPER_HIGH};

    (void) FillRect(dc, &all, paper);
}

/*
 * How much of the control in the memory DC's corner is drawn; 0 where a pixel
 * is not what the screen shows at its place, or one is drawn past @p right or
 * @p bottom. The clip region goes first: Windows 95's push button leaves its
 * border cut out of it, and GetPixel reads nothing there.
 */
static int same_as_screen(void *dc, int right, int bottom)
{
    void *screen = GetDC(0);
    int drawn = 0;
    int same = 1;
    int row;
    int column;

    (void) SelectClipRgn(dc, 0);
    for (row = 0; row < HIGH; row++) {
        for (column = 0; column < WIDE; column++) {
            unsigned long pixel = GetPixel(dc, column, row);

            if (pixel == PAPER) {
                continue;
            }
            drawn++;
            if (column >= right || row >= bottom ||
                pixel != GetPixel(screen, PARENT_LEFT + LEFT + column, PARENT_TOP + TOP + row)) {
                same = 0;
            }
        }
    }
    (void) ReleaseDC(0, screen);

    return same ? drawn : 0;
}

/*
 * One control, @p focused or not: drawn at the DC's corner, and what is asked,
 * kept and still owed.
 */
static int draws(const char *class_name, const char *text, unsigned long style, int focused,
                 int least)
{
    void *parent = parent_window();
    void *control = CreateWindowExA(0, class_name, text, WS_CHILD | WS_VISIBLE | style, LEFT, TOP,
                                    WIDE, HIGH, parent, (void *) 7, GetModuleHandleA(0), 0);
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, PAPER_WIDE, PAPER_HIGH);
    void *before = SelectObject(dc, bitmap);
    void *paper = CreateSolidBrush(PAPER);
    void *font = GetCurrentObject(dc, OBJ_FONT);
    RECT owed;
    int right;

    (void) SendMessageA(control, WM_SETFONT, (unsigned int) GetStockObject(ANSI_VAR_FONT), 0);
    if (focused) {
        (void) SetFocus(control);
    }
    (void) UpdateWindow(parent);
    (void) UpdateWindow(control);
    given = dc;
    asked_with = 0;

    clear(dc, paper);
    (void) SendMessageA(control, WM_PAINT, (unsigned int) dc, 0);
    right = asked_with && same_as_screen(dc, WIDE, HIGH) >= least &&
            GetCurrentObject(dc, OBJ_FONT) == font;

    (void) InvalidateRect(control, 0, 1);
    (void) SendMessageA(control, WM_PAINT, (unsigned int) dc, 0);
    right = GetUpdateRect(control, &owed, 0) != 0 && right;

    (void) SelectObject(dc, before);
    (void) DeleteDC(dc);
    (void) DeleteObject(bitmap);
    (void) DeleteObject(paper);
    (void) ReleaseDC(0, screen);
    (void) DestroyWindow(parent);

    return right;
}

/* A static keeps to the program's clip region, a rectangle with a hole in it. */
static int clipped(void)
{
    void *parent = parent_window();
    void *control = CreateWindowExA(0, "STATIC", "Clipped words", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                    LEFT, TOP, WIDE, HIGH, parent, (void *) 7, GetModuleHandleA(0),
                                    0);
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, PAPER_WIDE, PAPER_HIGH);
    void *before = SelectObject(dc, bitmap);
    void *paper = CreateSolidBrush(PAPER);
    void *region = CreateRectRgn(0, 0, 50, 30);
    void *hole = CreateRectRgn(12, 6, 32, 11);
    int right;

    (void) UpdateWindow(parent);
    (void) UpdateWindow(control);
    clear(dc, paper);
    (void) CombineRgn(region, region, hole, RGN_DIFF);
    (void) SelectClipRgn(dc, region);
    (void) SendMessageA(control, WM_PAINT, (unsigned int) dc, 0);
    right = same_as_screen(dc, 50, 30) == 50 * 30 - 20 * 5;

    (void) SelectObject(dc, before);
    (void) DeleteDC(dc);
    (void) DeleteObject(region);
    (void) DeleteObject(hole);
    (void) DeleteObject(bitmap);
    (void) DeleteObject(paper);
    (void) ReleaseDC(0, screen);
    (void) DestroyWindow(parent);

    return right;
}

static WNDPROC group_box;

/* A frame that paints something of its own first, and has the group box paint through its DC. */
static long __stdcall frame_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                      long lParam)
{
    PAINTSTRUCT paint;

    if (message != WM_PAINT) {
        return CallWindowProcA(group_box, hwnd, message, wParam, lParam);
    }

    (void) BeginPaint(hwnd, &paint);
    (void) CallWindowProcA(group_box, hwnd, WM_PAINT, (unsigned int) paint.hdc, 0);
    (void) EndPaint(hwnd, &paint);

    return 0;
}

static unsigned long picture_of(void *hwnd)
{
    void *screen = GetDC(0);
    unsigned long sum = 0;
    int row;
    int column;

    (void) UpdateWindow(hwnd);
    for (row = 0; row < HIGH; row++) {
        for (column = 0; column < WIDE; column++) {
            sum = sum * 31 + GetPixel(screen, PARENT_LEFT + LEFT + column, PARENT_TOP + TOP + row);
        }
    }
    (void) ReleaseDC(0, screen);

    return sum;
}

/* The frame looks as a group box that paints by itself does, and not as the bare parent. */
static int wrapped(void)
{
    void *parent = parent_window();
    unsigned long bare = picture_of(parent);
    void *frame = CreateWindowExA(0, "BUTTON", "Frame", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, LEFT,
                                  TOP, WIDE, HIGH, parent, (void *) 7, GetModuleHandleA(0), 0);
    unsigned long plain = picture_of(frame);
    unsigned long through;

    group_box = (WNDPROC) SetWindowLongA(frame, GWL_WNDPROC, (long) frame_procedure);
    (void) InvalidateRect(parent, 0, 1);
    (void) UpdateWindow(parent);
    through = picture_of(frame);
    (void) DestroyWindow(parent);

    return plain != bare && through == plain;
}

void __stdcall mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    unsigned int status = 0;

    wc.lpfnWndProc = parent_procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "GivenDc";
    (void) RegisterClassA(&wc);

    if (draws("BUTTON", "Push", BS_PUSHBUTTON, 0, WIDE * HIGH) &&
        draws("BUTTON", "Push", BS_PUSHBUTTON, 1, WIDE * HIGH)) {
        status |= APP_GUI_GIVEN_DC_PUSH;
    }
    if (draws("BUTTON", "Check", BS_AUTOCHECKBOX, 0, WIDE * HIGH) &&
        draws("BUTTON", "Check", BS_AUTOCHECKBOX, 1, WIDE * HIGH) &&
        draws("BUTTON", "Radio", BS_RADIOBUTTON, 0, WIDE * HIGH)) {
        status |= APP_GUI_GIVEN_DC_CHECK;
    }
    if (draws("BUTTON", "Group", BS_GROUPBOX, 0, 2 * (WIDE + HIGH))) {
        status |= APP_GUI_GIVEN_DC_GROUP;
    }
    if (draws("STATIC", "Some words", SS_LEFT, 0, WIDE * HIGH) &&
        draws("STATIC", 0, SS_GRAYRECT, 0, WIDE * HIGH) &&
        draws("STATIC", 0, SS_ETCHEDFRAME, 0, 2 * (WIDE + HIGH))) {
        status |= APP_GUI_GIVEN_DC_STATIC;
    }
    if (clipped()) {
        status |= APP_GUI_GIVEN_DC_CLIPPED;
    }
    if (wrapped()) {
        status |= APP_GUI_GIVEN_DC_WRAPPED;
    }

    ExitProcess(APP_CHECKS_STATUS(status));
}
