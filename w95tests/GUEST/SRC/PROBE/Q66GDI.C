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
 * Pixels GDI32 and USER32 draw where no earlier probe looked, read back from
 * memory DCs. It needs no input and opens no window; each phase announces
 * itself on a "phase" line.
 *
 *   - arc: Arc's four quadrants, a full sweep (start and end the same), two
 *     270-degree arcs, radials far outside the box, through its corners, an
 *     odd box and a small one;
 *   - polygon: a self-crossing five-point star filled in ALTERNATE and in
 *     WINDING (SetPolyFillMode by name), its outline alone, and a triangle
 *     with a steep edge whose half-way rows are ties, filled and outlined;
 *     LineTo along steep and shallow edges both ways, ties on every fourth
 *     row or column;
 *   - gray: GrayStringA with a black brush at three origins (which pixels of
 *     its 50% pattern stay), a count of -1 with no procedure, and with an
 *     output procedure: counts of 0 and -1, no size, and the procedure
 *     answering FALSE; what the procedure is handed (its DC, data, count,
 *     font and bitmap);
 *   - tabs: DrawTextExA's tab stops with iTabLength 0, 1, 2 and 4, with and
 *     without DT_TABSTOP, with no DRAWTEXTPARAMS, and DT_CALCRECT; then
 *     DrawTextA's first and second tab in MS Sans Serif 10 and 8 as a dialog
 *     asks for them, where tmAveCharWidth and the width of an x disagree;
 *   - stretch: StretchBlt in COLORONCOLOR and BLACKONWHITE shrinking rows and
 *     columns to 1, 2 and more pixels, and growing at ratios that are not
 *     whole numbers. Every source pixel has a colour of its own, all bits
 *     set but one for its column and one for its row, so a target pixel
 *     says which source pixels made it, ANDed or not.
 * Two-colour pictures are rows of bits ("b" lines, 1 for any pixel that is
 * not white, the leftmost pixel in the top bit) and a "pic" line: how many
 * pixels are ink, on even and odd x + y, and how many are not black. Text is
 * placed by "ink" boxes (PROBEPX). Only the probe's own drawings appear.
 *
 * A tab length of 0 (iTabLength 0, or DT_TABSTOP with no structure, whose
 * format then holds none) may divide by zero or never end inside Windows 95,
 * and a count of -1 with no procedure reaches TextOutA; each such case runs
 * in this program started again ("/tab N", "/gray N"), and the parent writes
 * how it ended, stopping it after 2.5 s (a case takes well under one).
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "W95X.H"

#define Q66_ID "Q66GDI"
#define Q66_WHITE RGB(255, 255, 255)
#define Q66_ROWS_PER_LINE 6
#define Q66_MAX_WIDTH 40
#define Q66_TAB_W 140
#define Q66_TAB_H 16
#define Q66_GRAY_W 40
#define Q66_GRAY_H 20
#define Q66_SB_MAX 12
#define Q66_LETTERS "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define Q66_ARG_TAB "/tab"
#define Q66_ARG_GRAY "/gray"
#define Q66_CHILD_WAIT_MS 2500
#define Q66_STOPPED 0xDEADDEADUL
/* GrayStringA's text: "Gray", then zeros as far as a 16-bit count could read. */
#define Q66_GRAY_TEXT 65552

typedef int(WINAPI *Q66SetPolyFillMode)(HDC dc, int mode);
typedef int(WINAPI *Q66GetPolyFillMode)(HDC dc);

typedef struct Q66Arc
{
    const char *name;
    int left;
    int top;
    int right;
    int bottom;
    int start_x;
    int start_y;
    int end_x;
    int end_y;
} Q66Arc;

typedef struct Q66Line
{
    const char *name;
    int from_x;
    int from_y;
    int to_x;
    int to_y;
} Q66Line;

typedef struct Q66Gray
{
    const char *name;
    int with_proc;
    int count;
    int x;
    int y;
    int width;
    int height;
    BOOL proc_answer;
    int child;
} Q66Gray;

typedef struct Q66Tab
{
    const char *name;
    const char *text;
    UINT format;
    int tab_length;
    int params;
    int child;
} Q66Tab;

typedef struct Q66Stretch
{
    const char *name;
    int rows;
    long source;
    long target;
} Q66Stretch;

/* How a tab case calls: DrawTextExA with or without the structure, or DrawTextA. */
enum
{
    Q66_EX_NULL,
    Q66_EX_PARAMS,
    Q66_PLAIN
};

