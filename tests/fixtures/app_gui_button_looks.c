/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Buttons with their texts where their styles have them: at a side, at the top
 * or the bottom, in lines, on the left of a mark. Each is compared, pixel by
 * pixel, with a picture drawn here from GDI's own texts and edges, at places
 * worked out by hand. It reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall DrawTextA(void *hDC, const char *lpString, int nCount,
                                              RECT *lpRect, unsigned int uFormat);
__declspec(dllimport) int __stdcall DrawEdge(void *hdc, RECT *qrc, unsigned int edge,
                                             unsigned int grfFlags);
__declspec(dllimport) int __stdcall DrawFocusRect(void *hDC, const RECT *lprc);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall BitBlt(void *hdc, int x, int y, int cx, int cy, void *hdcSrc,
                                           int x1, int y1, unsigned long rop);
__declspec(dllimport) long __stdcall GetBitmapBits(void *hbit, long cb, void *lpvBits);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int mode);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long color);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long color);
__declspec(dllimport) void *__stdcall GetStockObject(int i);
__declspec(dllimport) int __stdcall IntersectClipRect(void *hdc, int left, int top, int right,
                                                      int bottom);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);

#define WM_SETFOCUS 0x0007
#define WM_SETFONT 0x0030
#define BM_SETSTATE 0x00F3
#define BM_SETIMAGE 0x00F7
#define IMAGE_BITMAP 0

#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_DISABLED 0x08000000UL
#define WS_OVERLAPPED 0x00000000UL

#define BS_PUSHBUTTON 0x0000UL
#define BS_DEFPUSHBUTTON 0x0001UL
#define BS_CHECKBOX 0x0002UL
#define BS_GROUPBOX 0x0007UL
#define BS_LEFTTEXT 0x0020UL
#define BS_ICON 0x0040UL
#define BS_BITMAP 0x0080UL
#define BS_LEFT 0x0100UL
#define BS_RIGHT 0x0200UL
#define BS_CENTER 0x0300UL
#define BS_TOP 0x0400UL
#define BS_BOTTOM 0x0800UL
#define BS_MULTILINE 0x2000UL

#define COLOR_BTNFACE 15
#define COLOR_BTNSHADOW 16
#define COLOR_BTNHIGHLIGHT 20

#define EDGE_RAISED 0x0005
#define EDGE_SUNKEN 0x000A
#define EDGE_ETCHED 0x0006
#define BF_RECT 0x000F
#define BF_MIDDLE 0x0800
#define BF_SOFT 0x1000

#define DT_WORDBREAK 0x0010
#define DT_SINGLELINE 0x0020
#define DT_NOCLIP 0x0100
#define DT_CALCRECT 0x0400
#define DT_EDITCONTROL 0x2000
#define DT_LINES (DT_WORDBREAK | DT_EDITCONTROL)

#define BLACK_BRUSH 4
#define SYSTEM_FONT 13
#define DEFAULT_GUI_FONT 17
#define TRANSPARENT 1
#define SRCCOPY 0x00CC0020UL

/* The largest button here, and a mark. */
#define WIDTH 160
#define HEIGHT 60
#define MARK 13

static void *parent;
static void *font;
/* What a button should look like, and what it does. */
static void *wanted_dc;
static void *wanted;
static void *found_dc;
static void *found;
/* A check box's mark alone, and what its DC held before: a bitmap is in one DC at a time. */
static void *mark_dc;
static void *mark;
static void *no_mark;
static int width;
static int height;
static unsigned long wanted_bits[WIDTH * HEIGHT];
static unsigned long found_bits[WIDTH * HEIGHT];

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* A button of this size, painted, and a plain face to draw what it should look like on. */
static void *button(unsigned long style, const char *text, int cx, int cy)
{
    RECT all = {0, 0, WIDTH, HEIGHT};
    void *window = CreateWindowExA(0, "BUTTON", text, WS_CHILD | WS_VISIBLE | style, 10, 10, cx, cy,
                                   parent, (void *) 1, GetModuleHandleA(0), 0);

    SendMessageA(window, WM_SETFONT, (unsigned int) font, 1);
    UpdateWindow(window);
    width = cx;
    height = cy;
    SelectClipRgn(wanted_dc, 0);
    SelectObject(wanted_dc, font);
    SetTextColor(wanted_dc, 0);
    FillRect(wanted_dc, &all, (void *) (COLOR_BTNFACE + 1));

    return window;
}

