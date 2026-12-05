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
 * Where a brush's pattern is laid from once it has been realized somewhere
 * else, which Q51CCD left half answered: COMCTL32's grid lines, PatBlt of the
 * brush DefWindowProcA answers for WM_CTLCOLORSCROLLBAR, were laid from the
 * screen's corner in a list view whose client starts at an odd x + y. This
 * system realizes that brush once, at the screen's corner; Windows 95 seems to
 * realize it again whenever a scroll bar's track is drawn, at the bar's own
 * origin. Does a program's later PatBlt follow that bar? And a program's own
 * pattern brush realized in a memory DC, then laid in a window DC without
 * UnrealizeObject: from where the memory DC put it (as here), or afresh?
 *
 * Windows, all above every other: e at 100,100 and o at 101,140 (32x16, x + y
 * even and odd); after the first lays, s at 151,180 with a horizontal scroll
 * bar (100x40), and after the second p at 201,230 holding a SCROLLBAR control
 * as its whole client (100x16), as drawing a bar is what may realize the brush.
 *   ht    the brush DefWindowProcA answers: its LOGBRUSH, and whether it is a
 *         stock brush or GetSysColorBrush's;
 *   pat   16x8 pixels the brush lays from a DC's 0,0 with black text on white
 *         (rows of hex, the leftmost pixel in the top bit, 1 for black), in e,
 *         o and a memory DC: before any scroll bar is drawn, after s's bar is
 *         drawn, after p's control is drawn; and the track of each bar as it is
 *         on the screen (1 for the 3-D highlight colour);
 *   dot   where a pattern brush whose only black pixel is at 0,0 puts it in
 *         the 8x8 block at a DC's 0,0, after being realized in another DC;
 *   cross the same for a hatched cross: its all-black row and column.
 * Needs no input; the pointer is parked in the corner.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "W95X.H"

#define QB_ID "Q100BRSH"
#define QB_CLASS "W95T_Q100B"

#define QB_EVEN_X 100
#define QB_EVEN_Y 100
#define QB_ODD_X 101
#define QB_ODD_Y 140
#define QB_BAR_X 151
#define QB_BAR_Y 180
#define QB_CTL_X 201
#define QB_CTL_Y 230

static HINSTANCE qb_instance;
static HDC qb_screen;
static HDC qb_mem;
static HBITMAP qb_mem_default;
static HBITMAP qb_block;
static HWND qb_even;
static HWND qb_odd;
static HWND qb_bar;
static HWND qb_holder;
static HWND qb_control;
static HBRUSH qb_halftone;

static void qb_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void qb_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static LRESULT CALLBACK qb_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND qb_window(long x, long y, long width, long height, DWORD style)
{
    HWND window = CreateWindowExA(WS_EX_TOPMOST, QB_CLASS, "", WS_POPUP | WS_VISIBLE | style, x,
                                  y, width, height, NULL, NULL, qb_instance, NULL);

    UpdateWindow(window);
    return window;
}


/* A window case's precondition: the window up, where it was put, and in front at its middle
 * (top 1, or 2 when a child of it is). */
static void qb_window_line(const char *name, HWND window)
{
    RECT rect;
    POINT middle;
    POINT origin;
    HWND front;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    GetWindowRect(window, &rect);
    origin.x = origin.y = 0;
    ClientToScreen(window, &origin);
    middle.x = (rect.left + rect.right) / 2;
    middle.y = (rect.top + rect.bottom) / 2;
    front = WindowFromPoint(middle);
    probe_start("win");
    probe_str("f", name);
    probe_u32("vis", IsWindowVisible(window) != 0);
    probe_rect("r", &rect);
    probe_point("cl", origin.x, origin.y);
    probe_u32("top", front == window ? 1 : (front != NULL && IsChild(window, front) ? 2 : 0));
    probe_end();
}

