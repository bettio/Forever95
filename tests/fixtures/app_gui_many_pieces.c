/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window under a hundred and twenty small ones, of which more pieces show
 * than a visible region holds in itself (ADR-674): each pixel of it is looked
 * at once it is painted, drawn into through a clip, and moved. Then the
 * memory for the pieces: a call that needs it over and over makes do with
 * little, as many regions can be had after as before, and the program ends
 * inside a message sent while such a region is in use.
 */

#include "app_support.h"

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define PM_REMOVE 0x0001U
#define WHITE_BRUSH 0
#define BLACK_BRUSH 4
#define DIB_RGB_COLORS 0U
#define SRCCOPY 0x00CC0020UL
#define RGN_OR 2
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U

#define CLASS_WIDE "F95_WIDE"
#define CLASS_SMALL "F95_SMALL"

/* The wide window, and the small ones over it: ten rows of twelve. */
#define LEFT 16
#define TOP 16
#define WIDTH 312
#define HEIGHT 232
#define SMALL_WIDTH 14
#define SMALL_HEIGHT 12
#define COLUMNS 12
#define ROWS 10
#define COLUMN_STEP 25
#define ROW_STEP 22
#define FIRST_COLUMN 8
#define FIRST_ROW 6

/* How far it is moved, and what a clip, and then an update, leaves out in the middle of it. */
#define MOVE_X 7
#define MOVE_Y 5
#define GAP_LEFT 150
#define GAP_RIGHT 163

#define STRIPE 8
#define STRIPES 4
#define MOST_REGIONS 600

/* The moves made in one call, and the regions left to be had for them. */
#define MOVES 32
#define REGIONS_LEFT 24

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

__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);

__declspec(dllimport) void *__stdcall BeginDeferWindowPos(int nNumWindows);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle, const char *lpClass,
                                                      const char *lpName, unsigned long dwStyle,
                                                      int x, int y, int nWidth, int nHeight,
                                                      void *hWndParent, void *hMenu,
                                                      void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int uMsg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall DeferWindowPos(void *hWinPosInfo, void *hWnd,
                                                     void *hWndInsertAfter, int x, int y, int cx,
                                                     int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall EndDeferWindowPos(void *hWinPosInfo);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int uMin,
                                                 unsigned int uMax, unsigned int uRemove);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WindowClass *lpWndClass);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);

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
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hObject);

/* The stripes' colours, as a DIB has them, and as a brush takes them. */
static const unsigned long stripe_pixels[STRIPES] = {0x00C04020UL, 0x0020A040UL, 0x003060D0UL,
                                                     0x00E0C030UL};
static const unsigned long stripe_colors[STRIPES] = {0x002040C0UL, 0x0040A020UL, 0x00D06030UL,
                                                     0x0030C0E0UL};
#define RED_PIXEL 0x00FF0000UL
#define RED_COLOR 0x000000FFUL

static unsigned long pixels[HEIGHT][WIDTH];
static void *regions[MOST_REGIONS];
static void *output;
static void *wide;
static int left_now = LEFT;
static int top_now = TOP;
static int ending;

static void say(const char *what, int answer)
{
    app_report(output, what, answer ? " yes" : " no");
}

static void paint_stripes(void *dc)
{
    for (int stripe = 0; stripe < STRIPES; stripe++) {
        void *brush = CreateSolidBrush(stripe_colors[stripe]);

        for (int left = stripe * STRIPE; left < WIDTH; left += STRIPES * STRIPE) {
            RECT rect = {left, 0, left + STRIPE, HEIGHT};

            FillRect(dc, &rect, brush);
        }
        DeleteObject(brush);
    }
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (hwnd == wide && message == WM_ERASEBKGND && ending) {
        say("ended inside a message", 1);
        ExitProcess(0);
    }
    if (hwnd == wide && message == WM_PAINT) {
        PAINTSTRUCT paint;

        paint_stripes(BeginPaint(hwnd, &paint));
        EndPaint(hwnd, &paint);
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

/* Whether a pixel of the wide window's lies under a small one, which stay where they are. */
static int covered(int x, int y)
{
    int across = x + left_now - LEFT - FIRST_COLUMN;
    int down = y + top_now - TOP - FIRST_ROW;

    return across >= 0 && down >= 0 && across < COLUMNS * COLUMN_STEP && down < ROWS * ROW_STEP &&
           across % COLUMN_STEP < SMALL_WIDTH && down % ROW_STEP < SMALL_HEIGHT;
}

/* Whether every pixel is right: black under a small window, and elsewhere stripes or, @p clipped,
   red but in the gap the clip left. */
static int looks_right(int clipped)
{
    static BITMAPINFOHEADER header = {sizeof(BITMAPINFOHEADER), WIDTH, -HEIGHT, 1, 32, 0, 0, 0,
                                      0, 0, 0};
    void *dc = GetDC(wide);
    void *copy = CreateCompatibleDC(dc);
    void *bitmap = CreateCompatibleBitmap(dc, WIDTH, HEIGHT);
    void *before = SelectObject(copy, bitmap);
    int wrong = 0;

    BitBlt(copy, 0, 0, WIDTH, HEIGHT, dc, 0, 0, SRCCOPY);
    SelectObject(copy, before);
    GetDIBits(copy, bitmap, 0, HEIGHT, pixels, &header, DIB_RGB_COLORS);
    DeleteObject(bitmap);
    DeleteDC(copy);
    ReleaseDC(wide, dc);

    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            unsigned long expected = stripe_pixels[(x / STRIPE) % STRIPES];

            if (covered(x, y)) {
                expected = 0;
            } else if (clipped && (x < GAP_LEFT || x >= GAP_RIGHT)) {
                expected = RED_PIXEL;
            }
            wrong += (pixels[y][x] & 0x00FFFFFFUL) != expected;
        }
    }

    return wrong == 0;
}

