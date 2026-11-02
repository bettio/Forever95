/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Drawing text and rectangles, a program's caret, and asking for paint:
 * DrawTextA, DrawFocusRect, FrameRect, InvertRect, the caret calls,
 * RedrawWindow, ValidateRect, WM_SETREDRAW, ScrollWindowEx and ScrollWindow.
 *
 * Window m is a WS_OVERLAPPEDWINDOW at 40,40 360x260 that owns the step
 * timer, with children a (10,10 100x60) and b (130,10 100x60). p is a
 * WS_CLIPCHILDREN window at 411,41 200x150, so that its client starts on
 * screen coordinates of the other parity from m's, with child q. s, at
 * 40,320 300x150, paints its client in 20-pixel cells of four colours and
 * has child c; it is what the scrolls move. w is a pop-up laid over part of
 * s for one scroll.
 *
 * Widths are the font's, and the reference machine's font is not every
 * machine's: a width is printed as its difference from an extent the probe
 * measures with GetTextExtentPointA at run time (dw=), and what text drawn
 * does is printed as counts and yes/no answers, so a line holds wherever
 * the rule is the same. Heights are printed as they come.
 *
 * Trace kinds: S, D, G and R as in every probe. The caret's WM_SYSTIMER is
 * never traced: when it comes is the clock's.
 *
 * Phases:
 *   - metrics: the font's metrics, an extent's height, the caret's blink
 *     time, the display's depth;
 *   - text_calc: DrawTextA with DT_CALCRECT: counts, line ends, word
 *     breaks, tabs, prefixes, alignment, the answers;
 *   - text_draw: DrawTextA drawing: clipping, the background, the prefix's
 *     underline, tab stops, the answers for vertical alignment;
 *   - text_ellipsis: the three ellipses with DT_MODIFYSTRING;
 *   - fig_focus, fig_frame, fig_invert: DrawFocusRect, FrameRect and
 *     InvertRect on white, button face and black, at even and odd
 *     coordinates in m and in p, drawn twice where they invert;
 *   - rdw_*: RedrawWindow's flags one group at a time, and what the update
 *     areas and the paint that follows say;
 *   - validate: ValidateRect on a strip, a hole and the whole;
 *   - setredraw: WM_SETREDRAW off and on for a child, then the Compact
 *     Disc Player's RedrawWindow and UpdateWindow;
 *   - caret_*: the caret calls' answers, its pixels shown and hidden, gray
 *     and of size 0, inside BeginPaint and EndPaint, its window destroyed;
 *   - scr_*: ScrollWindowEx and ScrollWindow on s: directions, a scroll
 *     rectangle, a clip rectangle, children, an update already pending, a
 *     window over part of s, the caret, the answers.
 * Pixels use Q20MENU's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, the first of which follows as q=.
 */

#include "PROBE.H"

#define Q30_SCREEN_W 640
#define Q30_SCREEN_H 480
#define Q30_TICK_MS 400
#define Q30_TIMER 1

/* Spelled here: newer than the VC++ 2.0 headers. */
#define Q30_WM_SYSTIMER 0x0118
#define Q30_DT_PATH_ELLIPSIS 0x00004000
#define Q30_DT_END_ELLIPSIS 0x00008000
#define Q30_DT_MODIFYSTRING 0x00010000
#define Q30_DT_WORD_ELLIPSIS 0x00040000
/* What the Compact Disc Player draws its title with. */
#define Q30_DT_CDPLAYER 0x00000924
#define Q30_BLINK_MS 5000

__declspec(dllimport) HBRUSH WINAPI GetSysColorBrush(int index);

#define Q30_FIELD 24
#define Q30_FIGURE 14

#define Q30_FOCUS 1
#define Q30_FRAME 2
#define Q30_INVERT 3

#define Q30_CELL 20
#define Q30_GRID_STEP 10
#define Q30_GRID_COLUMNS 29
#define Q30_GRID_ROWS 12

#define Q30_ID_A 5
#define Q30_ID_B 6
#define Q30_ID_Q 7
#define Q30_ID_C 8
#define Q30_ID_K 9

static LRESULT CALLBACK q30_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static HINSTANCE q30_instance;
static HWND q30_m;
static HWND q30_a;
static HWND q30_b;
static HWND q30_p;
static HWND q30_q;
static HWND q30_s;
static HWND q30_c;
static HWND q30_w;
static HWND q30_dead;
static const char *q30_next_name;
static int q30_step;
static int q30_dispatching;
static int q30_timer_on;
static int q30_in_tick;
static int q30_caret_paint;
static UINT q30_blink_before;
static HDC q30_dc;
static TEXTMETRIC q30_tm;
static HBRUSH q30_cells[4];
static COLORREF q30_unknown;
static int q30_has_unknown;
static char q30_buffer[64];

static DWORD q30_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q30_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q30_absolute(x, Q30_SCREEN_W),
                q30_absolute(y, Q30_SCREEN_H), 0, 0);
}

/* Out of the way of every window and every pixel the probe reads. */
static void q30_park_pointer(void)
{
    q30_move(Q30_SCREEN_W - 1, Q30_SCREEN_H - 1);
}

static void q30_arm(void)
{
    if (!q30_timer_on && !q30_in_tick) {
        SetTimer(q30_m, Q30_TIMER, Q30_TICK_MS, NULL);
        q30_timer_on = 1;
    }
}

static void q30_disarm(void)
{
    if (q30_timer_on) {
        KillTimer(q30_m, Q30_TIMER);
        q30_timer_on = 0;
    }
}

typedef struct Q30Colour
{
    COLORREF colour;
    char code;
} Q30Colour;

static const Q30Colour q30_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

/* The four colours s's cells are painted in, left to right and down. */
static const COLORREF q30_cell_colours[4] = {RGB(255, 0, 0), RGB(0, 255, 0), RGB(0, 0, 255),
                                             RGB(255, 255, 0)};

static char q30_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q30_colours) / sizeof(q30_colours[0]); index++) {
        if (q30_colours[index].colour == colour) {
            return q30_colours[index].code;
        }
    }
    return '?';
}

/* Where a point of @p window's client is on the screen. */
static POINT q30_screen_point(HWND window, long x, long y)
{
    POINT point;

    point.x = x;
    point.y = y;
    ClientToScreen(window, &point);
    return point;
}

/* @p count pixels of @p window's client from @p x, @p y into @p text, as letters. */
static void q30_read(HWND window, long x, long y, long count, char *text)
{
    POINT origin = q30_screen_point(window, x, y);
    HDC screen = GetDC(NULL);
    long index;

    for (index = 0; index < count; index++) {
        COLORREF colour = GetPixel(screen, origin.x + index, origin.y);

        text[index] = q30_colour_char(colour);
        if (text[index] == '?' && !q30_has_unknown) {
            q30_unknown = colour;
            q30_has_unknown = 1;
        }
    }
    text[count] = '\0';
    ReleaseDC(NULL, screen);
}

/* How many pixels of @p window's client in the rectangle are not @p colour. */
static long q30_other_than(HWND window, long left, long top, long right, long bottom,
                           COLORREF colour)
{
    POINT origin = q30_screen_point(window, 0, 0);
    HDC screen = GetDC(NULL);
    long count = 0;
    long x;
    long y;

    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++) {
            if (GetPixel(screen, origin.x + x, origin.y + y) != colour) {
                count++;
            }
        }
    }
    ReleaseDC(NULL, screen);
    return count;
}

/* How many pixels of one row of @p window's client are exactly @p colour. */
static long q30_count_row(HWND window, long left, long right, long y, COLORREF colour)
{
    POINT origin = q30_screen_point(window, 0, y);
    HDC screen = GetDC(NULL);
    long count = 0;
    long x;

    for (x = left; x < right; x++) {
        if (GetPixel(screen, origin.x + x, origin.y) == colour) {
            count++;
        }
    }
    ReleaseDC(NULL, screen);
    return count;
}

