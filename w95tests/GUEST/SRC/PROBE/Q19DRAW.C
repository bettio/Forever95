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
 * What the Calculator draws with and the window calls around it, read back
 * the way Q14GDI and Q15NCWIN read theirs:
 *   - edges: DrawEdge with every edge kind and the flags the Calculator and
 *     its neighbours use, each drawn on the desktop colour and read back with
 *     GetPixel one pixel wider on every side, plus the rectangle BF_ADJUST
 *     leaves;
 *   - frames: DrawFrameControl(DFC_BUTTON) in each push, check and radio
 *     state, and what it answers for other types;
 *   - fill: FillRect with each kind of brush, the edges it leaves alone and
 *     what it answers;
 *   - misc: CharUpperA in both forms, SetCursor and ShowCursor's answers,
 *     MessageBeep, WinHelpA(HELP_QUIT) and deleting a stock pen;
 *   - static: a STATIC whose parent answers WM_CTLCOLORSTATIC with a system
 *     colour brush, and whether SetWindowTextA on it leaves anything to
 *     paint;
 *   - swp_*: SetWindowPos with the Calculator's call and its neighbours;
 *   - enable_*: EnableWindow's answers and messages, and where a click on a
 *     disabled child and on a disabled top-level window goes.
 * Pixels are one character each:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 */

#include "PROBE.H"

#define Q19_SCREEN_W 640
#define Q19_SCREEN_H 480
#define Q19_TICK_MS 600
#define Q19_TIMER 1

/* Newer than the VC++ 2.0 headers; USER32.LIB has the functions. */
#define Q19_BDR_RAISEDOUTER 0x0001
#define Q19_BDR_SUNKENOUTER 0x0002
#define Q19_BDR_RAISEDINNER 0x0004
#define Q19_BDR_SUNKENINNER 0x0008
#define Q19_EDGE_RAISED 0x0005
#define Q19_EDGE_SUNKEN 0x000A
#define Q19_EDGE_ETCHED 0x0006
#define Q19_EDGE_BUMP 0x0009
#define Q19_BF_LEFT 0x0001
#define Q19_BF_TOP 0x0002
#define Q19_BF_RIGHT 0x0004
#define Q19_BF_BOTTOM 0x0008
#define Q19_BF_RECT 0x000F
#define Q19_BF_MIDDLE 0x0800
#define Q19_BF_SOFT 0x1000
#define Q19_BF_ADJUST 0x2000
#define Q19_BF_FLAT 0x4000
#define Q19_BF_MONO 0x8000
#define Q19_DFC_CAPTION 1
#define Q19_DFC_BUTTON 4
#define Q19_DFCS_BUTTONCHECK 0x0000
#define Q19_DFCS_BUTTONRADIO 0x0004
#define Q19_DFCS_BUTTONPUSH 0x0010
#define Q19_DFCS_INACTIVE 0x0100
#define Q19_DFCS_PUSHED 0x0200
#define Q19_DFCS_CHECKED 0x0400
#define Q19_DFCS_ADJUSTRECT 0x2000
#define Q19_DFCS_FLAT 0x4000
#define Q19_HELP_QUIT 0x0002

__declspec(dllimport) BOOL WINAPI DrawEdge(HDC dc, RECT *rect, UINT edge, UINT flags);
__declspec(dllimport) BOOL WINAPI DrawFrameControl(HDC dc, RECT *rect, UINT type, UINT state);
__declspec(dllimport) HBRUSH WINAPI GetSysColorBrush(int index);

static HWND q19_a;
static HWND q19_b;
static HWND q19_d;
static HWND q19_e;
static int q19_depth;
static int q19_dispatching;
static int q19_step;
static const char *q19_pending_name;
static HWND *q19_pending_slot;

static DWORD q19_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q19_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q19_absolute(x, Q19_SCREEN_W),
                q19_absolute(y, Q19_SCREEN_H), 0, 0);
}