static void make_windows(void)
{
    wide = CreateWindowExA(0, CLASS_WIDE, "", WS_POPUP | WS_VISIBLE, LEFT, TOP, WIDTH, HEIGHT, 0, 0,
                           GetModuleHandleA(0), 0);
    for (int row = 0; row < ROWS; row++) {
        for (int column = 0; column < COLUMNS; column++) {
            CreateWindowExA(0, CLASS_SMALL, "", WS_POPUP | WS_VISIBLE,
                            LEFT + FIRST_COLUMN + column * COLUMN_STEP,
                            TOP + FIRST_ROW + row * ROW_STEP, SMALL_WIDTH, SMALL_HEIGHT, wide, 0,
                            GetModuleHandleA(0), 0);
        }
    }
    pump();
}

static void fill_through_clip(void)
{
    void *dc = GetDC(wide);
    void *clip = CreateRectRgn(0, 0, GAP_LEFT, HEIGHT);
    void *right = CreateRectRgn(GAP_RIGHT, 0, WIDTH, HEIGHT);
    void *brush = CreateSolidBrush(RED_COLOR);
    RECT all = {0, 0, WIDTH, HEIGHT};

    CombineRgn(clip, clip, right, RGN_OR);
    SelectClipRgn(dc, clip);
    FillRect(dc, &all, brush);
    SelectClipRgn(dc, 0);
    DeleteObject(brush);
    DeleteObject(right);
    DeleteObject(clip);
    ReleaseDC(wide, dc);
}

static int take_regions(void)
{
    int count = 0;

    while (count < MOST_REGIONS && (regions[count] = CreateRectRgn(0, 0, 4, 4)) != 0) {
        count++;
    }

    return count;
}

static void give_regions(int from, int to)
{
    for (int index = from; index < to; index++) {
        DeleteObject(regions[index]);
    }
}

/* How many regions the program can have at once. */
static int regions_to_be_had(void)
{
    int count = take_regions();

    give_regions(0, count);

    return count;
}

/* To and fro between two places, neither the one it starts from: that would be no move. */
static void move_to_and_fro(void)
{
    int taken = take_regions();
    void *moves = BeginDeferWindowPos(MOVES);

    give_regions(taken - REGIONS_LEFT, taken);
    for (int move = 1; move <= MOVES; move++) {
        moves = DeferWindowPos(moves, wide, 0, left_now + 1 + (move & 1), top_now, 0, 0,
                               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    say("many moves in one call", EndDeferWindowPos(moves));
    left_now++;
    pump();
    give_regions(0, taken - REGIONS_LEFT);
}

/* An update that is no rectangle, which BeginPaint holds while it has the window erased. */
static void owe_two_parts(void)
{
    RECT left = {0, 0, GAP_LEFT, HEIGHT};
    RECT right = {GAP_RIGHT, 0, WIDTH, HEIGHT};

    InvalidateRect(wide, &left, 1);
    InvalidateRect(wide, &right, 1);
}

static void register_class(const char *name, int background)
{
    static WindowClass window_class;

    window_class.procedure = (void *) procedure;
    window_class.instance = GetModuleHandleA(0);
    window_class.background = GetStockObject(background);
    window_class.name = name;
    RegisterClassA(&window_class);
}

void mainCRTStartup(void)
{
    int before;
    int after;

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    register_class(CLASS_WIDE, WHITE_BRUSH);
    register_class(CLASS_SMALL, BLACK_BRUSH);
    before = regions_to_be_had();

    make_windows();
    say("painted whole", looks_right(0));

    fill_through_clip();
    say("drawn into through a clip", looks_right(1));

    InvalidateRect(wide, 0, 1);
    UpdateWindow(wide);
    say("painted again", looks_right(0));

    left_now += MOVE_X;
    top_now += MOVE_Y;
    MoveWindow(wide, left_now, top_now, WIDTH, HEIGHT, 1);
    pump();
    say("moved", looks_right(0));

    move_to_and_fro();
    say("and still whole", looks_right(0));

    after = regions_to_be_had();
    say("regions to be had", before > 1 && before < MOST_REGIONS);
    say("as many after as before", after == before);

    ending = 1;
    owe_two_parts();
    UpdateWindow(wide);
    ExitProcess(1);
}