/* One line of pixels of @p window's client. */
static void q30_row(const char *name, HWND window, long x, long y, long count)
{
    char text[Q30_FIELD + 1];

    if (count > Q30_FIELD) {
        count = Q30_FIELD;
    }
    q30_has_unknown = 0;
    q30_read(window, x, y, count, text);
    probe_start("row");
    probe_str("f", name);
    probe_s32("x", x);
    probe_s32("y", y);
    probe_str("px", text);
    if (q30_has_unknown) {
        probe_hex("q", (DWORD) q30_unknown);
    }
    probe_end();
}

static void q30_fill(HWND window, long left, long top, long right, long bottom, COLORREF colour)
{
    RECT rect;
    HDC dc = GetDC(window);
    HBRUSH brush = CreateSolidBrush(colour);

    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
    ReleaseDC(window, dc);
}

static void q30_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

/* ---- metrics ---------------------------------------------------------- */

static void q30_metrics(void)
{
    HDC dc = GetDC(q30_m);
    SIZE size;
    int bits;
    int planes;

    GetTextMetricsA(dc, &q30_tm);
    GetTextExtentPointA(dc, "Wi", 2, &size);
    bits = GetDeviceCaps(dc, BITSPIXEL);
    planes = GetDeviceCaps(dc, PLANES);
    ReleaseDC(q30_m, dc);
    q30_blink_before = GetCaretBlinkTime();

    probe_start("metrics");
    probe_s32("h", q30_tm.tmHeight);
    probe_s32("asc", q30_tm.tmAscent);
    probe_s32("desc", q30_tm.tmDescent);
    probe_s32("ilead", q30_tm.tmInternalLeading);
    probe_s32("elead", q30_tm.tmExternalLeading);
    probe_s32("ave", q30_tm.tmAveCharWidth);
    probe_end();
    probe_start("extent");
    probe_s32("cy", size.cy);
    probe_u32("cy_is_h", (DWORD) (size.cy == q30_tm.tmHeight));
    probe_end();
    probe_start("display");
    probe_s32("bits", bits);
    probe_s32("planes", planes);
    probe_u32("blink", (DWORD) q30_blink_before);
    probe_end();
}

/* ---- text ------------------------------------------------------------- */

static long q30_ext(const char *text)
{
    SIZE size;

    GetTextExtentPointA(q30_dc, text, lstrlenA(text), &size);
    return size.cx;
}

/*
 * DrawTextA asked only for its rectangle, in a @p width x @p height one at
 * 20,30: the answer, where the left and top went, and the size against the
 * width the probe expects and @p lines lines of the font's height.
 */
static void q30_calc(const char *name, const char *text, int count, UINT format, long width,
                     long height, long expect_width, long lines)
{
    RECT rect;
    int answer;

    q30_set_rect(&rect, 20, 30, 20 + width, 30 + height);
    answer = DrawTextA(q30_dc, text, count, &rect, format | DT_CALCRECT);
    probe_start("calc");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_s32("dl", rect.left - 20);
    probe_s32("dt", rect.top - 30);
    probe_s32("dw", (rect.right - rect.left) - expect_width);
    probe_s32("dh", (rect.bottom - rect.top) - lines * q30_tm.tmHeight);
    probe_end();
}

/* Centred, a left edge is at half of what the text leaves, rounded down or up. */
static void q30_calc_centre(const char *name, const char *text, UINT format, long width)
{
    RECT rect;
    int answer;
    long left;
    long spare = width - q30_ext(text);

    q30_set_rect(&rect, 20, 30, 20 + width, 30 + 100);
    answer = DrawTextA(q30_dc, text, -1, &rect, format | DT_CALCRECT);
    left = rect.left - 20;
    probe_start("centre");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("kept", (DWORD) (left == 0));
    probe_u32("half", (DWORD) (left == spare / 2 || left == (spare + 1) / 2));
    probe_u32("all", (DWORD) (left == spare));
    probe_s32("dw", (rect.right - rect.left) - q30_ext(text));
    probe_s32("dt", rect.top - 30);
    probe_s32("dh", (rect.bottom - rect.top) - q30_tm.tmHeight);
    probe_end();
}

static void q30_text_calc(void)
{
    long ab = q30_ext("ab");
    long ave = q30_tm.tmAveCharWidth;

    q30_calc("plain", "Hello", -1, 0, 200, 100, q30_ext("Hello"), 1);
    q30_calc("count", "Hello world", 5, 0, 200, 100, q30_ext("Hello"), 1);
    q30_calc("count0", "Hello", 0, 0, 200, 100, 0, 0);
    q30_calc("empty", "", -1, 0, 200, 100, 0, 0);
    q30_calc("lf", "ab\nab", -1, 0, 200, 100, ab, 2);
    q30_calc("cr", "ab\rab", -1, 0, 200, 100, ab, 2);
    q30_calc("crlf", "ab\r\nab", -1, 0, 200, 100, ab, 2);
    q30_calc("lflf", "ab\n\nab", -1, 0, 200, 100, ab, 3);
    q30_calc("trail_lf", "ab\n", -1, 0, 200, 100, ab, 1);
    q30_calc("crlf_one", "ab\r\nab", -1, DT_SINGLELINE, 200, 100, q30_ext("ab\r\nab"), 1);
    q30_calc("wrap", "aaa bbb ccc", -1, DT_WORDBREAK, q30_ext("aaa bbb") + 1, 100,
             q30_ext("aaa bbb"), 2);
    q30_calc("wrap_exact", "aaa bbb ccc", -1, DT_WORDBREAK, q30_ext("aaa bbb"), 100,
             q30_ext("aaa bbb"), 2);
    q30_calc("wrap_long", "aaaaaaaa bb", -1, DT_WORDBREAK, q30_ext("aaaa"), 100,
             q30_ext("aaaaaaaa"), 2);
    q30_calc("wrap_spaces", "aaa   bbb", -1, DT_WORDBREAK, q30_ext("aaa") + 1, 100,
             q30_ext("aaa"), 2);
    q30_calc("wrap_lf", "aaa bbb\nccc", -1, DT_WORDBREAK, 200, 100, q30_ext("aaa bbb"), 2);
    q30_calc("wrap_one", "aaa bbb ccc", -1, DT_WORDBREAK | DT_SINGLELINE, q30_ext("aaa") + 1,
             100, q30_ext("aaa bbb ccc"), 1);
    q30_calc("nowrap", "aaa bbb ccc", -1, 0, q30_ext("aaa") + 1, 100, q30_ext("aaa bbb ccc"),
             1);
    q30_calc("tab", "a\tb", -1, DT_EXPANDTABS, 200, 100, 8 * ave + q30_ext("b"), 1);
    q30_calc("tab_two", "a\t\tb", -1, DT_EXPANDTABS, 200, 100, 16 * ave + q30_ext("b"), 1);
    q30_calc("tab_raw", "a\tb", -1, 0, 200, 100, q30_ext("a\tb"), 1);
    q30_calc("prefix", "&File", -1, 0, 200, 100, q30_ext("File"), 1);
    q30_calc("prefix_amp", "a&&b", -1, 0, 200, 100, q30_ext("a&b"), 1);
    q30_calc("prefix_end", "x&", -1, 0, 200, 100, q30_ext("x"), 1);
    q30_calc("prefix_two", "&a&b", -1, 0, 200, 100, q30_ext("ab"), 1);
    q30_calc("noprefix", "&File", -1, DT_NOPREFIX, 200, 100, q30_ext("&File"), 1);
    q30_calc("extlead", "ab\nab", -1, DT_EXTERNALLEADING, 200, 100, ab, 2);
    q30_calc("right", "ab", -1, DT_RIGHT, 200, 100, ab, 1);
    q30_calc("vcenter", "ab", -1, DT_VCENTER | DT_SINGLELINE, 200, 100, ab, 1);
    q30_calc("bottom", "ab", -1, DT_BOTTOM | DT_SINGLELINE, 200, 100, ab, 1);
    q30_calc("vcenter_ml", "ab", -1, DT_VCENTER, 200, 100, ab, 1);
    q30_calc("cdplayer", "Track 1", -1, Q30_DT_CDPLAYER, 200, 40, q30_ext("Track 1"), 1);
    q30_calc("inverted", "ab", -1, 0, -10, 100, ab, 1);
    q30_calc("end_ellipsis", "abcdefgh", -1, Q30_DT_END_ELLIPSIS | DT_SINGLELINE,
             q30_ext("abc...") + 1, 100, q30_ext("abc..."), 1);
    q30_calc_centre("centre", "ab", DT_CENTER, 201);
    q30_calc_centre("centre_odd", "ab", DT_CENTER, 200);
    q30_calc_centre("right", "ab", DT_RIGHT, 200);
    q30_calc_centre("centre_one", "ab", DT_CENTER | DT_SINGLELINE, 200);
}