/* One box, its centre at 16,14: right 28,14, top 16,4, left 4,14, bottom 16,24. */
static const Q66Arc q66_arcs[] = {
    {"arc_q1", 4, 4, 28, 24, 28, 14, 16, 4},     {"arc_q2", 4, 4, 28, 24, 16, 4, 4, 14},
    {"arc_q3", 4, 4, 28, 24, 4, 14, 16, 24},     {"arc_q4", 4, 4, 28, 24, 16, 24, 28, 14},
    {"arc_full", 4, 4, 28, 24, 28, 14, 28, 14},  {"arc_fullx", 4, 4, 28, 24, 40, 40, 40, 40},
    {"arc_270", 4, 4, 28, 24, 28, 14, 16, 24},   {"arc_270b", 4, 4, 28, 24, 16, 4, 28, 14},
    {"arc_far", 4, 4, 28, 24, 100, -60, -80, 30}, {"arc_diag", 4, 4, 28, 24, 28, 4, 4, 24},
    {"arc_odd", 5, 5, 26, 22, 26, 13, 15, 5},    {"arc_small", 4, 4, 8, 8, 8, 6, 6, 4},
};

/* A pentagram drawn point to every second point, so that its edges cross. */
static const POINT q66_star[5] = {{16, 2}, {8, 27}, {29, 12}, {3, 12}, {24, 27}};

/* A triangle whose left edge falls 6 across 24 down: x is half-way on rows 4, 8, ... */
static const POINT q66_steep[3] = {{10, 2}, {4, 26}, {20, 26}};

static const Q66Line q66_lines[] = {
    {"ln_sdn", 10, 2, 4, 26}, {"ln_sup", 4, 26, 10, 2}, {"ln_pdn", 4, 2, 10, 26},
    {"ln_pup", 10, 26, 4, 2}, {"ln_hdn", 2, 10, 26, 4}, {"ln_hup", 26, 4, 2, 10},
};

static const Q66Gray q66_grays[] = {
    {"gs_black", 0, 4, 2, 2, 0, 0, TRUE, 0},
    {"gs_x3", 0, 4, 3, 2, 0, 0, TRUE, 0},
    {"gs_y3", 0, 4, 2, 3, 0, 0, TRUE, 0},
    {"gs_proc", 1, 4, 2, 2, 36, 16, TRUE, 0},
    {"gs_cnt0", 1, 0, 2, 2, 36, 16, TRUE, 0},
    {"gs_cntm1", 1, -1, 2, 2, 36, 16, TRUE, 0},
    {"gs_size0", 1, 4, 2, 2, 0, 0, TRUE, 0},
    {"gs_c0s0", 1, 0, 2, 2, 0, 0, TRUE, 0},
    {"gs_false", 1, 4, 2, 2, 36, 16, FALSE, 0},
    {"gs_falsem1", 1, -1, 2, 2, 36, 16, FALSE, 0},
    {"gs_np_m1", 0, -1, 2, 2, 36, 16, TRUE, 1},
};

/* The System font's: a tab after nothing, so the only ink is the b after it.
 * Those whose tab length is 0 run in children (the last field). */
static const Q66Tab q66_tabs[] = {
    {"sys_b", "b", 0, 0, Q66_PLAIN, 0},
    {"sys_t1", "\tb", DT_EXPANDTABS, 0, Q66_PLAIN, 0},
    {"dtx_t1", "\tb", DT_EXPANDTABS | DT_TABSTOP, 1, Q66_EX_PARAMS, 0},
    {"dtx_t2", "\tb", DT_EXPANDTABS | DT_TABSTOP, 2, Q66_EX_PARAMS, 0},
    {"dtx_t4", "\tb", DT_EXPANDTABS | DT_TABSTOP, 4, Q66_EX_PARAMS, 0},
    {"dtx_e4", "\tb", DT_EXPANDTABS, 4, Q66_EX_PARAMS, 0},
    {"dtx_nulle", "\tb", DT_EXPANDTABS, 0, Q66_EX_NULL, 0},
    {"dtx_t0", "\tb", DT_EXPANDTABS | DT_TABSTOP, 0, Q66_EX_PARAMS, 1},
    {"dtx_t0b", "\t\tb", DT_EXPANDTABS | DT_TABSTOP, 0, Q66_EX_PARAMS, 1},
    {"dtx_c0", "\tb", DT_EXPANDTABS | DT_TABSTOP | DT_CALCRECT, 0, Q66_EX_PARAMS, 1},
    {"dtx_e0", "\tb", DT_EXPANDTABS, 0, Q66_EX_PARAMS, 1},
    {"dtx_null", "\tb", DT_EXPANDTABS | DT_TABSTOP, 0, Q66_EX_NULL, 1},
    {"dtx_cnull", "\tb", DT_EXPANDTABS | DT_TABSTOP | DT_CALCRECT, 0, Q66_EX_NULL, 1},
};

/* Per dialog font: the b alone, after one and two tabs, and after one tab
 * of iTabLength 1, which is one tab unit wide. */
static const Q66Tab q66_font_tabs[] = {
    {"b", "b", 0, 0, Q66_PLAIN, 0},
    {"t1", "\tb", DT_EXPANDTABS, 0, Q66_PLAIN, 0},
    {"t2", "\t\tb", DT_EXPANDTABS, 0, Q66_PLAIN, 0},
    {"u1", "\tb", DT_EXPANDTABS | DT_TABSTOP, 1, Q66_EX_PARAMS, 0},
};