/* Rows of hex for 16x8 pixels at @p x, @p y of @p dc: 1 where the pixel is @p one. */
static void qb_rows(const char *name, HDC dc, long x, long y, COLORREF one)
{
    static const char *const keys[8] = {"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7"};
    static const char digits[] = "0123456789ABCDEF";
    char text[8][5];
    long row;

    for (row = 0; row < 8; row++) {
        long digit;

        for (digit = 0; digit < 4; digit++) {
            DWORD nibble = 0;
            long bit;

            for (bit = 0; bit < 4; bit++) {
                if (GetPixel(dc, (int) (x + digit * 4 + bit), (int) (y + row)) == one) {
                    nibble |= 8UL >> bit;
                }
            }
            text[row][digit] = digits[nibble];
        }
        text[row][4] = '\0';
    }
    probe_start("pat");
    probe_str("f", name);
    for (row = 0; row < 8; row++) {
        probe_str(keys[row], text[row]);
    }
    probe_end();
}

/* The halftone laid with PatBlt from @p dc's 0,0, black on white. */
static void qb_lay_halftone(const char *name, HDC dc)
{
    HGDIOBJ old;

    SetTextColor(dc, RGB(0, 0, 0));
    SetBkColor(dc, RGB(255, 255, 255));
    old = SelectObject(dc, qb_halftone);
    PatBlt(dc, 0, 0, 16, 8, PATCOPY);
    SelectObject(dc, old);
    qb_rows(name, dc, 0, 0, RGB(0, 0, 0));
}

/* Lays the halftone in e, o and a memory DC, each name @p stage with a letter after. */
static void qb_halftone_stage(const char *stage)
{
    char name[8];
    HDC dc;
    int index;

    for (index = 0; index < 7 && stage[index] != '\0'; index++) {
        name[index] = stage[index];
    }
    name[index + 1] = '\0';
    dc = GetDC(qb_even);
    name[index] = 'e';
    qb_lay_halftone(name, dc);
    ReleaseDC(qb_even, dc);
    dc = GetDC(qb_odd);
    name[index] = 'o';
    qb_lay_halftone(name, dc);
    ReleaseDC(qb_odd, dc);
    SelectObject(qb_mem, qb_block);
    name[index] = 'm';
    qb_lay_halftone(name, qb_mem);
    SelectObject(qb_mem, qb_mem_default);
}

/* A scroll bar's track as the screen shows it, 1 for the 3-D highlight. */
static void qb_track(const char *name, long x, long y)
{
    qb_rows(name, qb_screen, x, y, GetSysColor(COLOR_BTNHIGHLIGHT));
}

/* Where the black pixel of the first 8x8 block at @p dc's 0,0 is. */
static void qb_dot(const char *name, HDC dc)
{
    long found_x = -1;
    long found_y = -1;
    long x;
    long y;

    for (y = 0; y < 8 && found_x < 0; y++) {
        for (x = 0; x < 8; x++) {
            if (GetPixel(dc, (int) x, (int) y) == RGB(0, 0, 0)) {
                found_x = x;
                found_y = y;
                break;
            }
        }
    }
    probe_start("dot");
    probe_str("f", name);
    probe_point("at", found_x, found_y);
    probe_end();
}

/* Where a hatched cross lies in the 8x8 block at @p dc's 0,0: its all-black row and column. */
static void qb_cross(const char *name, HDC dc)
{
    long row = -1;
    long column = -1;
    long x;
    long y;

    for (y = 0; y < 8 && row < 0; y++) {
        long black = 0;

        for (x = 0; x < 8; x++) {
            black += GetPixel(dc, (int) x, (int) y) == RGB(0, 0, 0);
        }
        if (black == 8) {
            row = y;
        }
    }
    for (x = 0; x < 8 && column < 0; x++) {
        long black = 0;

        for (y = 0; y < 8; y++) {
            black += GetPixel(dc, (int) x, (int) y) == RGB(0, 0, 0);
        }
        if (black == 8) {
            column = x;
        }
    }
    probe_start("cross");
    probe_str("f", name);
    probe_s32("row", row);
    probe_s32("col", column);
    probe_end();
}