/* m's client white again where the text phases draw. */
static void q30_blank(void)
{
    q30_fill(q30_m, 0, 100, 340, 230, RGB(255, 255, 255));
}

/* The first column, from @p from, of m's client rows top..bottom that has anything but white. */
static long q30_first_ink(long from, long to, long top, long bottom)
{
    long x;

    for (x = from; x < to; x++) {
        if (q30_other_than(q30_m, x, top, x + 1, bottom, RGB(255, 255, 255)) != 0) {
            return x;
        }
    }
    return -1;
}

/* The row, counted from @p top, where @p width black pixels from @p left run unbroken. */
static long q30_underline(long left, long width, long top, long rows)
{
    long y;

    for (y = 0; y < rows; y++) {
        if (q30_count_row(q30_m, left, left + width, top + y, RGB(0, 0, 0)) == width) {
            return y;
        }
    }
    return -1;
}

static int q30_draw(const char *text, int count, long left, long top, long right, long bottom,
                    UINT format)
{
    RECT rect;

    q30_set_rect(&rect, left, top, right, bottom);
    return DrawTextA(q30_dc, text, count, &rect, format);
}

static void q30_text_draw(void)
{
    long abc = q30_ext("abc");
    long wide = q30_ext("abcdefghij");
    long ab = q30_ext("ab");
    long f = q30_ext("F");
    long amp = q30_ext("&");
    long ave = q30_tm.tmAveCharWidth;
    long eight;
    long four;
    long row;
    int answer;
    int clipped;
    int unclipped;
    int above;
    int below;

    SetBkMode(q30_dc, TRANSPARENT);
    SetTextColor(q30_dc, RGB(0, 0, 0));

    q30_blank();
    answer = q30_draw("abcdefghij", -1, 20, 110, 20 + abc, 110 + 16, 0);
    clipped = q30_other_than(q30_m, 20 + abc, 104, 20 + wide + 4, 130, RGB(255, 255, 255)) != 0;
    q30_blank();
    q30_draw("abcdefghij", -1, 20, 110, 20 + abc, 110 + 16, DT_NOCLIP);
    unclipped = q30_other_than(q30_m, 20 + abc, 104, 20 + wide + 4, 130, RGB(255, 255, 255)) != 0;
    probe_start("clip");
    probe_s32("r", answer);
    probe_u32("out", (DWORD) clipped);
    probe_u32("noclip_out", (DWORD) unclipped);
    probe_end();

    q30_blank();
    answer = q30_draw("ab", -1, 20, 150, 120, 156, DT_SINGLELINE | DT_VCENTER);
    above = q30_other_than(q30_m, 15, 130, 130, 150, RGB(255, 255, 255)) != 0;
    below = q30_other_than(q30_m, 15, 156, 130, 180, RGB(255, 255, 255)) != 0;
    probe_start("vclip");
    probe_s32("r", answer);
    probe_u32("above", (DWORD) above);
    probe_u32("below", (DWORD) below);
    probe_end();

    q30_blank();
    SetBkMode(q30_dc, OPAQUE);
    SetBkColor(q30_dc, RGB(255, 255, 0));
    answer = q30_draw("ab", -1, 20, 110, 120, 140, 0);
    row = 100 - q30_count_row(q30_m, 20, 120, 111, RGB(255, 255, 255));
    probe_start("opaque");
    probe_s32("r", answer);
    probe_u32("text", (DWORD) (row == ab));
    probe_u32("rect", (DWORD) (row == 100));
    probe_u32("below", (DWORD) (q30_other_than(q30_m, 20, 110 + q30_tm.tmHeight, 120, 140,
                                                RGB(255, 255, 255)) != 0));
    probe_end();
    q30_blank();
    answer = q30_draw("ab", -1, 20, 110, 120, 150, DT_SINGLELINE | DT_VCENTER);
    probe_start("opaque_vc");
    probe_s32("r", answer);
    probe_u32("top_row", (DWORD) (q30_other_than(q30_m, 20, 110, 120, 111,
                                                  RGB(255, 255, 255)) != 0));
    probe_end();
    SetBkMode(q30_dc, TRANSPARENT);

    q30_blank();
    q30_draw("&F", -1, 20, 110, 120, 140, 0);
    row = q30_underline(20, f, 110, 20);
    probe_start("underline");
    probe_str("f", "prefix");
    probe_u32("found", (DWORD) (row >= 0));
    probe_s32("row", row);
    probe_end();
    q30_blank();
    q30_draw("&&F", -1, 20, 110, 120, 140, 0);
    row = q30_underline(20 + amp, f, 110, 20);
    probe_start("underline");
    probe_str("f", "amp");
    probe_u32("found", (DWORD) (row >= 0));
    probe_end();
    q30_blank();
    q30_draw("&F", -1, 20, 110, 120, 140, DT_NOPREFIX);
    row = q30_underline(20 + amp, f, 110, 20);
    probe_start("underline");
    probe_str("f", "noprefix");
    probe_u32("found", (DWORD) (row >= 0));
    probe_end();

    q30_blank();
    q30_draw("a\tb", -1, 20, 110, 320, 140, DT_EXPANDTABS);
    eight = q30_first_ink(20 + q30_ext("a"), 320, 110, 110 + q30_tm.tmHeight);
    q30_blank();
    q30_draw("a\tb", -1, 20, 110, 320, 140, DT_EXPANDTABS | DT_TABSTOP | 0x0400);
    four = q30_first_ink(20 + q30_ext("a"), 320, 110, 110 + q30_tm.tmHeight);
    probe_start("tabstop");
    probe_u32("drawn", (DWORD) (four >= 0));
    probe_s32("d", (eight - four) - 4 * ave);
    probe_end();

    q30_blank();
    answer = q30_draw("ab", -1, 20, 110, 120, 150, DT_SINGLELINE | DT_VCENTER);
    probe_start("answer");
    probe_str("f", "vcenter");
    probe_s32("r", answer);
    probe_end();
    answer = q30_draw("ab", -1, 20, 110, 120, 150, DT_SINGLELINE | DT_BOTTOM);
    probe_start("answer");
    probe_str("f", "bottom");
    probe_s32("r", answer);
    probe_end();
    answer = q30_draw("ab\nab", -1, 20, 110, 120, 150, DT_VCENTER);
    probe_start("answer");
    probe_str("f", "vcenter_ml");
    probe_s32("r", answer);
    probe_end();
    answer = q30_draw("Track 1", -1, 20, 110, 220, 150, Q30_DT_CDPLAYER);
    probe_start("answer");
    probe_str("f", "cdplayer");
    probe_s32("r", answer);
    probe_end();
    q30_blank();
}

/* The text written back by DT_MODIFYSTRING, in a rectangle @p width wide. */
static void q30_ellipsis(const char *name, const char *text, UINT format, long width)
{
    RECT rect;
    int answer;

    lstrcpyA(q30_buffer, text);
    q30_set_rect(&rect, 20, 110, 20 + width, 110 + 16);
    answer = DrawTextA(q30_dc, q30_buffer, -1, &rect, format | DT_SINGLELINE);
    probe_start("ellipsis");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_str("t", q30_buffer);
    probe_end();
}