/* Columns (rows 0) and rows (rows 1): to 1, to 2, other shrinks, growths, the same. */
static const Q66Stretch q66_stretches[] = {
    {"c2to1", 0, 2, 1},    {"c3to1", 0, 3, 1},    {"c4to1", 0, 4, 1},    {"c5to1", 0, 5, 1},
    {"c7to1", 0, 7, 1},    {"c3to2", 0, 3, 2},    {"c4to2", 0, 4, 2},    {"c5to2", 0, 5, 2},
    {"c6to2", 0, 6, 2},    {"c7to2", 0, 7, 2},    {"c9to2", 0, 9, 2},    {"c5to3", 0, 5, 3},
    {"c7to3", 0, 7, 3},    {"c7to4", 0, 7, 4},    {"c9to4", 0, 9, 4},    {"c10to7", 0, 10, 7},
    {"c12to5", 0, 12, 5},  {"c12to7", 0, 12, 7},  {"c2to3", 0, 2, 3},    {"c2to5", 0, 2, 5},
    {"c3to5", 0, 3, 5},    {"c3to7", 0, 3, 7},    {"c4to7", 0, 4, 7},    {"c5to12", 0, 5, 12},
    {"c5to5", 0, 5, 5},    {"r2to1", 1, 2, 1},    {"r3to1", 1, 3, 1},    {"r4to1", 1, 4, 1},
    {"r5to1", 1, 5, 1},    {"r7to1", 1, 7, 1},    {"r3to2", 1, 3, 2},    {"r4to2", 1, 4, 2},
    {"r5to2", 1, 5, 2},    {"r6to2", 1, 6, 2},    {"r7to2", 1, 7, 2},    {"r9to2", 1, 9, 2},
    {"r5to3", 1, 5, 3},    {"r7to3", 1, 7, 3},    {"r7to4", 1, 7, 4},    {"r9to4", 1, 9, 4},
    {"r10to7", 1, 10, 7},  {"r12to5", 1, 12, 5},  {"r12to7", 1, 12, 7},  {"r2to3", 1, 2, 3},
    {"r2to5", 1, 2, 5},    {"r3to5", 1, 3, 5},    {"r3to7", 1, 3, 7},    {"r4to7", 1, 4, 7},
    {"r5to12", 1, 5, 12},  {"r5to5", 1, 5, 5},
};

static HDC q66_screen;
static HDC q66_mem;
static HDC q66_mem2;
static HBITMAP q66_mem_default;
static HBITMAP q66_mem2_default;
static HBITMAP q66_canvas_bitmap;
static long q66_width;
static long q66_height;
static char q66_rows[Q66_ROWS_PER_LINE][Q66_MAX_WIDTH / 4 + 2];
static char q66_lo[Q66_SB_MAX + 1];
static char q66_count[Q66_SB_MAX + 1];
static char q66_lo2[Q66_SB_MAX + 1];
static char q66_count2[Q66_SB_MAX + 1];
static char q66_gray_text[Q66_GRAY_TEXT];

/* What GrayStringA's output procedure was handed. */
static DWORD q66_gray_calls;
static int q66_gray_count;
static HDC q66_gray_dc;
static LPARAM q66_gray_data;
static HGDIOBJ q66_gray_font;
static long q66_gray_bm_width;
static long q66_gray_bm_height;
static long q66_gray_bm_bits;
static BOOL q66_gray_answer;

/* ---- helpers --------------------------------------------------------------- */

static FARPROC q66_proc_of(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);

    return handle != NULL ? GetProcAddress(handle, name) : NULL;
}

static void q66_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q66_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

static void q66_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void q66_open_dcs(void)
{
    q66_screen = GetDC(NULL);
    q66_mem = CreateCompatibleDC(q66_screen);
    q66_mem2 = CreateCompatibleDC(q66_screen);
    q66_mem_default = (HBITMAP) GetCurrentObject(q66_mem, OBJ_BITMAP);
    q66_mem2_default = (HBITMAP) GetCurrentObject(q66_mem2, OBJ_BITMAP);
}

static void q66_close_dcs(void)
{
    DeleteDC(q66_mem);
    DeleteDC(q66_mem2);
    ReleaseDC(NULL, q66_screen);
}

/* Runs case @p which in a child started with "@p word which", and writes how it ended. */
static void q66_spawn(const char *word, DWORD which, const char *name)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD length = 0;
    DWORD waited;
    DWORD code = 0;

    while (word[length] != '\0') {
        arguments[length] = word[length];
        length++;
    }
    arguments[length++] = ' ';
    probe_format_hex(arguments, length, which);
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("ended");
        probe_str("n", name);
        probe_str("spawn", "failed");
        probe_end();
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q66_CHILD_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, Q66_STOPPED);
        WaitForSingleObject(process.hProcess, Q66_CHILD_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("ended");
    probe_str("n", name);
    probe_u32("stopped", waited != WAIT_OBJECT_0);
    probe_hex("code", code);
    probe_end();
}