/* @p brush laid over 16x16 at @p dc's 0,0 (white first), black text on white, then its dot
 * found, or (@p cross) its cross. */
static void qb_lay(const char *name, HDC dc, HBRUSH brush, int cross)
{
    RECT rect;
    HGDIOBJ old;

    rect.left = rect.top = 0;
    rect.right = rect.bottom = 16;
    FillRect(dc, &rect, (HBRUSH) GetStockObject(WHITE_BRUSH));
    SetTextColor(dc, RGB(0, 0, 0));
    SetBkColor(dc, RGB(255, 255, 255));
    old = SelectObject(dc, brush);
    PatBlt(dc, 0, 0, 16, 16, PATCOPY);
    SelectObject(dc, old);
    if (cross) {
        qb_cross(name, dc);
    } else {
        qb_dot(name, dc);
    }
}

static void qb_lay_window(const char *name, HWND window, HBRUSH brush, int cross)
{
    HDC dc = GetDC(window);

    qb_lay(name, dc, brush, cross);
    ReleaseDC(window, dc);
}

static void qb_lay_memory(const char *name, HBRUSH brush, long org_x, long org_y, int cross)
{
    POINT old;

    SelectObject(qb_mem, qb_block);
    SetBrushOrgEx(qb_mem, (int) org_x, (int) org_y, &old);
    qb_lay(name, qb_mem, brush, cross);
    SetBrushOrgEx(qb_mem, 0, 0, &old);
    SelectObject(qb_mem, qb_mem_default);
}