static void q30_text_ellipsis(void)
{
    SetBkMode(q30_dc, TRANSPARENT);
    q30_blank();
    q30_ellipsis("end", "abcdefgh", Q30_DT_END_ELLIPSIS | Q30_DT_MODIFYSTRING,
                 q30_ext("abc...") + 1);
    q30_ellipsis("end_fits", "abc", Q30_DT_END_ELLIPSIS | Q30_DT_MODIFYSTRING, 200);
    q30_ellipsis("end_kept", "abcdefgh", Q30_DT_END_ELLIPSIS, q30_ext("abc...") + 1);
    q30_ellipsis("path", "c:\\dir\\sub\\file.txt", Q30_DT_PATH_ELLIPSIS | Q30_DT_MODIFYSTRING,
                 q30_ext("c:\\...\\file.txt") + 1);
    q30_ellipsis("word", "aaa bbb ccc", Q30_DT_WORD_ELLIPSIS | Q30_DT_MODIFYSTRING,
                 q30_ext("aaa bbb...") + 1);
    q30_ellipsis("end_word", "aaa bbbbbb", Q30_DT_END_ELLIPSIS | Q30_DT_MODIFYSTRING,
                 q30_ext("aaa bb...") + 1);
    q30_blank();
}

/* ---- rectangles ----------------------------------------------------------- */

static int q30_figure_draw(HWND window, int kind, const RECT *rect, HBRUSH brush)
{
    HDC dc = GetDC(window);
    int answer;

    if (kind == Q30_FOCUS) {
        answer = DrawFocusRect(dc, rect);
    } else if (kind == Q30_FRAME) {
        answer = FrameRect(dc, rect, brush);
    } else {
        answer = InvertRect(dc, rect);
    }
    ReleaseDC(window, dc);
    return answer;
}

/*
 * A figure of @p kind in @p window, read as three rows of 14 pixels from two
 * left of it: its top, the row under the top and its bottom. One that
 * inverts is drawn again, and whether every pixel came back is printed; a
 * frame is painted over with @p background after.
 */
static void q30_figure(const char *name, HWND window, int kind, long left, long top, long right,
                       long bottom, HBRUSH brush, COLORREF background)
{
    RECT rect;
    char top_row[Q30_FIGURE + 1];
    char second_row[Q30_FIGURE + 1];
    char bottom_row[Q30_FIGURE + 1];
    long x0 = (left < right ? left : right) - 2;
    long y0 = top < bottom ? top : bottom;
    long y1 = (top < bottom ? bottom : top) - 1;
    int answer;
    int again = 0;
    long left_over = 0;

    if (y1 < y0) {
        y1 = y0;
    }
    q30_set_rect(&rect, left, top, right, bottom);
    q30_has_unknown = 0;
    answer = q30_figure_draw(window, kind, &rect, brush);
    q30_read(window, x0, y0, Q30_FIGURE, top_row);
    q30_read(window, x0, y0 + 1, Q30_FIGURE, second_row);
    q30_read(window, x0, y1, Q30_FIGURE, bottom_row);
    if (kind == Q30_FRAME) {
        q30_fill(window, x0, y0 - 2, x0 + Q30_FIGURE, y1 + 3, background);
    } else {
        again = q30_figure_draw(window, kind, &rect, brush);
        left_over = q30_other_than(window, x0, y0 - 2, x0 + Q30_FIGURE, y1 + 3, background);
    }
    probe_start("fig");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_str("t", top_row);
    probe_str("m", second_row);
    probe_str("b", bottom_row);
    if (kind != Q30_FRAME) {
        probe_s32("r2", again);
        probe_u32("back", (DWORD) (left_over == 0));
    }
    if (q30_has_unknown) {
        probe_hex("q", (DWORD) q30_unknown);
    }
    probe_end();
}

/* Bands of white, button face and black, 20 rows each, from @p top of @p window's client. */
static void q30_bands(HWND window, long top, long right)
{
    q30_fill(window, 0, top, right, top + 20, RGB(255, 255, 255));
    q30_fill(window, 0, top + 20, right, top + 40, RGB(192, 192, 192));
    q30_fill(window, 0, top + 40, right, top + 60, RGB(0, 0, 0));
}

static void q30_fig_focus(void)
{
    q30_bands(q30_m, 110, 340);
    q30_bands(q30_p, 10, 190);
    q30_figure("w_even_m", q30_m, Q30_FOCUS, 20, 116, 30, 122, NULL, RGB(255, 255, 255));
    q30_figure("w_odd_m", q30_m, Q30_FOCUS, 41, 117, 51, 123, NULL, RGB(255, 255, 255));
    q30_figure("s_even_m", q30_m, Q30_FOCUS, 20, 136, 30, 142, NULL, RGB(192, 192, 192));
    q30_figure("s_odd_m", q30_m, Q30_FOCUS, 41, 137, 51, 143, NULL, RGB(192, 192, 192));
    q30_figure("k_even_m", q30_m, Q30_FOCUS, 20, 156, 30, 162, NULL, RGB(0, 0, 0));
    q30_figure("k_odd_m", q30_m, Q30_FOCUS, 41, 157, 51, 163, NULL, RGB(0, 0, 0));
    q30_figure("w_even_p", q30_p, Q30_FOCUS, 20, 16, 30, 22, NULL, RGB(255, 255, 255));
    q30_figure("w_odd_p", q30_p, Q30_FOCUS, 41, 17, 51, 23, NULL, RGB(255, 255, 255));
    q30_figure("s_even_p", q30_p, Q30_FOCUS, 20, 36, 30, 42, NULL, RGB(192, 192, 192));
    q30_figure("k_even_p", q30_p, Q30_FOCUS, 20, 56, 30, 62, NULL, RGB(0, 0, 0));
    q30_figure("w_thin_m", q30_m, Q30_FOCUS, 70, 116, 71, 122, NULL, RGB(255, 255, 255));
    q30_figure("w_flat_m", q30_m, Q30_FOCUS, 90, 116, 100, 117, NULL, RGB(255, 255, 255));
    q30_figure("w_inv_m", q30_m, Q30_FOCUS, 130, 122, 120, 116, NULL, RGB(255, 255, 255));
    q30_figure("w_empty_m", q30_m, Q30_FOCUS, 150, 116, 150, 122, NULL, RGB(255, 255, 255));
}

static void q30_fig_frame(void)
{
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));

    q30_bands(q30_m, 110, 340);
    q30_figure("black", q30_m, Q30_FRAME, 20, 116, 30, 122, (HBRUSH) GetStockObject(BLACK_BRUSH),
               RGB(255, 255, 255));
    q30_figure("highlight", q30_m, Q30_FRAME, 41, 117, 51, 123, GetSysColorBrush(COLOR_HIGHLIGHT),
               RGB(255, 255, 255));
    q30_figure("red", q30_m, Q30_FRAME, 70, 116, 80, 122, red, RGB(255, 255, 255));
    q30_figure("sysindex", q30_m, Q30_FRAME, 90, 116, 100, 122, (HBRUSH) (COLOR_HIGHLIGHT + 1),
               RGB(255, 255, 255));
    q30_figure("red_on_s", q30_m, Q30_FRAME, 20, 136, 30, 142, red, RGB(192, 192, 192));
    q30_figure("thin", q30_m, Q30_FRAME, 110, 116, 111, 122, red, RGB(255, 255, 255));
    q30_figure("inv", q30_m, Q30_FRAME, 140, 122, 130, 116, red, RGB(255, 255, 255));
    q30_figure("empty", q30_m, Q30_FRAME, 160, 116, 160, 122, red, RGB(255, 255, 255));
    DeleteObject(red);
}

static void q30_fig_invert(void)
{
    q30_bands(q30_m, 110, 340);
    q30_figure("w", q30_m, Q30_INVERT, 20, 116, 30, 122, NULL, RGB(255, 255, 255));
    q30_figure("s", q30_m, Q30_INVERT, 20, 136, 30, 142, NULL, RGB(192, 192, 192));
    q30_figure("k", q30_m, Q30_INVERT, 20, 156, 30, 162, NULL, RGB(0, 0, 0));
    q30_figure("w_odd_p", q30_p, Q30_INVERT, 41, 17, 51, 23, NULL, RGB(255, 255, 255));
    q30_figure("inv", q30_m, Q30_INVERT, 70, 122, 60, 116, NULL, RGB(255, 255, 255));
    q30_figure("empty", q30_m, Q30_INVERT, 90, 116, 90, 122, NULL, RGB(255, 255, 255));
}