/* A white canvas in q66_mem, with the black pen, no brush, the System font and
 * transparent black text. */
static void q66_canvas(long width, long height)
{
    RECT rect;

    q66_canvas_bitmap = CreateCompatibleBitmap(q66_screen, width, height);
    q66_width = width;
    q66_height = height;
    SelectObject(q66_mem, q66_canvas_bitmap);
    q66_set_rect(&rect, 0, 0, width, height);
    FillRect(q66_mem, &rect, (HBRUSH) GetStockObject(WHITE_BRUSH));
    SelectObject(q66_mem, GetStockObject(BLACK_PEN));
    SelectObject(q66_mem, GetStockObject(NULL_BRUSH));
    SelectObject(q66_mem, GetStockObject(SYSTEM_FONT));
    SetBkMode(q66_mem, TRANSPARENT);
    SetBkColor(q66_mem, Q66_WHITE);
    SetTextColor(q66_mem, RGB(0, 0, 0));
}

static void q66_canvas_end(void)
{
    SelectObject(q66_mem, GetStockObject(BLACK_PEN));
    SelectObject(q66_mem, GetStockObject(WHITE_BRUSH));
    SelectObject(q66_mem, GetStockObject(SYSTEM_FONT));
    SelectObject(q66_mem, q66_mem_default);
    DeleteObject(q66_canvas_bitmap);
    q66_canvas_bitmap = NULL;
}

/* The canvas as rows of bits, six rows a line (at most 40 pixels a row: ten
 * hex digits), then the "pic" line with @p answer, the call's own. */
static void q66_bits(const char *name, long answer)
{
    static const char table[] = "0123456789ABCDEF";
    static const char *const keys[Q66_ROWS_PER_LINE] = {"0", "1", "2", "3", "4", "5"};
    long digits = (q66_width > Q66_MAX_WIDTH ? Q66_MAX_WIDTH : q66_width + 3) / 4;
    DWORD ink = 0;
    DWORD even = 0;
    DWORD odd = 0;
    DWORD not_black = 0;
    long y;

    for (y = 0; y < q66_height; y += Q66_ROWS_PER_LINE) {
        long count = q66_height - y < Q66_ROWS_PER_LINE ? q66_height - y : Q66_ROWS_PER_LINE;
        long row;

        for (row = 0; row < count; row++) {
            long digit;

            for (digit = 0; digit < digits; digit++) {
                DWORD nibble = 0;
                long bit;

                for (bit = 0; bit < 4; bit++) {
                    long x = digit * 4 + bit;
                    COLORREF colour;

                    if (x >= q66_width || x >= Q66_MAX_WIDTH) {
                        continue;
                    }
                    colour = GetPixel(q66_mem, x, y + row);
                    if (colour == Q66_WHITE) {
                        continue;
                    }
                    nibble |= 8UL >> bit;
                    ink++;
                    if (((x + y + row) & 1) == 0) {
                        even++;
                    } else {
                        odd++;
                    }
                    if (colour != RGB(0, 0, 0)) {
                        not_black++;
                    }
                }
                q66_rows[row][digit] = table[nibble];
            }
            q66_rows[row][digits] = '\0';
        }
        probe_start("b");
        probe_str("f", name);
        probe_s32("y", y);
        for (row = 0; row < count; row++) {
            probe_str(keys[row], q66_rows[row]);
        }
        probe_end();
    }
    probe_start("pic");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("n", ink);
    probe_u32("pe", even);
    probe_u32("po", odd);
    probe_u32("nb", not_black);
    probe_end();
}

/* ---- arc --------------------------------------------------------------------- */

static void q66_arc_phase(void)
{
    DWORD index;

    q66_phase("arc");
    for (index = 0; index < sizeof(q66_arcs) / sizeof(q66_arcs[0]); index++) {
        const Q66Arc *arc = &q66_arcs[index];
        BOOL answer;

        q66_canvas(32, 28);
        answer = Arc(q66_mem, arc->left, arc->top, arc->right, arc->bottom, arc->start_x,
                     arc->start_y, arc->end_x, arc->end_y);
        q66_bits(arc->name, (long) answer);
        q66_canvas_end();
    }
}

/* ---- polygon ------------------------------------------------------------------ */

static void q66_polygon(const char *name, const POINT *points, int count, int fill)
{
    BOOL answer;

    q66_canvas(32, 28);
    if (fill) {
        SelectObject(q66_mem, GetStockObject(NULL_PEN));
        SelectObject(q66_mem, GetStockObject(BLACK_BRUSH));
    }
    answer = Polygon(q66_mem, (POINT *) points, count);
    q66_bits(name, (long) answer);
    q66_canvas_end();
}