static void qb_halftone_phase(void)
{
    LOGBRUSH brush;
    HDC dc = GetDC(qb_odd);
    int got;

    qb_phase("halftone");
    qb_halftone = (HBRUSH) DefWindowProcA(qb_odd, WM_CTLCOLORSCROLLBAR, (WPARAM) dc,
                                          (LPARAM) qb_odd);
    probe_start("htdc");
    probe_hex("text", GetTextColor(dc));
    probe_hex("bk", GetBkColor(dc));
    probe_end();
    ReleaseDC(qb_odd, dc);
    probe_zero(&brush, sizeof(brush));
    got = qb_halftone != NULL ? GetObjectA(qb_halftone, sizeof(brush), &brush) : 0;
    probe_start("ht");
    probe_set("h", qb_halftone);
    probe_s32("got", got);
    probe_u32("bs", brush.lbStyle);
    probe_hex("bc", brush.lbColor);
    probe_u32("gray", qb_halftone == (HBRUSH) GetStockObject(GRAY_BRUSH));
    probe_u32("sys", qb_halftone == GetSysColorBrush(COLOR_SCROLLBAR));
    probe_u32("face", qb_halftone == GetSysColorBrush(COLOR_BTNFACE));
    probe_end();
    if (qb_halftone == NULL) {
        return;
    }
    qb_halftone_stage("ht0");

    /* The bars are made only now: drawing one is what may realize the brush again. */
    qb_bar = qb_window(QB_BAR_X, QB_BAR_Y, 100, 40, WS_HSCROLL);
    qb_pump();
    qb_window_line("s", qb_bar);
    SetScrollRange(qb_bar, SB_HORZ, 0, 100, FALSE);
    SetScrollPos(qb_bar, SB_HORZ, 10, FALSE);
    RedrawWindow(qb_bar, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    qb_pump();
    qb_track("track_s", QB_BAR_X + 60, QB_BAR_Y + 40 - GetSystemMetrics(SM_CYHSCROLL) + 4);
    qb_halftone_stage("ht1");

    qb_holder = qb_window(QB_CTL_X, QB_CTL_Y, 100, 16, 0);
    qb_control = CreateWindowExA(0, "SCROLLBAR", "", WS_CHILD | WS_VISIBLE | SBS_HORZ, 0, 0, 100,
                                 16, qb_holder, (HMENU) 1, qb_instance, NULL);
    qb_pump();
    qb_window_line("p", qb_holder);
    SetScrollRange(qb_control, SB_CTL, 0, 100, FALSE);
    SetScrollPos(qb_control, SB_CTL, 10, FALSE);
    InvalidateRect(qb_control, NULL, TRUE);
    UpdateWindow(qb_control);
    qb_pump();
    qb_track("track_c", QB_CTL_X + 60, QB_CTL_Y + 4);
    qb_halftone_stage("ht2");
}

/* A brush whose only black pixel (with black text) is its 0,0. */
static HBRUSH qb_dot_brush(HBITMAP *pattern)
{
    static const WORD rows[8] = {0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    *pattern = CreateBitmap(8, 8, 1, 1, rows);
    return CreatePatternBrush(*pattern);
}

static void qb_pattern_phase(void)
{
    HBITMAP pattern;
    HBRUSH brush;
    HDC dc;
    POINT old;

    qb_phase("pattern");
    probe_start("client");
    probe_point("e", QB_EVEN_X, QB_EVEN_Y);
    probe_point("o", QB_ODD_X, QB_ODD_Y);
    probe_end();

    brush = qb_dot_brush(&pattern);
    qb_lay_memory("pb_mem", brush, 3, 5, 0);
    qb_lay_window("pb_memo", qb_odd, brush, 0);
    qb_lay_window("pb_meme", qb_even, brush, 0);
    DeleteObject(brush);
    DeleteObject(pattern);

    brush = qb_dot_brush(&pattern);
    qb_lay_window("pb_win", qb_odd, brush, 0);
    qb_lay_memory("pb_winm", brush, 0, 0, 0);
    qb_lay_window("pb_wine", qb_even, brush, 0);
    DeleteObject(brush);
    DeleteObject(pattern);

    brush = qb_dot_brush(&pattern);
    qb_lay_memory("pb_unr", brush, 3, 5, 0);
    probe_start("unr");
    probe_s32("r", UnrealizeObject(brush));
    probe_end();
    qb_lay_window("pb_unro", qb_odd, brush, 0);
    DeleteObject(brush);
    DeleteObject(pattern);

    brush = qb_dot_brush(&pattern);
    dc = GetDC(qb_odd);
    SetBrushOrgEx(dc, 2, 3, &old);
    qb_lay("pb_org", dc, brush, 0);
    ReleaseDC(qb_odd, dc);
    qb_lay_window("pb_orgo", qb_odd, brush, 0);
    DeleteObject(brush);
    DeleteObject(pattern);

    brush = CreateHatchBrush(HS_CROSS, RGB(0, 0, 0));
    qb_lay_memory("hb_mem", brush, 3, 5, 1);
    qb_lay_window("hb_memo", qb_odd, brush, 1);
    DeleteObject(brush);
}

void w95t_entry(void)
{
    WNDCLASSA wc;

    probe_no_fault_box();
    probe_begin(QB_ID);
    probe_in_init(QB_ID);
    qb_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qb_window_proc;
    wc.hInstance = qb_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = QB_CLASS;
    RegisterClassA(&wc);
    qb_even = qb_window(QB_EVEN_X, QB_EVEN_Y, 32, 16, 0);
    qb_odd = qb_window(QB_ODD_X, QB_ODD_Y, 32, 16, 0);
    qb_pump();
    qb_window_line("e", qb_even);
    qb_window_line("o", qb_odd);
    qb_screen = GetDC(NULL);
    qb_mem = CreateCompatibleDC(qb_screen);
    qb_mem_default = (HBITMAP) GetCurrentObject(qb_mem, OBJ_BITMAP);
    qb_block = CreateCompatibleBitmap(qb_screen, 16, 16);

    qb_halftone_phase();
    qb_pattern_phase();

    DeleteObject(qb_block);
    DeleteDC(qb_mem);
    ReleaseDC(NULL, qb_screen);
    if (qb_holder != NULL) {
        DestroyWindow(qb_holder);
    }
    if (qb_bar != NULL) {
        DestroyWindow(qb_bar);
    }
    DestroyWindow(qb_odd);
    DestroyWindow(qb_even);
    qb_pump();
    probe_env("end");
    probe_finish();
}