/* Whether a button looks as it was drawn here; it is gone after. */
static int looks_so(void *window)
{
    void *dc = GetDC(window);
    int same = 1;
    int x;
    int y;

    BitBlt(found_dc, 0, 0, width, height, dc, 0, 0, SRCCOPY);
    ReleaseDC(window, dc);
    DestroyWindow(window);
    if (GetBitmapBits(wanted, sizeof(wanted_bits), wanted_bits) != sizeof(wanted_bits) ||
        GetBitmapBits(found, sizeof(found_bits), found_bits) != sizeof(found_bits)) {
        return 0;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            if (((wanted_bits[y * WIDTH + x] ^ found_bits[y * WIDTH + x]) & 0x00FFFFFFUL) != 0) {
                same = 0;
            }
        }
    }

    return same;
}

static void push_edges(int inset, int pushed)
{
    RECT all = {inset, inset, width - inset, height - inset};

    DrawEdge(wanted_dc, &all, pushed ? EDGE_SUNKEN : EDGE_RAISED, BF_RECT | BF_SOFT | BF_MIDDLE);
}

static void black_frame(void)
{
    RECT all = {0, 0, width, height};

    FillRect(wanted_dc, &all, GetStockObject(BLACK_BRUSH));
}

/* A text of one line, its cell's top left at x, y; and how wide it is. */
static void line_at(const char *text, int x, int y)
{
    RECT rect = {x, y, x + 1, y + 1};

    DrawTextA(wanted_dc, text, -1, &rect, DT_SINGLELINE | DT_NOCLIP);
}

static int line_width(const char *text)
{
    RECT rect = {0, 0, 1, 1};

    DrawTextA(wanted_dc, text, -1, &rect, DT_SINGLELINE | DT_CALCRECT);

    return (int) (rect.right - rect.left);
}

/* The size of a text broken into lines in a room this wide. */
static RECT lines_in(const char *text, int room_width, int room_height)
{
    RECT rect = {0, 0, room_width, room_height};

    DrawTextA(wanted_dc, text, -1, &rect, DT_LINES | DT_CALCRECT);

    return rect;
}

static void lines_at(const char *text, int x, int y, RECT size)
{
    RECT rect = {x, y, x + size.right, y + size.bottom + 1};

    DrawTextA(wanted_dc, text, -1, &rect, DT_LINES);
}

static void mark_at(int x, int y)
{
    BitBlt(wanted_dc, x, y, MARK, MARK, mark_dc, 0, 0, SRCCOPY);
}

static void dots(int left, int top, int right, int bottom)
{
    RECT rect = {left, top, right, bottom};

    DrawFocusRect(wanted_dc, &rect);
}

/* At a side, at the top or the bottom: 2 and 1 inside what the edges leave. The font is 13 high. */
static int aligned(void)
{
    void *window = button(BS_LEFT | BS_TOP, "&Side", 100, 40);
    int good;

    push_edges(0, 0);
    line_at("&Side", 4, 3);
    good = looks_so(window);

    window = button(BS_RIGHT | BS_BOTTOM, "&Side", 100, 40);
    push_edges(0, 0);
    line_at("&Side", 96 - line_width("&Side"), 23);
    good = looks_so(window) && good;

    window = button(BS_DEFPUSHBUTTON | BS_LEFT, "&Side", 100, 40);
    black_frame();
    push_edges(1, 0);
    line_at("&Side", 5, 13);

    return looks_so(window) && good;
}

#define SELECT "Select &all/&none"

/* A push button's lines, as one in its middle, each from the left; held, all of it moves. */
static int in_lines(void)
{
    void *window = button(BS_MULTILINE, SELECT, 60, 45);
    RECT size = lines_in(SELECT, 52, 39);
    int x = (60 - (int) size.right) / 2;
    int y = (45 - (int) size.bottom - 1) / 2;
    int good;

    push_edges(0, 0);
    lines_at(SELECT, x, y, size);
    good = size.bottom > 13 && looks_so(window);

    window = button(BS_MULTILINE, SELECT, 60, 45);
    SendMessageA(window, BM_SETSTATE, 1, 0);
    push_edges(0, 1);
    lines_at(SELECT, x + 1, y + 1, size);
    good = looks_so(window) && good;

    window = button(BS_MULTILINE | WS_DISABLED, SELECT, 60, 45);
    push_edges(0, 0);
    SetTextColor(wanted_dc, GetSysColor(COLOR_BTNHIGHLIGHT));
    lines_at(SELECT, x + 1, y + 1, size);
    SetTextColor(wanted_dc, GetSysColor(COLOR_BTNSHADOW));
    lines_at(SELECT, x, y, size);

    return looks_so(window) && good;
}

