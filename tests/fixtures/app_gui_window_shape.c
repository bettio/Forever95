/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window with a shape (ADR-672) over another one, every pixel of both looked
 * at after each step: a slant of ninety rows with a hole in it, given, moved,
 * with a child across its edge, changed under a window that keeps the bits it
 * covers, resized, changed by another thread, taken away, hidden and shown.
 * Then what is held while a message is out: a thread ends inside the frame
 * message of a change of shape, and the program inside the background message
 * a shaped window's move sends to the window below.
 */

#include "app_support.h"

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define CS_SAVEBITS 0x0800U
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_NCPAINT 0x0085U
#define PM_REMOVE 0x0001U
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_HIDEWINDOW 0x0080U
#define DIB_RGB_COLORS 0U
#define SRCCOPY 0x00CC0020UL
#define RGN_OR 2
#define WAIT_TIMEOUT 258UL

#define CLASS_WINDOW "F95_SHAPE"
#define CLASS_CHILD "F95_SHAPE_CHILD"
#define CLASS_SAVER "F95_SHAPE_SAVER"

/* The window below, and where in it the shaped one starts. */
#define LEFT 16
#define TOP 16
#define WIDTH 300
#define HEIGHT 220
#define SHAPED_X 40
#define SHAPED_Y 30
#define SHAPED_WIDTH 160
#define SHAPED_HEIGHT 100
#define MOVE_X 13
#define MOVE_Y 7

/* The shape: rows of one length, each a pixel further, with a hole; or the same leaning back. */
#define ROWS 90
#define ROW_LENGTH 70
#define HOLE_TOP 30
#define HOLE_BOTTOM 60
#define HOLE_LEFT 20
#define HOLE_RIGHT 40

#define STRIPE 8
#define STRIPES 4
#define MOST_REGIONS 600

typedef enum
{
    WHOLE,
    SLANT,
    BACK
} shape_t;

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
    unsigned int style;
    void *procedure;
    int class_extra;
    int window_extra;
    void *instance;
    void *icon;
    void *cursor;
    void *background;
    const char *menu;
    const char *name;
} WindowClass;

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

typedef struct
{
    unsigned long biSize;
    long biWidth;
    long biHeight;
    unsigned short biPlanes;
    unsigned short biBitCount;
    unsigned long biCompression;
    unsigned long biSizeImage;
    long biXPelsPerMeter;
    long biYPelsPerMeter;
    unsigned long biClrUsed;
    unsigned long biClrImportant;
} BITMAPINFOHEADER;

__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitThread(unsigned long dwExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle, const char *lpClass,
                                                      const char *lpName, unsigned long dwStyle,
                                                      int x, int y, int nWidth, int nHeight,
                                                      void *hWndParent, void *hMenu,
                                                      void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int uMsg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int uMin,
                                                 unsigned int uMax, unsigned int uRemove);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WindowClass *lpWndClass);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall SetWindowRgn(void *hWnd, void *hRgn, int bRedraw);
__declspec(dllimport) void *__stdcall WindowFromPoint(POINT Point);

__declspec(dllimport) int __stdcall BitBlt(void *hdc, int x, int y, int cx, int cy, void *hdcSrc,
                                           int x1, int y1, unsigned long rop);
__declspec(dllimport) int __stdcall CombineRgn(void *hrgnDst, void *hrgnSrc1, void *hrgnSrc2,
                                               int iMode);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateRectRgn(int x1, int y1, int x2, int y2);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) int __stdcall GetDIBits(void *hdc, void *hbm, unsigned int start,
                                              unsigned int cLines, void *lpvBits,
                                              BITMAPINFOHEADER *lpbmi, unsigned int usage);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hObject);
__declspec(dllimport) int __stdcall SetRectRgn(void *hrgn, int left, int top, int right,
                                               int bottom);

/* The stripes: upright ones on the window below, level ones on the shaped window. */
static const unsigned long upright[STRIPES] = {0x00C04020UL, 0x0020A040UL, 0x003060D0UL,
                                               0x00E0C030UL};