static void q66_polygon_phase(void)
{
    Q66SetPolyFillMode set_mode =
        (Q66SetPolyFillMode) q66_proc_of("GDI32.DLL", "SetPolyFillMode");
    Q66GetPolyFillMode get_mode =
        (Q66GetPolyFillMode) q66_proc_of("GDI32.DLL", "GetPolyFillMode");
    DWORD index;

    q66_phase("polygon");
    if (set_mode == NULL || get_mode == NULL) {
        q66_missing("fill", set_mode == NULL ? "SetPolyFillMode" : "GetPolyFillMode");
    } else {
        int first = get_mode(q66_mem);
        int set_winding = set_mode(q66_mem, WINDING);
        int winding = get_mode(q66_mem);
        int set_alternate = set_mode(q66_mem, ALTERNATE);
        int bad = set_mode(q66_mem, 3);
        int after_bad = get_mode(q66_mem);

        probe_start("fill");
        probe_s32("get0", first);
        probe_s32("setw", set_winding);
        probe_s32("getw", winding);
        probe_s32("seta", set_alternate);
        probe_s32("set3", bad);
        probe_s32("get3", after_bad);
        probe_end();
        set_mode(q66_mem, ALTERNATE);
    }
    q66_polygon("star_alt", q66_star, 5, 1);
    if (set_mode != NULL) {
        set_mode(q66_mem, WINDING);
        q66_polygon("star_wind", q66_star, 5, 1);
        set_mode(q66_mem, ALTERNATE);
    }
    q66_polygon("star_pen", q66_star, 5, 0);
    q66_polygon("steep_f", q66_steep, 3, 1);
    q66_polygon("steep_p", q66_steep, 3, 0);
    for (index = 0; index < sizeof(q66_lines) / sizeof(q66_lines[0]); index++) {
        const Q66Line *line = &q66_lines[index];
        BOOL answer;

        q66_canvas(32, 28);
        MoveToEx(q66_mem, line->from_x, line->from_y, NULL);
        answer = LineTo(q66_mem, line->to_x, line->to_y);
        q66_bits(line->name, (long) answer);
        q66_canvas_end();
    }
}

/* ---- gray ---------------------------------------------------------------------- */

static BOOL CALLBACK q66_gray_proc(HDC dc, LPARAM data, int count)
{
    HGDIOBJ bitmap;
    BITMAP info;

    q66_gray_calls++;
    q66_gray_dc = dc;
    q66_gray_data = data;
    q66_gray_count = count;
    q66_gray_font = GetCurrentObject(dc, OBJ_FONT);
    bitmap = GetCurrentObject(dc, OBJ_BITMAP);
    probe_zero(&info, sizeof(info));
    if (bitmap != NULL && GetObjectA(bitmap, sizeof(info), &info) != 0) {
        q66_gray_bm_width = info.bmWidth;
        q66_gray_bm_height = info.bmHeight;
        q66_gray_bm_bits = info.bmBitsPixel;
    }
    TextOutA(dc, 0, 0, "Out", 3);
    return q66_gray_answer;
}

static void q66_gray_case(const Q66Gray *gray)
{
    const char *text = q66_gray_text;
    GRAYSTRINGPROC proc = NULL;
    const char *dc_word;
    const char *font_word;
    HGDIOBJ font;
    BOOL answer;

    q66_gray_text[0] = 'G';
    q66_gray_text[1] = 'r';
    q66_gray_text[2] = 'a';
    q66_gray_text[3] = 'y';
    q66_canvas(Q66_GRAY_W, Q66_GRAY_H);
    font = GetCurrentObject(q66_mem, OBJ_FONT);
    q66_gray_calls = 0;
    q66_gray_count = -99;
    q66_gray_dc = NULL;
    q66_gray_data = 0;
    q66_gray_font = NULL;
    q66_gray_bm_width = -1;
    q66_gray_bm_height = -1;
    q66_gray_bm_bits = -1;
    q66_gray_answer = gray->proc_answer;
    if (gray->with_proc) {
        proc = (GRAYSTRINGPROC) q66_gray_proc;
    }
    answer = GrayStringA(q66_mem, (HBRUSH) GetStockObject(BLACK_BRUSH), proc, (LPARAM) text,
                         gray->count, gray->x, gray->y, gray->width, gray->height);
    if (gray->with_proc) {
        dc_word = q66_gray_dc == q66_mem ? "same" : "other";
        font_word = q66_gray_font == font ? "same" : "other";
        probe_start("gs");
        probe_str("f", gray->name);
        probe_s32("r", (long) answer);
        probe_u32("calls", q66_gray_calls);
        probe_s32("len", q66_gray_count);
        probe_str("dc", q66_gray_dc == NULL ? "null" : dc_word);
        probe_str("data", q66_gray_data == (LPARAM) text ? "same" : "other");
        probe_end();
        probe_start("gs2");
        probe_str("f", gray->name);
        probe_str("font", q66_gray_font == NULL ? "null" : font_word);
        probe_point("bm", q66_gray_bm_width, q66_gray_bm_height);
        probe_s32("bpp", q66_gray_bm_bits);
        probe_end();
    }
    q66_bits(gray->name, (long) answer);
    q66_canvas_end();
}