#define LONG_TEXT "wider than its button"

/* A text wider than its button is cut to inside the edges, the default one's a pixel further in. */
static int cut(void)
{
    void *window = button(BS_LEFT, LONG_TEXT, 50, 23);
    int good;

    push_edges(0, 0);
    IntersectClipRect(wanted_dc, 2, 2, 48, 21);
    line_at(LONG_TEXT, 4, 4);
    good = looks_so(window);

    window = button(BS_DEFPUSHBUTTON | BS_RIGHT, LONG_TEXT, 50, 23);
    black_frame();
    push_edges(1, 0);
    IntersectClipRect(wanted_dc, 3, 3, 47, 20);
    line_at(LONG_TEXT, 45 - line_width(LONG_TEXT), 4);

    return looks_so(window) && good;
}

/* A mark at the right of its text, a text at the far side of its mark, and one in a wider font. */
static int beside(void)
{
    void *window = button(BS_CHECKBOX | BS_LEFTTEXT, "&Left", 100, 16);
    int good;

    mark_at(87, 1);
    line_at("&Left", 2, 1);
    good = looks_so(window);

    window = button(BS_CHECKBOX | BS_RIGHT, "&Right", 100, 16);
    mark_at(0, 1);
    line_at("&Right", 98 - line_width("&Right"), 1);
    good = looks_so(window) && good;

    /* System's "0" is 8 wide, 2 more than the dialogs' font's. */
    font = GetStockObject(SYSTEM_FONT);
    window = button(BS_CHECKBOX, "&Wide", 100, 17);
    mark_at(0, 2);
    line_at("&Wide", 19, 0);
    font = GetStockObject(DEFAULT_GUI_FONT);

    return looks_so(window) && good;
}

#define REPORT "Allow &reports of what is done with this program"

/* Lines beside a mark, which stands by their middle, the first or the last; with the focus once. */
static int mark_and_lines(void)
{
    void *window = button(BS_CHECKBOX | BS_MULTILINE, REPORT, 150, 50);
    RECT size = lines_in(REPORT, 130, 48);
    int y = (50 - (int) size.bottom - 1) / 2;
    int good;

    SendMessageA(window, WM_SETFOCUS, 0, 0);
    mark_at(0, 18);
    lines_at(REPORT, 18, y, size);
    dots(17, y - 1, 18 + (int) size.right + 1, y + (int) size.bottom + 2);
    good = size.bottom > 13 && looks_so(window);

    window = button(BS_CHECKBOX | BS_MULTILINE | BS_TOP, REPORT, 150, 50);
    mark_at(0, 1);
    lines_at(REPORT, 18, 1, size);
    good = looks_so(window) && good;

    window = button(BS_CHECKBOX | BS_MULTILINE | BS_BOTTOM, REPORT, 150, 50);
    mark_at(0, 35);
    lines_at(REPORT, 18, 50 - (int) size.bottom - 2, size);

    return looks_so(window) && good;
}

/* A group box's frame, from half its font's height down, and its label over it. */
static void group_frame(int x, int text_width)
{
    RECT frame = {0, 6, width, height};
    RECT behind = {x - 2, 0, x + text_width + 2, 13};

    DrawEdge(wanted_dc, &frame, EDGE_ETCHED, BF_RECT);
    FillRect(wanted_dc, &behind, (void *) (COLOR_BTNFACE + 1));
}

static int grouped(void)
{
    void *window = button(BS_GROUPBOX | BS_CENTER, "&Middle", 151, 50);
    int text_width = line_width("&Middle");
    int x = (151 - text_width - 4) / 2 + 2;
    int good;

    group_frame(x, text_width);
    line_at("&Middle", x, 0);
    good = looks_so(window);

    window = button(BS_GROUPBOX | BS_RIGHT, "&End", 150, 50);
    text_width = line_width("&End");
    group_frame(141 - text_width, text_width);
    line_at("&End", 141 - text_width, 0);
    good = looks_so(window) && good;

    window = button(BS_GROUPBOX | WS_DISABLED, "&Off", 150, 50);
    group_frame(9, line_width("&Off"));
    SetTextColor(wanted_dc, GetSysColor(COLOR_BTNHIGHLIGHT));
    line_at("&Off", 10, 1);
    SetTextColor(wanted_dc, GetSysColor(COLOR_BTNSHADOW));
    line_at("&Off", 9, 0);

    return looks_so(window) && good;
}