static const unsigned long level[STRIPES] = {0x00604060UL, 0x00A08060UL, 0x0050C0C0UL,
                                             0x00F0F0A0UL};
#define CHILD_COLOR 0x00FF0000UL
#define SAVER_COLOR 0x00FF00FFUL

static const RECT child_place = {50, 20, 130, 50};
static const RECT saver_place = {60, 40, 150, 100};

static unsigned long pixels[HEIGHT][WIDTH];
static void *regions[MOST_REGIONS];
static void *output;
static void *below;
static void *shaped;
static void *child;
static void *saver;
static void *leaving;
static int saver_shown;
static int shaped_shown;
static int ending;
static shape_t shape_now;
/* Where the shaped window is, in the one below. */
static RECT place = {SHAPED_X, SHAPED_Y, SHAPED_X + SHAPED_WIDTH, SHAPED_Y + SHAPED_HEIGHT};

static void say(const char *what, int answer)
{
    app_report(output, what, answer ? " yes" : " no");
}

/* A brush takes a colour's bytes the other way round from a DIB. */
static unsigned long brush_color(unsigned long pixel)
{
    return ((pixel & 0xFFUL) << 16) | (pixel & 0xFF00UL) | ((pixel >> 16) & 0xFFUL);
}

static void fill(void *dc, RECT rect, unsigned long pixel)
{
    void *brush = CreateSolidBrush(brush_color(pixel));

    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void paint(void *hwnd)
{
    PAINTSTRUCT paint;
    void *dc = BeginPaint(hwnd, &paint);

    for (int at = 0; at < WIDTH / STRIPE + 1; at++) {
        int from = at * STRIPE;

        if (hwnd == below) {
            fill(dc, (RECT) {from, 0, from + STRIPE, HEIGHT}, upright[at % STRIPES]);
        } else {
            fill(dc, (RECT) {0, from, WIDTH, from + STRIPE}, level[at % STRIPES]);
        }
    }
    EndPaint(hwnd, &paint);
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (hwnd == leaving && message == WM_NCPAINT) {
        ExitThread(0);
    }
    if (hwnd == below && message == WM_ERASEBKGND && ending) {
        say("ended inside a message", 1);
        ExitProcess(0);
    }
    if (message == WM_PAINT && hwnd != child && hwnd != saver) {
        paint(hwnd);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static int inside(RECT rect, int x, int y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/* Where a row of a shape starts. */
static int start_of(shape_t shape, int row)
{
    return shape == BACK ? ROWS - 1 - row : row;
}

/* Whether the shaped window has a pixel, of its own coordinates. */
static int in_shape(shape_t shape, int x, int y)
{
    int across = x - start_of(shape, y);

    if (shape == WHOLE) {
        return 1;
    }

    return y >= 0 && y < ROWS && across >= 0 && across < ROW_LENGTH &&
           !(y >= HOLE_TOP && y < HOLE_BOTTOM && across >= HOLE_LEFT && across < HOLE_RIGHT);
}

static void *make_region(shape_t shape)
{
    void *region = CreateRectRgn(0, 0, 0, 0);
    void *part = CreateRectRgn(0, 0, 0, 0);

    for (int row = 0; row < ROWS; row++) {
        int start = start_of(shape, row);
        int holed = row >= HOLE_TOP && row < HOLE_BOTTOM;

        SetRectRgn(part, start, row, start + (holed ? HOLE_LEFT : ROW_LENGTH), row + 1);
        CombineRgn(region, region, part, RGN_OR);
        if (holed) {
            SetRectRgn(part, start + HOLE_RIGHT, row, start + ROW_LENGTH, row + 1);
            CombineRgn(region, region, part, RGN_OR);
        }
    }
    DeleteObject(part);

    return region;
}

static int give_shape(shape_t shape)
{
    int given = SetWindowRgn(shaped, shape == WHOLE ? 0 : make_region(shape), 1);

    shape_now = shape;
    pump();

    return given;
}

/* The colour a pixel of the window below should have, whatever is over it. */
static unsigned long expected_at(int x, int y)
{
    int own_x = x - place.left;
    int own_y = y - place.top;

    if (saver_shown && inside(saver_place, x, y)) {
        return SAVER_COLOR;
    }
    if (shaped_shown && inside(place, x, y) && in_shape(shape_now, own_x, own_y)) {
        return child != 0 && inside(child_place, own_x, own_y)
                   ? CHILD_COLOR
                   : level[(own_y / STRIPE) % STRIPES];
    }

    return upright[(x / STRIPE) % STRIPES];
}

static void look(const char *what)
{
    static BITMAPINFOHEADER header = {
        sizeof(BITMAPINFOHEADER), WIDTH, -HEIGHT, 1, 32, 0, 0, 0, 0, 0, 0};
    void *dc = GetDC(0);
    void *copy = CreateCompatibleDC(dc);
    void *bitmap = CreateCompatibleBitmap(dc, WIDTH, HEIGHT);
    void *before = SelectObject(copy, bitmap);
    int wrong = 0;

    BitBlt(copy, 0, 0, WIDTH, HEIGHT, dc, LEFT, TOP, SRCCOPY);
    SelectObject(copy, before);
    GetDIBits(copy, bitmap, 0, HEIGHT, pixels, &header, DIB_RGB_COLORS);
    DeleteObject(bitmap);
    DeleteDC(copy);
    ReleaseDC(0, dc);

    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            wrong += (pixels[y][x] & 0x00FFFFFFUL) != expected_at(x, y);
        }
    }
    say(what, wrong == 0);
}

/* Whether each end of each row is the window's own, and the pixels past them the one's below. */
static int clicks_right(void)
{
    int wrong = 0;

    for (int y = 0; y < SHAPED_HEIGHT; y++) {
        for (int x = 0; x < SHAPED_WIDTH; x++) {
            int own = in_shape(shape_now, x, y);
            int at_edge = own != in_shape(shape_now, x - 1, y) ||
                          own != in_shape(shape_now, x + 1, y);
            POINT point = {LEFT + place.left + x, TOP + place.top + y};

            if (at_edge && WindowFromPoint(point) != (own ? shaped : below)) {
                wrong++;
            }
        }
    }

    return wrong == 0;
}

static void *make_window(const char *class_name, unsigned long style, RECT rect, void *parent)
{
    return CreateWindowExA(0, class_name, "", style, rect.left, rect.top, rect.right - rect.left,
                           rect.bottom - rect.top, parent, 0, GetModuleHandleA(0), 0);
}

static RECT on_screen(RECT rect)
{
    return (RECT) {LEFT + rect.left, TOP + rect.top, LEFT + rect.right, TOP + rect.bottom};
}

static void place_shaped(int dx, int dy, int wider)
{
    place.left += dx;
    place.top += dy;
    place.right += dx + wider;
    place.bottom += dy;
    SetWindowPos(shaped, 0, LEFT + place.left, TOP + place.top, place.right - place.left,
                 place.bottom - place.top, SWP_NOZORDER | SWP_NOACTIVATE);
    pump();
}

static void show(void *hwnd, int *shown, int now)
{
    SetWindowPos(hwnd, 0, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE |
                     (now ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    *shown = now;
    pump();
}

static void check_shape(void)
{
    say("shape given", give_shape(SLANT));
    look("beside it and through it the window below");
    say("clicked where it is", clicks_right());

    place_shaped(MOVE_X, MOVE_Y, 0);
    look("moved");

    child = make_window(CLASS_CHILD, WS_CHILD | WS_VISIBLE, child_place, shaped);
    pump();
    look("its child cut with it");
    DestroyWindow(child);
    child = 0;
    pump();
    look("its child gone");
}

/* Whatever changes under a window that keeps the bits it covers is right once that one goes. */
static void check_saved_bits(void)
{
    saver = make_window(CLASS_SAVER, WS_POPUP, on_screen(saver_place), below);
    show(saver, &saver_shown, 1);
    look("another window over its edge");
    give_shape(BACK);
    look("shape changed under that");
    show(saver, &saver_shown, 0);
    look("and that window gone");
}

static unsigned long __stdcall shape_giver(void *region)
{
    return SetWindowRgn(shaped, region, 1);
}

static void check_sizes_and_threads(void)
{
    unsigned long id;
    void *thread;

    place_shaped(0, 0, 11);
    look("wider, its shape the same");

    shape_now = SLANT;
    thread = CreateThread(0, 0, (void *) shape_giver, make_region(SLANT), 0, &id);
    while (WaitForSingleObject(thread, 1) == WAIT_TIMEOUT) {
        pump();
    }
    pump();
    look("another shape from another thread");

    give_shape(WHOLE);
    look("shape taken away");
    give_shape(BACK);
    look("and given again");
    show(shaped, &shaped_shown, 0);
    look("hidden");
    show(shaped, &shaped_shown, 1);
    look("shown again");
}

/* A window of its own, whose thread ends as it is told of its frame's new shape. */
static unsigned long __stdcall leaver(void *unused)
{
    void *window = make_window(CLASS_WINDOW, WS_POPUP | WS_VISIBLE, on_screen(place), 0);

    (void) unused;
    pump();
    SetWindowRgn(window, make_region(SLANT), 1);
    leaving = window;
    SetWindowRgn(window, make_region(BACK), 1);

    return 1;
}

/* How many regions the program can have at once. */
static int regions_to_be_had(void)
{
    int count = 0;

    while (count < MOST_REGIONS && (regions[count] = CreateRectRgn(0, 0, 4, 4)) != 0) {
        count++;
    }
    for (int index = 0; index < count; index++) {
        DeleteObject(regions[index]);
    }

    return count;
}

static void check_ends(void)
{
    unsigned long id;
    int before;
    void *thread;

    DestroyWindow(shaped);
    shaped_shown = 0;
    pump();
    look("gone");

    before = regions_to_be_had();
    thread = CreateThread(0, 0, (void *) leaver, 0, 0, &id);
    while (WaitForSingleObject(thread, 1) == WAIT_TIMEOUT) {
        pump();
    }
    pump();
    look("gone with its thread");
    /* But the one its frame message was given, which is the program's. */
    say("no region left held", regions_to_be_had() == before - 1);

    shaped = make_window(CLASS_WINDOW, WS_POPUP | WS_VISIBLE, on_screen(place), 0);
    give_shape(SLANT);
    ending = 1;
    place_shaped(MOVE_X, MOVE_Y, 0);
}

static void register_class(const char *name, unsigned int style, unsigned long pixel)
{
    static WindowClass window_class;

    window_class.style = style;
    window_class.procedure = (void *) procedure;
    window_class.instance = GetModuleHandleA(0);
    window_class.background = CreateSolidBrush(brush_color(pixel));
    window_class.name = name;
    RegisterClassA(&window_class);
}

void mainCRTStartup(void)
{
    output = GetStdHandle(STD_OUTPUT_HANDLE);
    register_class(CLASS_WINDOW, 0, 0x00808080UL);
    register_class(CLASS_CHILD, 0, CHILD_COLOR);
    register_class(CLASS_SAVER, CS_SAVEBITS, SAVER_COLOR);

    below = CreateWindowExA(0, CLASS_WINDOW, "", WS_POPUP | WS_VISIBLE, LEFT, TOP, WIDTH, HEIGHT, 0,
                            0, GetModuleHandleA(0), 0);
    shaped = make_window(CLASS_WINDOW, WS_POPUP | WS_VISIBLE, on_screen(place), 0);
    shaped_shown = 1;
    pump();
    look("whole");

    check_shape();
    check_saved_bits();
    check_sizes_and_threads();
    check_ends();
    ExitProcess(1);
}