static void q66_gray_phase(void)
{
    DWORD index;

    q66_phase("gray");
    for (index = 0; index < sizeof(q66_grays) / sizeof(q66_grays[0]); index++) {
        if (q66_grays[index].child) {
            q66_spawn(Q66_ARG_GRAY, index, q66_grays[index].name);
        } else {
            q66_gray_case(&q66_grays[index]);
        }
    }
}

/* ---- tabs ---------------------------------------------------------------------- */

/* A font made as Windows 95's dialog manager makes a dialog's. */
static HFONT q66_dialog_font(int points)
{
    long height = -MulDiv(points, GetDeviceCaps(q66_screen, LOGPIXELSY), 72);

    return CreateFontA((int) height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, PROOF_QUALITY, FF_DONTCARE,
                       "MS Sans Serif");
}

static void q66_font_line(const char *name, HFONT font, int points)
{
    TEXTMETRICA metrics;
    SIZE x_size;
    SIZE letters;
    char face[32];
    int got;

    q66_canvas(8, 8);
    SelectObject(q66_mem, font);
    probe_zero(&metrics, sizeof(metrics));
    GetTextMetricsA(q66_mem, &metrics);
    x_size.cx = -1;
    letters.cx = -1;
    GetTextExtentPoint32A(q66_mem, "x", 1, &x_size);
    GetTextExtentPoint32A(q66_mem, Q66_LETTERS, 52, &letters);
    face[0] = '\0';
    got = GetTextFaceA(q66_mem, sizeof(face), face);
    q66_canvas_end();
    probe_start("font");
    probe_str("f", name);
    probe_s32("pt", points);
    probe_s32("tmh", metrics.tmHeight);
    probe_s32("ave", metrics.tmAveCharWidth);
    probe_s32("max", metrics.tmMaxCharWidth);
    probe_s32("x", x_size.cx);
    probe_s32("w52", letters.cx);
    probe_end();
    probe_start("font2");
    probe_str("f", name);
    probe_s32("fr", got);
    probe_str("face", face);
    probe_s32("wt", metrics.tmWeight);
    probe_u32("cs", metrics.tmCharSet);
    probe_end();
}

/* One tab case on a white canvas: the answer, uiLengthDrawn when there is a
 * structure (seeded 777, so a value left alone shows), and the ink box, or
 * for DT_CALCRECT the rectangle. */
static void q66_tab_case(const char *name, HFONT font, const Q66Tab *tab)
{
    static char text[16];
    DRAWTEXTPARAMS params;
    RECT rect;
    DWORD index;
    int answer;

    for (index = 0; tab->text[index] != '\0' && index + 1 < sizeof(text); index++) {
        text[index] = tab->text[index];
    }
    text[index] = '\0';
    q66_canvas(Q66_TAB_W, Q66_TAB_H);
    if (font != NULL) {
        SelectObject(q66_mem, font);
    }
    q66_set_rect(&rect, 0, 0, Q66_TAB_W, Q66_TAB_H);
    probe_zero(&params, sizeof(params));
    params.cbSize = sizeof(params);
    params.iTabLength = tab->tab_length;
    params.uiLengthDrawn = 777;
    if (tab->params == Q66_PLAIN) {
        answer = DrawTextA(q66_mem, text, -1, &rect, tab->format | DT_NOCLIP | DT_SINGLELINE);
    } else {
        answer = DrawTextExA(q66_mem, text, -1, &rect, tab->format | DT_NOCLIP | DT_SINGLELINE,
                             tab->params == Q66_EX_PARAMS ? &params : NULL);
    }
    probe_start("dtx");
    probe_str("f", name);
    probe_s32("r", answer);
    if (tab->params == Q66_EX_PARAMS) {
        probe_u32("drawn", params.uiLengthDrawn);
    }
    if ((tab->format & DT_CALCRECT) != 0) {
        probe_rect("rc", &rect);
    }
    probe_end();
    if ((tab->format & DT_CALCRECT) == 0) {
        q66_set_rect(&rect, 0, 0, Q66_TAB_W, Q66_TAB_H);
        probe_px_ink(name, q66_mem, &rect, Q66_WHITE);
    }
    q66_canvas_end();
}