/* A button that is to show a picture shows nothing without one, then it in its text's place. */
static int pictured(void)
{
    void *window = button(BS_BITMAP, "none", 60, 30);
    int good;

    SendMessageA(window, WM_SETFOCUS, 0, 0);
    push_edges(0, 0);
    good = looks_so(window);

    window = button(BS_CHECKBOX | BS_ICON, "none", 60, 30);
    mark_at(0, 8);
    good = looks_so(window) && good;

    window = button(BS_CHECKBOX | BS_BITMAP, "none", 60, 30);
    mark_at(0, 8);
    mark_at(18, 8);
    SelectObject(mark_dc, no_mark);
    SendMessageA(window, BM_SETIMAGE, IMAGE_BITMAP, (long) mark);

    return looks_so(window) && good;
}

/* A check box held is the face's colour inside, until it is let go of. */
static int held_mark(void)
{
    RECT inside = {2, 2, 11, 11};
    void *window = button(BS_CHECKBOX, "", MARK, MARK);
    int good;

    SelectObject(mark_dc, mark);
    SendMessageA(window, BM_SETSTATE, 1, 0);
    mark_at(0, 0);
    FillRect(wanted_dc, &inside, (void *) (COLOR_BTNFACE + 1));
    good = looks_so(window);

    window = button(BS_CHECKBOX, "", MARK, MARK);
    SendMessageA(window, BM_SETSTATE, 1, 0);
    SendMessageA(window, BM_SETSTATE, 0, 0);
    mark_at(0, 0);

    return looks_so(window) && good;
}

/* The default push button held: a line of shadow inside its frame, and no edges. */
static int held_default(void)
{
    void *window = button(BS_DEFPUSHBUTTON, "&Side", 100, 40);
    RECT line = {1, 1, 99, 39};
    RECT face = {2, 2, 98, 38};

    SendMessageA(window, BM_SETSTATE, 1, 0);
    black_frame();
    FillRect(wanted_dc, &line, (void *) (COLOR_BTNSHADOW + 1));
    FillRect(wanted_dc, &face, (void *) (COLOR_BTNFACE + 1));
    line_at("&Side", (100 - line_width("&Side")) / 2 + 1, 14);

    return looks_so(window);
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    void *plain;
    void *dc;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "ButtonLooks";
    RegisterClassA(&window_class);
    parent = CreateWindowExA(0, "ButtonLooks", "looks", WS_OVERLAPPED | WS_VISIBLE, 20, 20, 300,
                             200, 0, 0, GetModuleHandleA(0), 0);
    UpdateWindow(parent);
    font = GetStockObject(DEFAULT_GUI_FONT);

    dc = GetDC(parent);
    wanted_dc = CreateCompatibleDC(dc);
    found_dc = CreateCompatibleDC(dc);
    mark_dc = CreateCompatibleDC(dc);
    wanted = CreateCompatibleBitmap(dc, WIDTH, HEIGHT);
    found = CreateCompatibleBitmap(dc, WIDTH, HEIGHT);
    mark = CreateCompatibleBitmap(dc, MARK, MARK);
    ReleaseDC(parent, dc);
    SelectObject(wanted_dc, wanted);
    SelectObject(found_dc, found);
    no_mark = SelectObject(mark_dc, mark);
    SetBkMode(wanted_dc, TRANSPARENT);
    /* A focus rectangle's dots are the ground's colour taken from itself: black. */
    SetBkColor(wanted_dc, GetSysColor(COLOR_BTNFACE));

    plain = button(BS_CHECKBOX, "", MARK, MARK);
    dc = GetDC(plain);
    BitBlt(mark_dc, 0, 0, MARK, MARK, dc, 0, 0, SRCCOPY);
    ReleaseDC(plain, dc);
    DestroyWindow(plain);

    checks |= aligned() ? APP_LOOKS_ALIGNED : 0;
    checks |= in_lines() ? APP_LOOKS_IN_LINES : 0;
    checks |= cut() ? APP_LOOKS_CUT : 0;
    checks |= beside() ? APP_LOOKS_BESIDE : 0;
    checks |= mark_and_lines() ? APP_LOOKS_MARK_AND_LINES : 0;
    checks |= grouped() ? APP_LOOKS_GROUPED : 0;
    checks |= pictured() ? APP_LOOKS_PICTURED : 0;
    checks |= held_mark() ? APP_LOOKS_HELD_MARK : 0;
    checks |= held_default() ? APP_LOOKS_HELD_DEFAULT : 0;

    DestroyWindow(parent);
    DeleteDC(wanted_dc);
    DeleteDC(found_dc);
    DeleteDC(mark_dc);
    DeleteObject(wanted);
    DeleteObject(found);
    DeleteObject(mark);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