/* ---- paint requests --------------------------------------------------- */

static void q30_update(const char *name, HWND window)
{
    RECT rect;
    BOOL answer;

    q30_set_rect(&rect, 77, 77, 77, 77);
    answer = GetUpdateRect(window, &rect, FALSE);
    probe_start("upd");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_rect("rc", &rect);
    probe_end();
}

static void q30_redraw(const char *name, HWND window, const RECT *area, UINT flags)
{
    BOOL answer = RedrawWindow(window, area, NULL, flags);

    probe_start("rdw");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_end();
}

/* What m, a and b have to paint now. */
static void q30_updates_m(void)
{
    q30_update("m", q30_m);
    q30_update("a", q30_a);
    q30_update("b", q30_b);
}

static void q30_updates_p(void)
{
    q30_update("p", q30_p);
    q30_update("q", q30_q);
}

static void q30_validate(const char *name, HWND window, const RECT *area)
{
    BOOL answer = ValidateRect(window, area);

    probe_start("validate");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_end();
}

static void q30_setredraw(const char *name, BOOL on)
{
    LRESULT answer = SendMessageA(q30_a, WM_SETREDRAW, (WPARAM) on, 0);
    LONG style = GetWindowLongA(q30_a, GWL_STYLE);
    BOOL visible = IsWindowVisible(q30_a);

    probe_start("redraw");
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("style", (DWORD) ((style & WS_VISIBLE) != 0));
    probe_u32("visible", (DWORD) visible);
    probe_end();
}

/* ---- caret -------------------------------------------------------------- */

static void q30_caret_line(const char *name, BOOL answer, HWND window, long x, long y)
{
    char text[8];
    DWORD error = GetLastError();

    q30_has_unknown = 0;
    q30_read(window, x - 1, y, 5, text);
    probe_start("caret");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("err", error);
    probe_str("px", text);
    if (q30_has_unknown) {
        probe_hex("q", (DWORD) q30_unknown);
    }
    probe_end();
}

static void q30_caret_pos(const char *name)
{
    POINT point;
    BOOL answer;

    point.x = 77;
    point.y = 77;
    SetLastError(0);
    answer = GetCaretPos(&point);
    probe_start("caretpos");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_point("pt", point.x, point.y);
    probe_u32("err", GetLastError());
    probe_end();
}

static void q30_caret_none(void)
{
    BOOL answer;

    SetLastError(0);
    answer = SetCaretBlinkTime(Q30_BLINK_MS);
    probe_start("blink");
    probe_u32("r", (DWORD) answer);
    probe_u32("now", (DWORD) GetCaretBlinkTime());
    probe_end();
    q30_fill(q30_m, 0, 75, 340, 230, RGB(255, 255, 255));
    q30_caret_pos("none");
    SetLastError(0);
    q30_caret_line("show_none", ShowCaret(q30_m), q30_m, 40, 84);
    SetLastError(0);
    q30_caret_line("hide_none", HideCaret(q30_m), q30_m, 40, 84);
    SetLastError(0);
    q30_caret_line("pos_none", SetCaretPos(5, 5), q30_m, 40, 84);
    q30_caret_pos("none_set");
    SetLastError(0);
    q30_caret_line("destroy_none", DestroyCaret(), q30_m, 40, 84);
}

static void q30_caret_make(void)
{
    SetLastError(0);
    q30_caret_line("create", CreateCaret(q30_m, NULL, 2, 12), q30_m, 40, 84);
    q30_caret_pos("created");
    SetLastError(0);
    q30_caret_line("pos", SetCaretPos(40, 84), q30_m, 40, 84);
    q30_caret_line("show", ShowCaret(q30_m), q30_m, 40, 84);
    q30_caret_line("show_more", ShowCaret(q30_m), q30_m, 40, 84);
    q30_caret_line("hide", HideCaret(q30_m), q30_m, 40, 84);
    q30_caret_line("hide_more", HideCaret(q30_m), q30_m, 40, 84);
    q30_caret_line("show_one", ShowCaret(q30_m), q30_m, 40, 84);
    q30_caret_line("show_null", ShowCaret(NULL), q30_m, 40, 84);
    q30_caret_line("hide_null", HideCaret(NULL), q30_m, 40, 84);
    q30_caret_line("show_again", ShowCaret(NULL), q30_m, 40, 84);
    q30_row("caret_top", q30_m, 38, 84, 6);
    q30_row("caret_end", q30_m, 38, 95, 6);
    q30_row("caret_under", q30_m, 38, 96, 6);
    q30_caret_line("show_other", ShowCaret(q30_a), q30_m, 40, 84);
    q30_caret_line("hide_other", HideCaret(q30_a), q30_m, 40, 84);
}

static void q30_caret_move(void)
{
    q30_caret_line("move", SetCaretPos(60, 84), q30_m, 60, 84);
    q30_caret_line("old_place", TRUE, q30_m, 40, 84);
    q30_fill(q30_m, 0, 140, 340, 170, RGB(192, 192, 192));
    q30_caret_line("on_face", SetCaretPos(60, 150), q30_m, 60, 150);
    q30_caret_line("hidden_move", HideCaret(NULL), q30_m, 60, 150);
    q30_caret_line("hidden_moved", SetCaretPos(80, 150), q30_m, 80, 150);
    q30_caret_line("shown_there", ShowCaret(NULL), q30_m, 80, 150);
    q30_caret_pos("moved");
}

static void q30_caret_gray(void)
{
    q30_caret_line("destroy", DestroyCaret(), q30_m, 80, 150);
    q30_caret_pos("destroyed");
    q30_caret_line("create_gray", CreateCaret(q30_m, (HBITMAP) 1, 4, 8), q30_m, 40, 100);
    q30_caret_pos("gray_made");
    SetCaretPos(40, 100);
    q30_caret_line("show_gray", ShowCaret(q30_m), q30_m, 40, 100);
    q30_row("gray_0", q30_m, 38, 100, 8);
    q30_row("gray_1", q30_m, 38, 101, 8);
    q30_row("gray_7", q30_m, 38, 107, 8);
    q30_row("gray_8", q30_m, 38, 108, 8);
    SetCaretPos(40, 150);
    q30_row("gray_face_0", q30_m, 38, 150, 8);
    q30_row("gray_face_1", q30_m, 38, 151, 8);
}

static void q30_caret_zero(void)
{
    DestroyCaret();
    q30_caret_line("create_zero", CreateCaret(q30_m, NULL, 0, 0), q30_m, 40, 80);
    SetCaretPos(40, 80);
    ShowCaret(q30_m);
    q30_row("zero_up", q30_m, 38, 79, 6);
    q30_row("zero_0", q30_m, 38, 80, 6);
    q30_row("zero_1", q30_m, 38, 81, 6);
    q30_row("zero_2", q30_m, 38, 82, 6);
    DestroyCaret();
    q30_caret_line("create_tall", CreateCaret(q30_m, NULL, 1, 0), q30_m, 40, 80);
    SetCaretPos(40, 80);
    ShowCaret(q30_m);
    q30_row("tall_0", q30_m, 38, 80, 6);
    q30_row("tall_1", q30_m, 38, 81, 6);
    DestroyCaret();
    CreateCaret(q30_m, NULL, 2, 12);
    SetCaretPos(40, 84);
    ShowCaret(q30_m);
}