static void q66_tab_phase(void)
{
    static const int points[2] = {10, 8};
    static const char *const font_names[2] = {"ss10", "ss8"};
    char name[16];
    DWORD index;
    DWORD which;

    q66_phase("tabs");
    for (index = 0; index < sizeof(q66_tabs) / sizeof(q66_tabs[0]); index++) {
        if (q66_tabs[index].child) {
            q66_spawn(Q66_ARG_TAB, index, q66_tabs[index].name);
        } else {
            q66_tab_case(q66_tabs[index].name, NULL, &q66_tabs[index]);
        }
    }
    for (which = 0; which < 2; which++) {
        HFONT font = q66_dialog_font(points[which]);

        q66_font_line(font_names[which], font, points[which]);
        for (index = 0; index < sizeof(q66_font_tabs) / sizeof(q66_font_tabs[0]); index++) {
            DWORD length = 0;
            DWORD at;

            for (at = 0; font_names[which][at] != '\0'; at++) {
                name[length++] = font_names[which][at];
            }
            name[length++] = '_';
            for (at = 0; q66_font_tabs[index].name[at] != '\0'; at++) {
                name[length++] = q66_font_tabs[index].name[at];
            }
            name[length] = '\0';
            q66_tab_case(name, font, &q66_font_tabs[index]);
        }
        DeleteObject(font);
    }
}

/* ---- stretch ----------------------------------------------------------------------- */

/* All bits set but bit sx (the column) and bit 12 + sy (the row). */
static COLORREF q66_code(long column, long row)
{
    return (COLORREF) (0x00FFFFFFUL & ~((1UL << column) | (1UL << (12 + row))));
}

static char q66_digit(DWORD value)
{
    if (value < 10) {
        return (char) ('0' + value);
    }
    if (value < 36) {
        return (char) ('A' + value - 10);
    }
    return '?';
}

/* The lowest of the cleared bits within @p span, and how many there are:
 * '.' for none, or for a bit cleared past the span (a pixel StretchBlt did
 * not write); answers 1 when the cleared bits are not one run. */
static int q66_decode(DWORD cleared, long span, char *low, char *count)
{
    DWORD first = 0;
    DWORD number = 0;
    DWORD bit;
    int run = 0;
    int gap = 0;

    if (cleared == 0 || (cleared >> span) != 0) {
        *low = '.';
        *count = '.';
        return 0;
    }
    for (bit = 0; bit < (DWORD) span; bit++) {
        if ((cleared >> bit) & 1) {
            if (number == 0) {
                first = bit;
            } else if (!run) {
                gap = 1;
            }
            number++;
            run = 1;
        } else {
            run = 0;
        }
    }
    *low = q66_digit(first);
    *count = q66_digit(number);
    return gap;
}

/* A source of @p width by @p height coded pixels, selected into q66_mem2;
 * answers how many did not read back as written. */
static HBITMAP q66_source(long width, long height, DWORD *bad)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q66_screen, width, height);
    long x;
    long y;

    *bad = 0;
    SelectObject(q66_mem2, bitmap);
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            SetPixel(q66_mem2, x, y, q66_code(x, y));
        }
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            if (GetPixel(q66_mem2, x, y) != q66_code(x, y)) {
                (*bad)++;
            }
        }
    }
    return bitmap;
}

/* The target starts black: every bit clear, so a pixel left alone decodes as
 * bits cleared past the source and prints '.'. */
static void q66_target(long width, long height)
{
    RECT rect;

    q66_canvas_bitmap = CreateCompatibleBitmap(q66_screen, width, height);
    SelectObject(q66_mem, q66_canvas_bitmap);
    q66_set_rect(&rect, 0, 0, width, height);
    FillRect(q66_mem, &rect, (HBRUSH) GetStockObject(BLACK_BRUSH));
}

static void q66_stretch_one(const Q66Stretch *stretch, int mode)
{
    long source_width = stretch->rows ? 1 : stretch->source;
    long source_height = stretch->rows ? stretch->source : 1;
    long target_width = stretch->rows ? 1 : stretch->target;
    long target_height = stretch->rows ? stretch->target : 1;
    DWORD bad;
    HBITMAP source = q66_source(source_width, source_height, &bad);
    DWORD wrong = 0;
    int gaps = 0;
    int previous;
    BOOL answer;
    long at;

    q66_target(target_width, target_height);
    previous = SetStretchBltMode(q66_mem, mode);
    answer = StretchBlt(q66_mem, 0, 0, target_width, target_height, q66_mem2, 0, 0, source_width,
                        source_height, SRCCOPY);
    SetStretchBltMode(q66_mem, previous);
    for (at = 0; at < stretch->target; at++) {
        COLORREF colour = GetPixel(q66_mem, stretch->rows ? 0 : at, stretch->rows ? at : 0);
        DWORD cleared = ~(DWORD) colour & 0x00FFFFFFUL;
        DWORD along = stretch->rows ? (cleared >> 12) & 0xFFF : cleared & 0xFFF;
        DWORD across = stretch->rows ? cleared & 0xFFF : (cleared >> 12) & 0xFFF;

        gaps |= q66_decode(along, stretch->source, &q66_lo[at], &q66_count[at]);
        /* The other axis has one pixel: its bit 0 alone is cleared. */
        if (across != 1) {
            wrong++;
        }
    }
    q66_lo[stretch->target] = '\0';
    q66_count[stretch->target] = '\0';
    probe_start("sb");
    probe_str("f", stretch->name);
    probe_s32("m", mode);
    probe_s32("r", (long) answer);
    probe_str("lo", q66_lo);
    probe_str("n", q66_count);
    probe_s32("gap", gaps);
    probe_u32("bad", bad + wrong);
    probe_end();
    SelectObject(q66_mem, q66_mem_default);
    DeleteObject(q66_canvas_bitmap);
    q66_canvas_bitmap = NULL;
    SelectObject(q66_mem2, q66_mem2_default);
    DeleteObject(source);
}