static void q19_click(long x, long y)
{
    q19_move(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

typedef struct Q19Colour
{
    COLORREF colour;
    char code;
} Q19Colour;

static const Q19Colour q19_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q19_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q19_colours) / sizeof(q19_colours[0]); index++) {
        if (q19_colours[index].colour == colour) {
            return q19_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value, and 72 fit on a line. */
#define Q19_FIELD 24
#define Q19_ROW 72

/*
 * Rows top..bottom-1 of columns left..left+count-1 of @p dc, one line per
 * row (count is at most Q19_ROW), tagged with the figure's name.
 */
static void q19_pixels(HDC dc, const char *name, long left, long count, long top, long bottom)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char row[Q19_ROW + 1];
    char field[Q19_FIELD + 1];
    long y;
    long x;
    long start;
    long index;

    for (y = top; y < bottom; y++) {
        COLORREF unknown = 0;
        int has_unknown = 0;

        for (x = 0; x < count; x++) {
            COLORREF colour = GetPixel(dc, left + x, y);

            row[x] = q19_colour_char(colour);
            if (row[x] == '?' && !has_unknown) {
                unknown = colour;
                has_unknown = 1;
            }
        }
        probe_start("px");
        probe_str("f", name);
        probe_s32("y", y - top);
        for (start = 0; start < count; start += Q19_FIELD) {
            for (index = 0; index < Q19_FIELD && start + index < count; index++) {
                field[index] = row[start + index];
            }
            field[index] = '\0';
            probe_str(keys[start / Q19_FIELD], field);
        }
        probe_end();
        if (has_unknown) {
            probe_start("pxq");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_hex("c", (DWORD) unknown);
            probe_end();
        }
    }
}

/* Every figure is drawn in its own cell of a's client area. */
#define Q19_CELL_W 24
#define Q19_CELL_H 18
#define Q19_CELLS_PER_ROW 14

static int q19_cell;

static void q19_next_cell(RECT *rect, long width, long height)
{
    long column = q19_cell % Q19_CELLS_PER_ROW;
    long line = q19_cell / Q19_CELLS_PER_ROW;

    q19_cell++;
    rect->left = 4 + column * Q19_CELL_W;
    rect->top = 4 + line * Q19_CELL_H;
    rect->right = rect->left + width;
    rect->bottom = rect->top + height;
}

static void q19_edge(HDC dc, const char *name, UINT edge, UINT flags)
{
    RECT rect;
    RECT drawn;
    BOOL result;

    q19_next_cell(&rect, 10, 8);
    drawn = rect;
    result = DrawEdge(dc, &drawn, edge, flags);
    probe_start("edge");
    probe_str("f", name);
    probe_hex("edge", edge);
    probe_hex("flags", flags);
    probe_u32("r", (DWORD) result);
    probe_s32("dl", drawn.left - rect.left);
    probe_s32("dt", drawn.top - rect.top);
    probe_s32("dr", drawn.right - rect.right);
    probe_s32("db", drawn.bottom - rect.bottom);
    probe_end();
    q19_pixels(dc, name, rect.left - 1, 12, rect.top - 1, rect.bottom + 1);
}

static void q19_frame(HDC dc, const char *name, UINT type, UINT state)
{
    RECT rect;
    RECT drawn;
    BOOL result;

    q19_next_cell(&rect, 16, 12);
    drawn = rect;
    result = DrawFrameControl(dc, &drawn, type, state);
    probe_start("dfc");
    probe_str("f", name);
    probe_u32("type", type);
    probe_hex("state", state);
    probe_u32("r", (DWORD) result);
    probe_s32("dl", drawn.left - rect.left);
    probe_s32("dt", drawn.top - rect.top);
    probe_s32("dr", drawn.right - rect.right);
    probe_s32("db", drawn.bottom - rect.bottom);
    probe_end();
    q19_pixels(dc, name, rect.left - 1, 18, rect.top - 1, rect.bottom + 1);
}

static void q19_fill(HDC dc, const char *name, HBRUSH brush)
{
    RECT rect;
    int result;

    q19_next_cell(&rect, 6, 4);
    result = FillRect(dc, &rect, brush);
    probe_start("fill");
    probe_str("f", name);
    probe_s32("r", (long) result);
    probe_end();
    q19_pixels(dc, name, rect.left - 1, 8, rect.top - 1, rect.bottom + 1);
}

typedef struct Q19EdgeCase
{
    const char *name;
    UINT edge;
} Q19EdgeCase;

static const Q19EdgeCase q19_edges[] = {
    {"raised", Q19_EDGE_RAISED},        {"sunken", Q19_EDGE_SUNKEN},
    {"etched", Q19_EDGE_ETCHED},        {"bump", Q19_EDGE_BUMP},
    {"r_out", Q19_BDR_RAISEDOUTER},     {"s_out", Q19_BDR_SUNKENOUTER},
    {"r_in", Q19_BDR_RAISEDINNER},      {"s_in", Q19_BDR_SUNKENINNER},
};

typedef struct Q19FlagCase
{
    const char *name;
    UINT flags;
} Q19FlagCase;

static const Q19FlagCase q19_rect_flags[] = {
    {"rect", Q19_BF_RECT},
    {"soft", Q19_BF_RECT | Q19_BF_SOFT},
    {"middle", Q19_BF_RECT | Q19_BF_MIDDLE},
};

static const Q19FlagCase q19_side_flags[] = {
    {"top", Q19_BF_TOP},
    {"left", Q19_BF_LEFT},
    {"bottom", Q19_BF_BOTTOM},
    {"right", Q19_BF_RIGHT},
    {"topleft", Q19_BF_TOP | Q19_BF_LEFT},
    {"botright", Q19_BF_BOTTOM | Q19_BF_RIGHT},
    {"top_soft", Q19_BF_TOP | Q19_BF_SOFT},
};

/* A figure's name: the edge's, '.', the flags'. */
static char q19_name[32];

static const char *q19_join(const char *first, const char *second)
{
    DWORD length = 0;
    const char *text;

    for (text = first; *text != '\0' && length < 15; text++) {
        q19_name[length++] = *text;
    }
    q19_name[length++] = '.';
    for (text = second; *text != '\0' && length < 31; text++) {
        q19_name[length++] = *text;
    }
    q19_name[length] = '\0';
    return q19_name;
}

static void q19_edges_phase(void)
{
    HDC dc = GetDC(q19_a);
    DWORD edge;
    DWORD flag;

    for (edge = 0; edge < sizeof(q19_edges) / sizeof(q19_edges[0]); edge++) {
        for (flag = 0; flag < sizeof(q19_rect_flags) / sizeof(q19_rect_flags[0]); flag++) {
            q19_edge(dc, q19_join(q19_edges[edge].name, q19_rect_flags[flag].name),
                     q19_edges[edge].edge, q19_rect_flags[flag].flags);
        }
    }
    for (edge = 0; edge < 3; edge++) {
        for (flag = 0; flag < sizeof(q19_side_flags) / sizeof(q19_side_flags[0]); flag++) {
            q19_edge(dc, q19_join(q19_edges[edge].name, q19_side_flags[flag].name),
                     q19_edges[edge].edge, q19_side_flags[flag].flags);
        }
    }
    for (edge = 0; edge < 4; edge++) {
        q19_edge(dc, q19_join(q19_edges[edge].name, "adjust"), q19_edges[edge].edge,
                 Q19_BF_RECT | Q19_BF_ADJUST);
    }
    q19_edge(dc, "raised.flat", Q19_EDGE_RAISED, Q19_BF_RECT | Q19_BF_FLAT);
    q19_edge(dc, "sunken.flat", Q19_EDGE_SUNKEN, Q19_BF_RECT | Q19_BF_FLAT);
    q19_edge(dc, "raised.mono", Q19_EDGE_RAISED, Q19_BF_RECT | Q19_BF_MONO);
    q19_edge(dc, "raised.softmid", Q19_EDGE_RAISED, Q19_BF_RECT | Q19_BF_SOFT | Q19_BF_MIDDLE);
    q19_edge(dc, "none.rect", 0, Q19_BF_RECT);
    q19_edge(dc, "raised.none", Q19_EDGE_RAISED, 0);
    ReleaseDC(q19_a, dc);
}

static void q19_frames_phase(void)
{
    HDC dc = GetDC(q19_a);

    q19_frame(dc, "push", Q19_DFC_BUTTON, Q19_DFCS_BUTTONPUSH);
    q19_frame(dc, "push.pushed", Q19_DFC_BUTTON, Q19_DFCS_BUTTONPUSH | Q19_DFCS_PUSHED);
    q19_frame(dc, "push.flat", Q19_DFC_BUTTON, Q19_DFCS_BUTTONPUSH | Q19_DFCS_FLAT);
    q19_frame(dc, "push.pushflat", Q19_DFC_BUTTON,
              Q19_DFCS_BUTTONPUSH | Q19_DFCS_PUSHED | Q19_DFCS_FLAT);
    q19_frame(dc, "push.inactive", Q19_DFC_BUTTON, Q19_DFCS_BUTTONPUSH | Q19_DFCS_INACTIVE);
    q19_frame(dc, "push.checked", Q19_DFC_BUTTON, Q19_DFCS_BUTTONPUSH | Q19_DFCS_CHECKED);
    q19_frame(dc, "push.adjust", Q19_DFC_BUTTON, Q19_DFCS_BUTTONPUSH | Q19_DFCS_ADJUSTRECT);
    q19_frame(dc, "check", Q19_DFC_BUTTON, Q19_DFCS_BUTTONCHECK);
    q19_frame(dc, "check.checked", Q19_DFC_BUTTON, Q19_DFCS_BUTTONCHECK | Q19_DFCS_CHECKED);
    q19_frame(dc, "radio", Q19_DFC_BUTTON, Q19_DFCS_BUTTONRADIO);
    q19_frame(dc, "caption", Q19_DFC_CAPTION, 0);
    q19_frame(dc, "type9", 9, 0);
    ReleaseDC(q19_a, dc);
}

static void q19_fills_phase(void)
{
    HDC dc = GetDC(q19_a);
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    RECT rect;
    int result;

    q19_fill(dc, "color1", (HBRUSH) (COLOR_WINDOW + 1));
    q19_fill(dc, "color0", (HBRUSH) (COLOR_SCROLLBAR + 1));
    q19_fill(dc, "sysbrush", GetSysColorBrush(COLOR_BTNSHADOW));
    q19_fill(dc, "stock", (HBRUSH) GetStockObject(BLACK_BRUSH));
    q19_fill(dc, "white", (HBRUSH) GetStockObject(WHITE_BRUSH));
    q19_fill(dc, "null_brush", (HBRUSH) GetStockObject(NULL_BRUSH));
    q19_fill(dc, "created", red);
    q19_fill(dc, "zero", NULL);
    q19_next_cell(&rect, 6, 4);
    rect.right = rect.left - 2;
    result = FillRect(dc, &rect, red);
    probe_start("fill");
    probe_str("f", "inverted");
    probe_s32("r", (long) result);
    probe_end();
    DeleteObject(red);
    ReleaseDC(q19_a, dc);
}

static void q19_bytes(const char *key, const char *text)
{
    DWORD word = 0;
    DWORD index;

    for (index = 0; index < 4; index++) {
        word = (word << 8) | (BYTE) text[index];
    }
    probe_hex(key, word);
}

static void q19_misc_phase(void)
{
    static char upper[] = "abz\xE0\xE9\xFF\x9A""1";
    LPSTR answer;
    HCURSOR arrow = LoadCursorA(NULL, IDC_ARROW);
    HCURSOR wait = LoadCursorA(NULL, IDC_WAIT);
    HCURSOR previous;

    answer = CharUpperA(upper);
    probe_start("upper_str");
    probe_str("same", answer == upper ? "yes" : "no");
    q19_bytes("b0", upper);
    q19_bytes("b4", upper + 4);
    probe_end();
    probe_start("upper_chr");
    probe_hex("a", (DWORD) CharUpperA((LPSTR) 'a'));
    probe_hex("e9", (DWORD) CharUpperA((LPSTR) 0xE9));
    probe_hex("ff", (DWORD) CharUpperA((LPSTR) 0xFF));
    probe_hex("one", (DWORD) CharUpperA((LPSTR) '1'));
    probe_end();

    previous = SetCursor(wait);
    probe_start("cursor");
    probe_str("prev", previous == arrow ? "arrow" : previous == NULL ? "null" : "other");
    previous = SetCursor(arrow);
    probe_str("back", previous == wait ? "wait" : previous == NULL ? "null" : "other");
    previous = SetCursor(NULL);
    probe_str("null", previous == arrow ? "arrow" : previous == NULL ? "null" : "other");
    previous = SetCursor(arrow);
    probe_str("again", previous == NULL ? "null" : "other");
    probe_end();
    probe_start("showcursor");
    probe_s32("t1", (long) ShowCursor(TRUE));
    probe_s32("f1", (long) ShowCursor(FALSE));
    probe_s32("f2", (long) ShowCursor(FALSE));
    probe_s32("t2", (long) ShowCursor(TRUE));
    probe_end();

    probe_start("beep");
    probe_u32("zero", (DWORD) MessageBeep(0));
    probe_u32("minus1", (DWORD) MessageBeep(0xFFFFFFFF));
    probe_end();
    probe_start("winhelp");
    probe_u32("quit", (DWORD) WinHelpA(q19_a, "Q19DRAW.HLP", Q19_HELP_QUIT, 0));
    probe_end();
    probe_start("delete_stock");
    probe_u32("null_pen", (DWORD) DeleteObject(GetStockObject(NULL_PEN)));
    probe_end();
}

static void q19_static_phase(void)
{
    HDC dc;
    RECT rect;
    BOOL has;

    /* What the parent's WM_CTLCOLORSTATIC answer painted. */
    GetWindowRect(q19_e, &rect);
    ScreenToClient(q19_a, (POINT *) &rect.left);
    ScreenToClient(q19_a, (POINT *) &rect.right);
    probe_start("static");
    probe_rect("rc", &rect);
    probe_end();
    dc = GetDC(q19_a);
    q19_pixels(dc, "static", rect.left - 1, 12, rect.top - 1, rect.top + 3);
    ReleaseDC(q19_a, dc);

    probe_phase("static_text");
    UpdateWindow(q19_a);
    SetWindowTextA(q19_e, "42");
    has = GetUpdateRect(q19_a, &rect, FALSE);
    probe_start("update_a");
    probe_u32("has", (DWORD) has);
    probe_rect("rc", &rect);
    probe_end();
    has = GetUpdateRect(q19_e, &rect, FALSE);
    probe_start("update_e");
    probe_u32("has", (DWORD) has);
    probe_rect("rc", &rect);
    probe_end();
    SetWindowTextA(q19_e, "42");
    has = GetUpdateRect(q19_e, &rect, FALSE);
    probe_start("update_same");
    probe_u32("has", (DWORD) has);
    probe_end();
}

static void q19_report_rect(const char *tag, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    probe_start(tag);
    probe_window("w", window);
    probe_rect("rc", &rect);
    probe_end();
}

static void q19_swp(const char *phase, HWND window, HWND after, int x, int y, int cx, int cy,
                    UINT flags)
{
    BOOL result;
    RECT rect;
    BOOL has;

    probe_phase(phase);
    result = SetWindowPos(window, after, x, y, cx, cy, flags);
    probe_start("swp");
    probe_hex("flags", flags);
    probe_u32("r", (DWORD) result);
    probe_end();
    q19_report_rect("after", window);
    has = GetUpdateRect(window, &rect, FALSE);
    probe_start("update");
    probe_u32("has", (DWORD) has);
    probe_rect("rc", &rect);
    probe_window("active", GetActiveWindow());
    probe_window("top", GetTopWindow(NULL));
    probe_end();
    UpdateWindow(window);
}

static void q19_swp_phases(void)
{
    q19_swp("swp_calc", q19_b, NULL, 0, 0, 180, 130, SWP_NOMOVE | SWP_NOZORDER);
    q19_swp("swp_move", q19_b, NULL, 330, 210, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    q19_swp("swp_nothing", q19_b, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
    q19_swp("swp_same", q19_b, NULL, 330, 210, 180, 130, SWP_NOZORDER);
    q19_swp("swp_top_noact", q19_a, HWND_TOP, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    q19_swp("swp_top", q19_b, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    q19_swp("swp_noredraw", q19_b, NULL, 0, 0, 200, 150,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOREDRAW);
    q19_swp("swp_hide", q19_b, NULL, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_HIDEWINDOW);
    q19_swp("swp_show", q19_b, NULL, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
    q19_swp("swp_child", q19_d, NULL, 300, 150, 60, 30, SWP_NOZORDER);
    q19_swp("swp_child_move", q19_d, NULL, 290, 140, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

static void q19_tick(void)
{
    RECT rect;

    q19_step++;
    switch (q19_step) {
        case 1:
            probe_phase("edges");
            q19_edges_phase();
            probe_phase("frames");
            q19_frames_phase();
            probe_phase("fills");
            q19_fills_phase();
            probe_phase("misc");
            q19_misc_phase();
            probe_phase("static");
            q19_static_phase();
            q19_swp_phases();
            probe_phase("enable_child");
            probe_start("enable");
            probe_u32("off", (DWORD) EnableWindow(q19_d, FALSE));
            probe_u32("off_again", (DWORD) EnableWindow(q19_d, FALSE));
            probe_end();
            probe_phase("click_disabled_child");
            GetWindowRect(q19_d, &rect);
            q19_click(rect.left + 10, rect.top + 10);
            break;

        case 2:
            probe_phase("enable_top");
            probe_start("enable");
            probe_u32("on", (DWORD) EnableWindow(q19_d, TRUE));
            probe_u32("on_again", (DWORD) EnableWindow(q19_d, TRUE));
            probe_u32("top_off", (DWORD) EnableWindow(q19_b, FALSE));
            probe_end();
            probe_phase("click_disabled_top");
            GetWindowRect(q19_b, &rect);
            q19_click(rect.left + 60, rect.top + 60);
            break;

        case 3:
            probe_phase("enable_top_again");
            probe_start("enable");
            probe_u32("top_on", (DWORD) EnableWindow(q19_b, TRUE));
            probe_end();
            probe_phase("click_enabled_child");
            GetWindowRect(q19_d, &rect);
            q19_click(rect.left + 10, rect.top + 10);
            break;

        default:
            probe_phase("close");
            KillTimer(q19_a, Q19_TIMER);
            q19_move(Q19_SCREEN_W - 1, Q19_SCREEN_H - 1);
            DestroyWindow(q19_b);
            DestroyWindow(q19_a);
            break;
    }
}

static LRESULT CALLBACK q19_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q19_pending_name != NULL) {
        probe_name_window(window, q19_pending_name);
        q19_pending_name = NULL;
        if (q19_pending_slot != NULL) {
            *q19_pending_slot = window;
            q19_pending_slot = NULL;
        }
    }
    q19_depth++;
    probe_trace(q19_dispatching && q19_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        probe_start("paint");
        probe_window("window", window);
        probe_u32("erase", (DWORD) paint.fErase);
        probe_rect("rc", &paint.rcPaint);
        probe_end();
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q19_TIMER) {
        q19_tick();
        result = 0;
    } else if (message == WM_CTLCOLORSTATIC && (HWND) lparam == q19_e) {
        SetBkColor((HDC) wparam, GetSysColor(COLOR_WINDOW));
        SetTextColor((HDC) wparam, GetSysColor(COLOR_WINDOWTEXT));
        result = (LRESULT) GetSysColorBrush(COLOR_WINDOW);
    } else {
        if (message == WM_DESTROY && window == q19_a) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q19_depth--;
    return result;
}

static void q19_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q19_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_BACKGROUND + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q19";
    RegisterClassA(&window_class);
}

static HWND q19_create(const char *name, HWND *slot, const char *class_name, DWORD style,
                       int x, int y, int cx, int cy, HWND parent, UINT id)
{
    HWND window;

    probe_phase(name);
    q19_pending_name = name;
    q19_pending_slot = slot;
    window = CreateWindowExA(0, class_name, name, style, x, y, cx, cy, parent, (HMENU) id,
                             GetModuleHandleA(NULL), NULL);
    if (q19_pending_name != NULL) {
        /* A system class: the probe's procedure never saw its NCCREATE. */
        probe_name_window(window, name);
        q19_pending_name = NULL;
        q19_pending_slot = NULL;
    }
    return window;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;

    probe_begin("Q19DRAW");
    probe_trace_mouse(1);
    q19_register();

    /* Out of the way of every window and every pixel the probe reads. */
    q19_move(Q19_SCREEN_W - 1, Q19_SCREEN_H - 1);

    q19_a = q19_create("a", &q19_a, "W95T_Q19", WS_OVERLAPPEDWINDOW, 10, 10, 400, 300, NULL, 0);
    q19_d = q19_create("d", &q19_d, "W95T_Q19", WS_CHILD | WS_VISIBLE, 300, 150, 60, 30, q19_a,
                       7);
    q19_e = q19_create("e", &q19_e, "STATIC", WS_CHILD | WS_VISIBLE | SS_RIGHT, 20, 240, 80, 12,
                       q19_a, 8);
    q19_b = q19_create("b", &q19_b, "W95T_Q19", WS_OVERLAPPEDWINDOW, 300, 200, 200, 150, NULL,
                       0);
    probe_check(q19_a != NULL && q19_b != NULL && q19_d != NULL && q19_e != NULL, "created");
    if (q19_a == NULL || q19_b == NULL || q19_d == NULL || q19_e == NULL) {
        probe_finish();
    }
    probe_phase("show_a");
    ShowWindow(q19_a, SW_SHOW);
    UpdateWindow(q19_a);
    probe_phase("show_b");
    ShowWindow(q19_b, SW_SHOW);
    UpdateWindow(q19_b);
    SetTimer(q19_a, Q19_TIMER, Q19_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q19_dispatching = 1;
        DispatchMessageA(&message);
        q19_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q19_a) && !IsWindow(q19_b), "closed");
    probe_finish();
}