static void q30_caret_owner(void)
{
    HWND k = CreateWindowExA(0, "W95T_Q30N", "", WS_CHILD | WS_VISIBLE, 250, 120, 60, 40, q30_m,
                             (HMENU) Q30_ID_K, q30_instance, NULL);

    q30_caret_line("create_k", CreateCaret(k, NULL, 2, 12), q30_m, 40, 84);
    q30_caret_line("old_gone", TRUE, q30_m, 40, 84);
    SetCaretPos(10, 10);
    q30_caret_line("show_k", ShowCaret(k), q30_m, 260, 130);
    q30_caret_pos("k");
    DestroyWindow(k);
    q30_dead = k;
    q30_caret_pos("k_gone");
    SetLastError(0);
    q30_caret_line("show_gone", ShowCaret(NULL), q30_m, 260, 130);
    SetLastError(0);
    q30_caret_line("hide_gone", HideCaret(NULL), q30_m, 260, 130);
    SetLastError(0);
    q30_caret_line("pos_gone", SetCaretPos(1, 1), q30_m, 260, 130);
    SetLastError(0);
    q30_caret_line("destroy_gone", DestroyCaret(), q30_m, 260, 130);
}

static void q30_caret_bad(void)
{
    SetLastError(0);
    q30_caret_line("create_null", CreateCaret(NULL, NULL, 2, 12), q30_m, 40, 84);
    q30_caret_pos("null_made");
    SetLastError(0);
    q30_caret_line("create_dead", CreateCaret(q30_dead, NULL, 2, 12), q30_m, 40, 84);
    q30_caret_pos("dead_made");
    SetLastError(0);
    q30_caret_line("create_a", CreateCaret(q30_a, NULL, 2, 12), q30_m, 40, 84);
    q30_caret_pos("a_made");
    SetLastError(0);
    q30_caret_line("show_m", ShowCaret(q30_m), q30_m, 40, 84);
    SetLastError(0);
    q30_caret_line("show_a", ShowCaret(q30_a), q30_a, 0, 0);
    q30_caret_pos("a_shown");
    SetLastError(0);
    q30_caret_line("destroy", DestroyCaret(), q30_a, 0, 0);
    SetLastError(0);
    q30_caret_line("destroy_more", DestroyCaret(), q30_a, 0, 0);
    q30_caret_pos("after");
}

/* m's caret, then a paint of m away from it, read inside BeginPaint and after EndPaint. */
static void q30_caret_paint_step(void)
{
    RECT area;

    q30_fill(q30_m, 0, 75, 340, 230, RGB(255, 255, 255));
    CreateCaret(q30_m, NULL, 2, 12);
    SetCaretPos(40, 84);
    ShowCaret(q30_m);
    q30_caret_line("before_paint", TRUE, q30_m, 40, 84);
    q30_set_rect(&area, 250, 90, 270, 110);
    InvalidateRect(q30_m, &area, FALSE);
    q30_caret_paint = 1;
    UpdateWindow(q30_m);
    q30_caret_paint = 0;
    q30_caret_line("after_paint", TRUE, q30_m, 40, 84);
    DestroyCaret();
}

/* ---- scrolling ---------------------------------------------------------- */

static void q30_paint_cells(HDC dc, const RECT *area)
{
    long left = area->left / Q30_CELL;
    long top = area->top / Q30_CELL;
    long x;
    long y;

    for (y = top; y * Q30_CELL < area->bottom; y++) {
        for (x = left; x * Q30_CELL < area->right; x++) {
            RECT cell;

            q30_set_rect(&cell, x * Q30_CELL, y * Q30_CELL, (x + 1) * Q30_CELL,
                         (y + 1) * Q30_CELL);
            IntersectRect(&cell, &cell, area);
            FillRect(dc, &cell, q30_cells[(x + 2 * y) % 4]);
        }
    }
}

/* s painted whole again through a DC of its own, so that no message comes of it. */
static void q30_reset_s(void)
{
    RECT client;
    HDC dc = GetDC(q30_s);

    GetClientRect(q30_s, &client);
    q30_paint_cells(dc, &client);
    ReleaseDC(q30_s, dc);
}

/* s's client sampled every 10 pixels, from 5,5. */
static void q30_grid(const char *name)
{
    char text[Q30_GRID_COLUMNS + 1];
    POINT origin = q30_screen_point(q30_s, 0, 0);
    HDC screen = GetDC(NULL);
    long row;
    long column;

    for (row = 0; row < Q30_GRID_ROWS; row++) {
        q30_has_unknown = 0;
        for (column = 0; column < Q30_GRID_COLUMNS; column++) {
            COLORREF colour =
                GetPixel(screen, origin.x + 5 + column * Q30_GRID_STEP,
                         origin.y + 5 + row * Q30_GRID_STEP);

            text[column] = q30_colour_char(colour);
            if (text[column] == '?' && !q30_has_unknown) {
                q30_unknown = colour;
                q30_has_unknown = 1;
            }
        }
        text[column] = '\0';
        probe_start("grid");
        probe_str("f", name);
        probe_s32("y", 5 + row * Q30_GRID_STEP);
        probe_str("p1", text + Q30_FIELD);
        text[Q30_FIELD] = '\0';
        probe_str("p0", text);
        if (q30_has_unknown) {
            probe_hex("q", (DWORD) q30_unknown);
        }
        probe_end();
    }
    ReleaseDC(NULL, screen);
}

static void q30_child_place(const char *name, HWND child)
{
    RECT rect;

    GetWindowRect(child, &rect);
    MapWindowPoints(NULL, q30_s, (POINT *) &rect, 2);
    probe_start("child");
    probe_str("f", name);
    probe_rect("rc", &rect);
    probe_end();
}

static void q30_scroll(const char *name, long dx, long dy, const RECT *scroll, const RECT *clip,
                       UINT flags)
{
    RECT update;
    RECT pending;
    int answer;
    BOOL owed;

    q30_set_rect(&update, 77, 77, 77, 77);
    answer = ScrollWindowEx(q30_s, (int) dx, (int) dy, scroll, clip, NULL, &update, flags);
    q30_set_rect(&pending, 77, 77, 77, 77);
    owed = GetUpdateRect(q30_s, &pending, FALSE);
    probe_start("scroll");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_rect("upd", &update);
    probe_u32("owed", (DWORD) owed);
    probe_rect("urc", &pending);
    probe_end();
}

static void q30_scroll_old(const char *name, long dx, long dy, const RECT *scroll)
{
    RECT pending;
    BOOL answer;
    BOOL owed;

    answer = ScrollWindow(q30_s, (int) dx, (int) dy, scroll, NULL);
    q30_set_rect(&pending, 77, 77, 77, 77);
    owed = GetUpdateRect(q30_s, &pending, FALSE);
    probe_start("scrollold");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_u32("owed", (DWORD) owed);
    probe_rect("urc", &pending);
    probe_end();
}

/* c back where it started, if a scroll moved it. */
static void q30_c_home(void)
{
    RECT rect;

    GetWindowRect(q30_c, &rect);
    MapWindowPoints(NULL, q30_s, (POINT *) &rect, 2);
    if (rect.left != 200 || rect.top != 70) {
        MoveWindow(q30_c, 200, 70, 40, 30, TRUE);
    }
}

/* ---- the steps ------------------------------------------------------------ */

static void q30_text_step(int which)
{
    q30_dc = GetDC(q30_m);
    if (which == 0) {
        q30_text_calc();
    } else if (which == 1) {
        q30_text_draw();
    } else {
        q30_text_ellipsis();
    }
    ReleaseDC(q30_m, q30_dc);
    q30_dc = NULL;
}