/* Both axes at once: per target row, the columns' and the rows' runs. */
static void q66_stretch_two(const char *name, long source_width, long source_height,
                            long target_width, long target_height, int mode)
{
    DWORD bad;
    HBITMAP source = q66_source(source_width, source_height, &bad);
    int previous;
    BOOL answer;
    long x;
    long y;

    q66_target(target_width, target_height);
    previous = SetStretchBltMode(q66_mem, mode);
    answer = StretchBlt(q66_mem, 0, 0, target_width, target_height, q66_mem2, 0, 0, source_width,
                        source_height, SRCCOPY);
    SetStretchBltMode(q66_mem, previous);
    probe_start("sb2");
    probe_str("f", name);
    probe_s32("m", mode);
    probe_s32("r", (long) answer);
    probe_u32("bad", bad);
    probe_end();
    for (y = 0; y < target_height; y++) {
        int gaps = 0;

        for (x = 0; x < target_width; x++) {
            COLORREF colour = GetPixel(q66_mem, x, y);
            DWORD cleared = ~(DWORD) colour & 0x00FFFFFFUL;

            gaps |= q66_decode(cleared & 0xFFF, source_width, &q66_lo[x], &q66_count[x]);
            gaps |= q66_decode((cleared >> 12) & 0xFFF, source_height, &q66_lo2[x],
                               &q66_count2[x]);
        }
        q66_lo[target_width] = '\0';
        q66_count[target_width] = '\0';
        q66_lo2[target_width] = '\0';
        q66_count2[target_width] = '\0';
        probe_start("sb2r");
        probe_str("f", name);
        probe_s32("y", y);
        probe_str("lx", q66_lo);
        probe_str("nx", q66_count);
        probe_str("ly", q66_lo2);
        probe_str("ny", q66_count2);
        probe_s32("gap", gaps);
        probe_end();
    }
    SelectObject(q66_mem, q66_mem_default);
    DeleteObject(q66_canvas_bitmap);
    q66_canvas_bitmap = NULL;
    SelectObject(q66_mem2, q66_mem2_default);
    DeleteObject(source);
}

static void q66_stretch_phase(void)
{
    static const int modes[2] = {COLORONCOLOR, BLACKONWHITE};
    DWORD index;
    DWORD mode;

    q66_phase("stretch");
    probe_start("sbmode");
    probe_s32("def", GetStretchBltMode(q66_mem));
    probe_end();
    for (mode = 0; mode < 2; mode++) {
        for (index = 0; index < sizeof(q66_stretches) / sizeof(q66_stretches[0]); index++) {
            q66_stretch_one(&q66_stretches[index], modes[mode]);
        }
        q66_stretch_two("x7y5to3x2", 7, 5, 3, 2, modes[mode]);
        q66_stretch_two("x5y3to12x7", 5, 3, 12, 7, modes[mode]);
    }
}

/* ---- program ------------------------------------------------------------------------ */

/* A child runs one case and ends; it never writes a verdict. */
static void q66_child(void)
{
    DWORD which;

    if (probe_has_argument(Q66_ARG_GRAY)) {
        which = probe_argument_hex(Q66_ARG_GRAY);
        q66_open_dcs();
        if (which < sizeof(q66_grays) / sizeof(q66_grays[0])) {
            q66_gray_case(&q66_grays[which]);
        }
        q66_close_dcs();
        ExitProcess(0);
    }
    if (probe_has_argument(Q66_ARG_TAB)) {
        which = probe_argument_hex(Q66_ARG_TAB);
        q66_open_dcs();
        if (which < sizeof(q66_tabs) / sizeof(q66_tabs[0])) {
            q66_tab_case(q66_tabs[which].name, NULL, &q66_tabs[which]);
        }
        q66_close_dcs();
        ExitProcess(0);
    }
}

void w95t_entry(void)
{
    probe_no_fault_box();
    probe_begin(Q66_ID);
    q66_child();
    probe_in_init(Q66_ID);
    probe_env("start");
    q66_open_dcs();

    q66_arc_phase();
    q66_polygon_phase();
    q66_gray_phase();
    q66_tab_phase();
    q66_stretch_phase();

    q66_close_dcs();
    probe_env("end");
    probe_finish();
}