static void q30_tick(void)
{
    RECT area;
    RECT clip;

    q30_disarm();
    q30_step++;
    switch (q30_step) {
        case 1:
            probe_phase("metrics");
            q30_metrics();
            return;
        case 2:
            probe_phase("text_calc");
            q30_text_step(0);
            return;
        case 3:
            probe_phase("text_draw");
            q30_text_step(1);
            return;
        case 4:
            probe_phase("text_ellipsis");
            q30_text_step(2);
            return;
        case 5:
            probe_phase("fig_focus");
            q30_fig_focus();
            return;
        case 6:
            probe_phase("fig_frame");
            q30_fig_frame();
            return;
        case 7:
            probe_phase("fig_invert");
            q30_fig_invert();
            return;
        case 8:
            probe_phase("rdw_inv");
            q30_redraw("inv", q30_m, NULL, RDW_INVALIDATE);
            q30_updates_m();
            return;
        case 9:
            probe_phase("rdw_erase");
            q30_redraw("erase", q30_m, NULL, RDW_INVALIDATE | RDW_ERASE);
            q30_updates_m();
            return;
        case 10:
            probe_phase("rdw_frame");
            q30_redraw("frame", q30_m, NULL, RDW_INVALIDATE | RDW_FRAME);
            q30_updates_m();
            return;
        case 11:
            probe_phase("rdw_internal");
            q30_redraw("internal", q30_m, NULL, RDW_INTERNALPAINT);
            q30_updates_m();
            return;
        case 12:
            probe_phase("rdw_internal_upd");
            q30_redraw("internal", q30_m, NULL, RDW_INTERNALPAINT);
            UpdateWindow(q30_m);
            q30_updates_m();
            return;
        case 13:
            probe_phase("rdw_validate");
            InvalidateRect(q30_m, NULL, TRUE);
            q30_redraw("validate", q30_m, NULL, RDW_VALIDATE);
            q30_updates_m();
            return;
        case 14:
            probe_phase("rdw_noint");
            q30_redraw("internal", q30_m, NULL, RDW_INTERNALPAINT);
            q30_redraw("noint", q30_m, NULL, RDW_VALIDATE | RDW_NOINTERNALPAINT);
            q30_updates_m();
            return;
        case 15:
            probe_phase("rdw_noerase");
            q30_redraw("erase", q30_m, NULL, RDW_INVALIDATE | RDW_ERASE);
            q30_redraw("noerase", q30_m, NULL, RDW_NOERASE);
            q30_updates_m();
            return;
        case 16:
            probe_phase("rdw_noframe");
            q30_redraw("frame", q30_m, NULL, RDW_INVALIDATE | RDW_FRAME);
            q30_redraw("noframe", q30_m, NULL, RDW_VALIDATE | RDW_NOFRAME);
            q30_updates_m();
            return;
        case 17:
            probe_phase("rdw_frame_val");
            q30_redraw("frame", q30_m, NULL, RDW_INVALIDATE | RDW_FRAME);
            q30_redraw("validate", q30_m, NULL, RDW_VALIDATE);
            q30_updates_m();
            return;
        case 18:
            probe_phase("rdw_framenow");
            q30_redraw("framenow", q30_m, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_ERASENOW);
            q30_updates_m();
            return;
        case 19:
            probe_phase("rdw_erasenow");
            q30_redraw("erasenow", q30_m, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ERASENOW);
            q30_updates_m();
            return;
        case 20:
            probe_phase("rdw_updatenow");
            q30_redraw("updatenow", q30_m, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
            q30_updates_m();
            return;
        case 21:
            probe_phase("rdw_allchildren");
            q30_redraw("all", q30_m, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
            q30_updates_m();
            return;
        case 22:
            probe_phase("rdw_nochildren");
            q30_redraw("none", q30_m, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_NOCHILDREN);
            q30_updates_m();
            return;
        case 23:
            probe_phase("rdw_clip");
            q30_redraw("clip", q30_p, NULL, RDW_INVALIDATE | RDW_ERASE);
            q30_updates_p();
            return;
        case 24:
            probe_phase("rdw_clip_all");
            q30_redraw("clip_all", q30_p, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
            q30_updates_p();
            return;
        case 25:
            probe_phase("rdw_rect");
            q30_set_rect(&area, 50, 20, 150, 40);
            q30_redraw("rect", q30_m, &area, RDW_INVALIDATE | RDW_ERASE);
            q30_updates_m();
            return;
        case 26:
            probe_phase("validate");
            InvalidateRect(q30_m, NULL, TRUE);
            q30_set_rect(&area, 0, 0, 50, 300);
            q30_validate("strip", q30_m, &area);
            q30_updates_m();
            q30_set_rect(&area, 100, 100, 150, 150);
            q30_validate("hole", q30_m, &area);
            q30_updates_m();
            q30_set_rect(&area, 0, 0, 400, 50);
            q30_validate("top", q30_m, &area);
            q30_updates_m();
            return;
        case 27:
            probe_phase("validate_all");
            InvalidateRect(q30_m, NULL, TRUE);
            q30_validate("all", q30_m, NULL);
            q30_updates_m();
            return;
        case 28:
            probe_phase("setredraw_off");
            q30_setredraw("off", FALSE);
            InvalidateRect(q30_m, NULL, TRUE);
            q30_updates_m();
            return;
        case 29:
            probe_phase("setredraw_on");
            q30_row("a_off", q30_m, 20, 30, 8);
            q30_setredraw("on", TRUE);
            q30_updates_m();
            q30_row("a_on", q30_m, 20, 30, 8);
            q30_redraw("cdplayer", q30_a, NULL, RDW_INVALIDATE);
            UpdateWindow(q30_a);
            q30_row("a_redrawn", q30_m, 20, 30, 8);
            return;
        case 30:
            probe_phase("rdw_desktop");
            q30_redraw("desktop", NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
            q30_updates_m();
            q30_updates_p();
            return;
        case 31:
            probe_phase("caret_none");
            q30_caret_none();
            return;
        case 32:
            probe_phase("caret_make");
            q30_caret_make();
            return;
        case 33:
            probe_phase("caret_move");
            q30_caret_move();
            return;
        case 34:
            probe_phase("caret_gray");
            q30_caret_gray();
            return;
        case 35:
            probe_phase("caret_zero");
            q30_caret_zero();
            return;
        case 36:
            probe_phase("caret_paint");
            DestroyCaret();
            q30_caret_paint_step();
            return;
        case 37:
            probe_phase("caret_owner");
            q30_caret_owner();
            return;
        case 38:
            probe_phase("caret_bad");
            q30_caret_bad();
            SetCaretBlinkTime(q30_blink_before);
            return;
        case 39:
            probe_phase("scr_up");
            q30_reset_s();
            q30_scroll("up", 0, -10, NULL, NULL, 0);
            q30_grid("up");
            return;
        case 40:
            probe_phase("scr_down");
            q30_reset_s();
            q30_scroll("down", 0, 10, NULL, NULL, SW_INVALIDATE | SW_ERASE);
            q30_grid("down");
            return;
        case 41:
            probe_phase("scr_left");
            q30_reset_s();
            q30_scroll("left", -15, 0, NULL, NULL, SW_INVALIDATE);
            q30_grid("left");
            return;
        case 42:
            probe_phase("scr_rect");
            q30_reset_s();
            q30_set_rect(&area, 20, 20, 120, 80);
            q30_scroll("rect", 10, 5, &area, NULL, SW_INVALIDATE);
            q30_grid("rect");
            return;
        case 43:
            probe_phase("scr_clip");
            q30_reset_s();
            q30_set_rect(&clip, 0, 0, 100, 124);
            q30_scroll("clip", 0, 10, NULL, &clip, SW_INVALIDATE);
            q30_grid("clip");
            return;
        case 44:
            probe_phase("scr_both");
            q30_reset_s();
            q30_set_rect(&area, 10, 10, 110, 110);
            q30_set_rect(&clip, 30, 30, 90, 90);
            q30_scroll("both", 10, 10, &area, &clip, SW_INVALIDATE);
            q30_grid("both");
            return;
        case 45:
            probe_phase("scr_children");
            q30_reset_s();
            q30_scroll("children", 0, -20, NULL, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE);
            q30_child_place("c", q30_c);
            q30_grid("children");
            return;
        case 46:
            probe_phase("scr_children_out");
            q30_c_home();
            q30_reset_s();
            q30_set_rect(&area, 0, 0, 100, 124);
            q30_scroll("children_out", 0, 10, &area, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE);
            q30_child_place("c", q30_c);
            return;
        case 47:
            probe_phase("scr_pending");
            q30_c_home();
            q30_reset_s();
            q30_set_rect(&area, 0, 0, 50, 20);
            InvalidateRect(q30_s, &area, FALSE);
            q30_scroll("pending", 0, 30, NULL, NULL, SW_INVALIDATE);
            return;
        case 48:
            probe_phase("scr_cover");
            q30_next_name = "w";
            CreateWindowExA(0, "W95T_Q30C", "Q30W", WS_POPUP | WS_BORDER | WS_VISIBLE, 60, 360, 80,
                            50, q30_s, NULL, q30_instance, NULL);
            q30_next_name = NULL;
            return;
        case 49:
            probe_phase("scr_covered");
            q30_reset_s();
            q30_scroll("covered", 0, 20, NULL, NULL, SW_INVALIDATE);
            q30_grid("covered");
            return;
        case 50:
            probe_phase("scr_uncover");
            DestroyWindow(q30_w);
            q30_update("s", q30_s);
            return;
        case 51:
            probe_phase("scr_caret");
            q30_reset_s();
            CreateCaret(q30_s, NULL, 2, 10);
            SetCaretPos(50, 50);
            ShowCaret(q30_s);
            q30_scroll("caret", 0, 10, NULL, NULL, SW_INVALIDATE);
            q30_caret_pos("scrolled");
            q30_row("caret_old", q30_s, 49, 50, 4);
            q30_row("caret_new", q30_s, 49, 60, 4);
            DestroyCaret();
            return;
        case 52:
            probe_phase("scr_old");
            q30_reset_s();
            q30_scroll_old("old", 0, -10, NULL);
            q30_child_place("c", q30_c);
            q30_grid("old");
            return;
        case 53:
            probe_phase("scr_old_rect");
            q30_c_home();
            q30_reset_s();
            q30_set_rect(&area, 0, 0, 292, 124);
            q30_scroll_old("old_rect", 0, 10, &area);
            q30_child_place("c", q30_c);
            return;
        case 54:
            probe_phase("scr_complex");
            q30_c_home();
            q30_reset_s();
            q30_scroll("complex", 10, 10, NULL, NULL, SW_INVALIDATE);
            q30_scroll("none", 0, 0, NULL, NULL, SW_INVALIDATE);
            q30_grid("complex");
            return;
        default:
            probe_phase("end");
            q30_park_pointer();
            DestroyWindow(q30_s);
            DestroyWindow(q30_p);
            DestroyWindow(q30_m);
            return;
    }
}

static void q30_name_new(HWND window)
{
    if (q30_next_name == NULL) {
        return;
    }
    probe_name_window(window, q30_next_name);
    switch (q30_next_name[0]) {
        case 'm':
            q30_m = window;
            break;
        case 'a':
            q30_a = window;
            break;
        case 'b':
            q30_b = window;
            break;
        case 'p':
            q30_p = window;
            break;
        case 'q':
            q30_q = window;
            break;
        case 's':
            q30_s = window;
            break;
        case 'c':
            q30_c = window;
            break;
        case 'w':
            q30_w = window;
            break;
        default:
            break;
    }
    q30_next_name = NULL;
}

/* A paint's area and whether it was erased; m's also reads its caret inside the paint. */
static void q30_paint(HWND window)
{
    PAINTSTRUCT paint;

    BeginPaint(window, &paint);
    if (q30_caret_paint && window == q30_m) {
        q30_caret_line("in_paint", TRUE, q30_m, 40, 84);
    }
    if (window == q30_s) {
        q30_paint_cells(paint.hdc, &paint.rcPaint);
    } else if (window != q30_m && window != q30_p) {
        FillRect(paint.hdc, &paint.rcPaint, GetSysColorBrush(COLOR_BTNFACE));
    }
    probe_start("paint");
    probe_window("w", window);
    probe_rect("rc", &paint.rcPaint);
    probe_u32("erase", (DWORD) paint.fErase);
    probe_end();
    EndPaint(window, &paint);
}

/* Every window's procedure: traced, the paint answered, the rest left to DefWindowProcA. */
static LRESULT CALLBACK q30_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE) {
        q30_name_new(window);
    }
    if (message == Q30_WM_SYSTIMER) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    probe_trace(q30_dispatching ? 'D' : 'S', window, message, wparam, lparam);
    switch (message) {
        case WM_TIMER:
            if (window == q30_m && wparam == Q30_TIMER) {
                q30_in_tick = 1;
                q30_tick();
                q30_in_tick = 0;
                if (IsWindow(window)) {
                    q30_arm();
                }
            }
            result = 0;
            break;
        case WM_PAINT:
            q30_paint(window);
            result = 0;
            break;
        case WM_DESTROY:
            if (window == q30_m) {
                PostQuitMessage(0);
            }
            result = 0;
            break;
        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    probe_result(message, result);
    return result;
}

/* The caret's own window: nothing of it is traced. */
static LRESULT CALLBACK q30_quiet_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static int q30_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q30_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = q30_instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q30";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "W95T_Q30C";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "W95T_Q30S";
    if (!RegisterClassA(&window_class)) {
        return 0;
    }
    window_class.lpfnWndProc = q30_quiet_proc;
    window_class.lpszClassName = "W95T_Q30N";
    return RegisterClassA(&window_class) != 0;
}

static HWND q30_create(const char *name, const char *window_class, const char *title,
                       DWORD style, long x, long y, long width, long height, HWND parent, UINT id)
{
    HWND made;

    q30_next_name = name;
    made = CreateWindowExA(0, window_class, title, style, x, y, width, height, parent,
                           (HMENU) id, q30_instance, NULL);
    q30_next_name = NULL;
    return made;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    int registered;
    DWORD index;

    q30_instance = GetModuleHandleA(NULL);
    probe_begin("Q30DRAW");
    probe_trace_mouse(1);
    registered = q30_register();
    for (index = 0; index < 4; index++) {
        q30_cells[index] = CreateSolidBrush(q30_cell_colours[index]);
    }
    q30_park_pointer();

    probe_phase("create");
    q30_create("m", "W95T_Q30", "Q30M", WS_OVERLAPPEDWINDOW, 40, 40, 360, 260, NULL, 0);
    probe_check(registered && q30_m != NULL, "created");
    if (!registered || q30_m == NULL) {
        probe_finish();
    }
    q30_create("a", "W95T_Q30C", "", WS_CHILD | WS_VISIBLE, 10, 10, 100, 60, q30_m, Q30_ID_A);
    q30_create("b", "W95T_Q30C", "", WS_CHILD | WS_VISIBLE, 130, 10, 100, 60, q30_m, Q30_ID_B);
    q30_create("p", "W95T_Q30", "Q30P", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 411, 41, 200, 150,
               NULL, 0);
    q30_create("q", "W95T_Q30C", "", WS_CHILD | WS_VISIBLE, 100, 80, 60, 30, q30_p, Q30_ID_Q);
    q30_create("s", "W95T_Q30S", "Q30S", WS_OVERLAPPEDWINDOW, 40, 320, 300, 150, NULL, 0);
    q30_create("c", "W95T_Q30C", "", WS_CHILD | WS_VISIBLE, 200, 70, 40, 30, q30_s, Q30_ID_C);
    probe_check(q30_a != NULL && q30_b != NULL && q30_p != NULL && q30_q != NULL &&
                    q30_s != NULL && q30_c != NULL,
                "windows");
    probe_phase("show");
    ShowWindow(q30_s, SW_SHOW);
    UpdateWindow(q30_s);
    ShowWindow(q30_p, SW_SHOW);
    UpdateWindow(q30_p);
    ShowWindow(q30_m, SW_SHOW);
    UpdateWindow(q30_m);
    probe_phase("settle");
    q30_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        if (message.message == Q30_WM_SYSTIMER) {
            DispatchMessageA(&message);
            continue;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q30_dispatching = 1;
        DispatchMessageA(&message);
        q30_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    for (index = 0; index < 4; index++) {
        DeleteObject(q30_cells[index]);
    }
    probe_check(!IsWindow(q30_m), "closed");
    probe_finish();
}
