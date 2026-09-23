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
 * Which pixels GDI's pens, brushes, lines, rectangles and ellipses touch,
 * and what the object calls answer. The first paint draws small figures, one
 * per 24x24 cell of the client; the probe then reads every cell back through
 * GetPixel and writes each row's runs of ink. Two later paints draw G01LINE's
 * cross and G03ELPS's ellipse at the size those programs use, and are read
 * back the same way. Between paints, with a window DC, it records the DC's
 * defaults and the return values of SelectObject, DeleteObject, MoveToEx,
 * SetBkMode and SetTextColor, including the awkward cases: deleting a stock
 * object, a selected object, NULL and a deleted handle.
 */

#include "PROBE.H"

#define Q14_SCREEN_W 640
#define Q14_SCREEN_H 480
#define Q14_CELL 24
#define Q14_COLUMNS 12
#define Q14_RUNS_CAP 72

/* The window at 40,40 320x240 has a 312x213 client, as in the G programs. */
#define Q14_CLIENT_W 312
#define Q14_CLIENT_H 213

#define Q14_LINE 1
#define Q14_RECT 2
#define Q14_ELLIPSE 3
#define Q14_TEXT 4

/* Pens: 0 BLACK_PEN (stock), -1 NULL_PEN, n > 0 a PS_SOLID black pen n wide. */
#define Q14_NULL_PEN (-1)
/* Brushes: a stock object index, or Q14_SOLID for CreateSolidBrush(black). */
#define Q14_SOLID 100

typedef struct Q14Figure
{
    const char *name;
    int kind;
    int left;
    int top;
    int right;
    int bottom;
    int pen;
    int brush;
} Q14Figure;

/* Coordinates are relative to the figure's cell. */
static const Q14Figure q14_figures[] = {
    {"l_h", Q14_LINE, 2, 2, 14, 2, 0, WHITE_BRUSH},
    {"l_hr", Q14_LINE, 14, 4, 2, 4, 0, WHITE_BRUSH},
    {"l_v", Q14_LINE, 2, 2, 2, 14, 0, WHITE_BRUSH},
    {"l_vr", Q14_LINE, 4, 14, 4, 2, 0, WHITE_BRUSH},
    {"l_d", Q14_LINE, 2, 2, 12, 12, 0, WHITE_BRUSH},
    {"l_dr", Q14_LINE, 12, 12, 2, 2, 0, WHITE_BRUSH},
    {"l_ad", Q14_LINE, 12, 2, 2, 12, 0, WHITE_BRUSH},
    {"l_adr", Q14_LINE, 2, 12, 12, 2, 0, WHITE_BRUSH},
    {"l_half", Q14_LINE, 2, 2, 14, 7, 0, WHITE_BRUSH},
    {"l_halfr", Q14_LINE, 14, 7, 2, 2, 0, WHITE_BRUSH},
    {"l_steep", Q14_LINE, 2, 2, 7, 14, 0, WHITE_BRUSH},
    {"l_steepr", Q14_LINE, 7, 14, 2, 2, 0, WHITE_BRUSH},
    {"l_up", Q14_LINE, 2, 14, 15, 9, 0, WHITE_BRUSH},
    {"l_upr", Q14_LINE, 15, 9, 2, 14, 0, WHITE_BRUSH},
    {"l_back", Q14_LINE, 14, 2, 2, 7, 0, WHITE_BRUSH},
    {"l_backr", Q14_LINE, 2, 7, 14, 2, 0, WHITE_BRUSH},
    {"l_odd", Q14_LINE, 2, 2, 15, 6, 0, WHITE_BRUSH},
    {"l_oddr", Q14_LINE, 15, 6, 2, 2, 0, WHITE_BRUSH},
    {"l_zero", Q14_LINE, 5, 5, 5, 5, 0, WHITE_BRUSH},
    {"l_one", Q14_LINE, 5, 5, 6, 5, 0, WHITE_BRUSH},
    {"w1_h", Q14_LINE, 2, 8, 18, 8, 1, WHITE_BRUSH},
    {"w2_h", Q14_LINE, 2, 8, 18, 8, 2, WHITE_BRUSH},
    {"w3_h", Q14_LINE, 2, 8, 18, 8, 3, WHITE_BRUSH},
    {"w4_h", Q14_LINE, 2, 8, 18, 8, 4, WHITE_BRUSH},
    {"w5_h", Q14_LINE, 2, 8, 18, 8, 5, WHITE_BRUSH},
    {"w3_hr", Q14_LINE, 18, 8, 2, 8, 3, WHITE_BRUSH},
    {"w3_v", Q14_LINE, 8, 2, 8, 18, 3, WHITE_BRUSH},
    {"w3_d", Q14_LINE, 4, 4, 16, 16, 3, WHITE_BRUSH},
    {"w3_s", Q14_LINE, 6, 8, 7, 8, 3, WHITE_BRUSH},
    {"w3_zero", Q14_LINE, 8, 8, 8, 8, 3, WHITE_BRUSH},
    {"w4_zero", Q14_LINE, 8, 8, 8, 8, 4, WHITE_BRUSH},
    {"r_a", Q14_RECT, 2, 2, 12, 9, 0, WHITE_BRUSH},
    {"r_inv", Q14_RECT, 12, 9, 2, 2, 0, WHITE_BRUSH},
    {"r_1", Q14_RECT, 2, 2, 3, 3, 0, WHITE_BRUSH},
    {"r_2", Q14_RECT, 2, 2, 4, 4, 0, WHITE_BRUSH},
    {"r_3", Q14_RECT, 2, 2, 5, 5, 0, WHITE_BRUSH},
    {"r_fill", Q14_RECT, 2, 2, 12, 9, Q14_NULL_PEN, BLACK_BRUSH},
    {"r_fill1", Q14_RECT, 2, 2, 3, 3, Q14_NULL_PEN, BLACK_BRUSH},
    {"r_fill2", Q14_RECT, 2, 2, 4, 4, Q14_NULL_PEN, BLACK_BRUSH},
    {"r_gray", Q14_RECT, 2, 2, 12, 9, 0, GRAY_BRUSH},
    {"r_ltgray", Q14_RECT, 2, 2, 12, 9, Q14_NULL_PEN, LTGRAY_BRUSH},
    {"r_dkgray", Q14_RECT, 2, 2, 12, 9, Q14_NULL_PEN, DKGRAY_BRUSH},
    {"r_solid", Q14_RECT, 2, 2, 12, 9, 0, Q14_SOLID},
    {"r_nullbr", Q14_RECT, 2, 2, 12, 9, 0, NULL_BRUSH},
    {"r_w2", Q14_RECT, 4, 4, 16, 12, 2, WHITE_BRUSH},
    {"r_w3", Q14_RECT, 4, 4, 16, 12, 3, WHITE_BRUSH},
    {"r_w4", Q14_RECT, 4, 4, 16, 12, 4, WHITE_BRUSH},
    {"e_10", Q14_ELLIPSE, 2, 2, 12, 12, 0, WHITE_BRUSH},
    {"e_11", Q14_ELLIPSE, 2, 2, 13, 13, 0, WHITE_BRUSH},
    {"e_11x7", Q14_ELLIPSE, 2, 2, 13, 9, 0, WHITE_BRUSH},
    {"e_18x8", Q14_ELLIPSE, 2, 2, 20, 10, 0, WHITE_BRUSH},
    {"e_8x18", Q14_ELLIPSE, 2, 2, 10, 20, 0, WHITE_BRUSH},
    {"e_20", Q14_ELLIPSE, 1, 1, 21, 21, 0, WHITE_BRUSH},
    {"e_1", Q14_ELLIPSE, 2, 2, 3, 3, 0, WHITE_BRUSH},
    {"e_2", Q14_ELLIPSE, 2, 2, 4, 4, 0, WHITE_BRUSH},
    {"e_3", Q14_ELLIPSE, 2, 2, 5, 5, 0, WHITE_BRUSH},
    {"e_4", Q14_ELLIPSE, 2, 2, 6, 6, 0, WHITE_BRUSH},
    {"e_5", Q14_ELLIPSE, 2, 2, 7, 7, 0, WHITE_BRUSH},
    {"e_6", Q14_ELLIPSE, 2, 2, 8, 8, 0, WHITE_BRUSH},
    {"e_inv", Q14_ELLIPSE, 12, 12, 2, 2, 0, WHITE_BRUSH},
    {"e_fill", Q14_ELLIPSE, 2, 2, 12, 12, Q14_NULL_PEN, BLACK_BRUSH},
    {"e_fill5", Q14_ELLIPSE, 2, 2, 7, 7, Q14_NULL_PEN, BLACK_BRUSH},
    {"e_gray", Q14_ELLIPSE, 2, 2, 14, 12, 0, GRAY_BRUSH},
    {"e_w3", Q14_ELLIPSE, 3, 3, 19, 17, 3, WHITE_BRUSH},
    {"e_w2", Q14_ELLIPSE, 3, 3, 19, 17, 2, WHITE_BRUSH},
    {"t_opaque", Q14_TEXT, 2, 2, 0, 0, 0, OPAQUE},
    {"t_transp", Q14_TEXT, 2, 2, 0, 0, 0, TRANSPARENT},
};

#define Q14_FIGURES (sizeof(q14_figures) / sizeof(q14_figures[0]))

static HWND q14_window;
static int q14_stage;
static COLORREF q14_background;
static char q14_runs[Q14_RUNS_CAP + 24];
static DWORD q14_runs_len;

static DWORD q14_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q14_cell(DWORD index, int *x, int *y)
{
    *x = (int) (index % Q14_COLUMNS) * Q14_CELL;
    *y = (int) (index / Q14_COLUMNS) * Q14_CELL;
}

static const char *q14_object_name(HGDIOBJ object)
{
    static const char *const names[] = {
        "white_brush", "ltgray_brush", "gray_brush", "dkgray_brush", "black_brush", "null_brush",
        "white_pen",   "black_pen",    "null_pen",   "stock_9",      "oem_fixed",   "ansi_fixed",
        "ansi_var",    "system_font",  "device_font", "default_palette", "system_fixed",
    };
    int index;

    if (object == NULL) {
        return "null";
    }
    for (index = 0; index < (int) (sizeof(names) / sizeof(names[0])); index++) {
        if (index != 9 && object == GetStockObject(index)) {
            return names[index];
        }
    }
    return "other";
}

static void q14_put_char(char value)
{
    if (q14_runs_len < Q14_RUNS_CAP + 23) {
        q14_runs[q14_runs_len++] = value;
    }
    q14_runs[q14_runs_len] = '\0';
}

static void q14_put_decimal(DWORD value)
{
    char digits[10];
    int count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        q14_put_char(digits[--count]);
    }
}

static void q14_put_colour(COLORREF colour)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = 20; shift >= 0; shift -= 4) {
        q14_put_char(table[(colour >> shift) & 0xF]);
    }
}

static void q14_flush_runs(const char *name, int row)
{
    if (q14_runs_len == 0) {
        return;
    }
    probe_start("px");
    probe_str("fig", name);
    probe_u32("y", (DWORD) row);
    probe_str("r", q14_runs);
    probe_end();
    q14_runs_len = 0;
    q14_runs[0] = '\0';
}

/*
 * One line per inked row: runs "x+n" of black and "x+n:bbggrr" of any other
 * colour that is not the background, with x relative to @p origin_x. A row
 * with no ink writes nothing; a long row continues on another line.
 */
static void q14_dump(HDC dc, const char *name, int origin_x, int origin_y, int width, int height)
{
    int row;

    probe_start("fig");
    probe_str("name", name);
    probe_point("at", origin_x, origin_y);
    probe_point("size", width, height);
    probe_end();
    for (row = 0; row < height; row++) {
        int column = 0;

        while (column < width) {
            COLORREF colour = GetPixel(dc, origin_x + column, origin_y + row);
            int start = column;

            while (column < width && GetPixel(dc, origin_x + column, origin_y + row) == colour) {
                column++;
            }
            if (colour == q14_background) {
                continue;
            }
            if (q14_runs_len > Q14_RUNS_CAP - 20) {
                q14_flush_runs(name, row);
            }
            if (q14_runs_len != 0) {
                q14_put_char(',');
            }
            q14_put_decimal((DWORD) start);
            q14_put_char('+');
            q14_put_decimal((DWORD) (column - start));
            if (colour != RGB(0, 0, 0)) {
                q14_put_char(':');
                q14_put_colour(colour);
            }
        }
        q14_flush_runs(name, row);
    }
}

static HPEN q14_make_pen(int pen)
{
    if (pen == 0) {
        return (HPEN) GetStockObject(BLACK_PEN);
    }
    if (pen == Q14_NULL_PEN) {
        return (HPEN) GetStockObject(NULL_PEN);
    }
    return CreatePen(PS_SOLID, pen, RGB(0, 0, 0));
}

static HBRUSH q14_make_brush(int brush)
{
    if (brush == Q14_SOLID) {
        return CreateSolidBrush(RGB(0, 0, 0));
    }
    return (HBRUSH) GetStockObject(brush);
}

static void q14_draw_figure(HDC dc, const Q14Figure *figure, int x, int y)
{
    HPEN pen = q14_make_pen(figure->pen);
    HBRUSH brush = figure->kind == Q14_TEXT ? (HBRUSH) GetStockObject(BLACK_BRUSH)
                                            : q14_make_brush(figure->brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    HGDIOBJ old_brush = SelectObject(dc, brush);

    if (figure->kind == Q14_LINE) {
        MoveToEx(dc, x + figure->left, y + figure->top, NULL);
        LineTo(dc, x + figure->right, y + figure->bottom);
    } else if (figure->kind == Q14_RECT) {
        Rectangle(dc, x + figure->left, y + figure->top, x + figure->right, y + figure->bottom);
    } else if (figure->kind == Q14_ELLIPSE) {
        Ellipse(dc, x + figure->left, y + figure->top, x + figure->right, y + figure->bottom);
    } else {
        /* White "Ag" over a black cell, so the opaque box and the glyphs
         * both show. */
        SelectObject(dc, GetStockObject(NULL_PEN));
        Rectangle(dc, x, y, x + Q14_CELL + 1, y + Q14_CELL + 1);
        SetBkMode(dc, figure->brush);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutA(dc, x + figure->left, y + figure->top, "Ag", 2);
        SetTextColor(dc, RGB(0, 0, 0));
        SetBkMode(dc, OPAQUE);
    }
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    if (figure->pen > 0) {
        DeleteObject(pen);
    }
    if (figure->kind != Q14_TEXT && figure->brush == Q14_SOLID) {
        DeleteObject(brush);
    }
}

static void q14_draw_cells(HDC dc)
{
    DWORD index;

    for (index = 0; index < Q14_FIGURES; index++) {
        int x;
        int y;

        q14_cell(index, &x, &y);
        q14_draw_figure(dc, &q14_figures[index], x, y);
    }
}

static void q14_read_cells(void)
{
    HDC dc = GetDC(q14_window);
    DWORD index;

    q14_background = GetPixel(dc, Q14_CLIENT_W - 1, Q14_CLIENT_H - 1);
    probe_start("background");
    probe_hex("c", q14_background);
    probe_end();
    for (index = 0; index < Q14_FIGURES; index++) {
        int x;
        int y;

        q14_cell(index, &x, &y);
        q14_dump(dc, q14_figures[index].name, x, y, Q14_CELL, Q14_CELL);
    }
    ReleaseDC(q14_window, dc);
}

/* G01LINE's cross and G03ELPS's ellipse, as those programs draw them. */
static void q14_draw_large(HDC dc)
{
    if (q14_stage == 1) {
        MoveToEx(dc, 20, 20, NULL);
        LineTo(dc, Q14_CLIENT_W - 20, Q14_CLIENT_H - 20);
        MoveToEx(dc, Q14_CLIENT_W - 20, 20, NULL);
        LineTo(dc, 20, Q14_CLIENT_H - 20);
    } else {
        Ellipse(dc, 40, 40, Q14_CLIENT_W - 40, Q14_CLIENT_H - 40);
    }
}

static void q14_read_large(void)
{
    HDC dc = GetDC(q14_window);

    q14_dump(dc, q14_stage == 1 ? "g01_cross" : "g03_ellipse", 0, 0, Q14_CLIENT_W, Q14_CLIENT_H);
    ReleaseDC(q14_window, dc);
}

static void q14_report_object(const char *tag, HGDIOBJ object)
{
    probe_start(tag);
    probe_str("obj", q14_object_name(object));
    probe_end();
}

static void q14_report_result(const char *tag, DWORD value)
{
    probe_start(tag);
    probe_hex("ret", value);
    probe_hex("error", GetLastError());
    probe_end();
}

/* The defaults of a fresh DC, then the object calls' answers. */
static void q14_objects(HDC dc)
{
    POINT point;
    HPEN pen;
    HPEN other;
    HBRUSH brush;
    HGDIOBJ old;

    point.x = -1;
    point.y = -1;
    MoveToEx(dc, 5, 6, &point);
    probe_start("moveto");
    probe_point("prev", point.x, point.y);
    probe_end();
    LineTo(dc, 7, 8);
    MoveToEx(dc, 0, 0, &point);
    probe_start("lineto");
    probe_point("pos", point.x, point.y);
    probe_end();
    probe_start("moveto_null");
    probe_u32("ret", (DWORD) MoveToEx(dc, 1, 1, NULL));
    probe_end();

    probe_start("bkmode");
    probe_u32("first", (DWORD) SetBkMode(dc, TRANSPARENT));
    probe_u32("second", (DWORD) SetBkMode(dc, OPAQUE));
    SetLastError(0);
    probe_u32("bad", (DWORD) SetBkMode(dc, 7));
    probe_hex("error", GetLastError());
    probe_u32("after_bad", (DWORD) SetBkMode(dc, OPAQUE));
    probe_end();

    probe_start("textcolor");
    probe_hex("first", SetTextColor(dc, RGB(1, 2, 3)));
    probe_hex("second", SetTextColor(dc, RGB(0, 0, 0)));
    probe_end();

    pen = CreatePen(PS_SOLID, 3, RGB(0, 0, 0));
    other = CreatePen(PS_SOLID, 1, RGB(255, 0, 0));
    brush = CreateSolidBrush(RGB(0, 0, 0));
    probe_start("create");
    probe_set("pen", pen);
    probe_set("pen_red", other);
    probe_set("brush", brush);
    probe_u32("distinct", (DWORD) (pen != other && pen != (HPEN) brush));
    probe_set("pen_zero", CreatePen(PS_SOLID, 0, RGB(0, 0, 0)));
    probe_end();

    q14_report_object("dc_pen", SelectObject(dc, pen));
    q14_report_object("dc_brush", SelectObject(dc, brush));
    probe_start("reselect");
    probe_u32("same", (DWORD) (SelectObject(dc, pen) == (HGDIOBJ) pen));
    probe_end();

    SetLastError(0);
    q14_report_result("delete_selected", (DWORD) DeleteObject(pen));
    old = SelectObject(dc, GetStockObject(BLACK_PEN));
    probe_start("after_delete_selected");
    probe_u32("was_pen", (DWORD) (old == (HGDIOBJ) pen));
    probe_str("obj", q14_object_name(old));
    probe_end();
    SetLastError(0);
    q14_report_result("delete_again", (DWORD) DeleteObject(pen));
    SetLastError(0);
    q14_report_result("delete_unselected", (DWORD) DeleteObject(other));
    SetLastError(0);
    q14_report_result("delete_deleted", (DWORD) DeleteObject(other));
    SetLastError(0);
    q14_report_result("delete_stock", (DWORD) DeleteObject(GetStockObject(BLACK_PEN)));
    q14_report_object("stock_after_delete", GetStockObject(BLACK_PEN));
    SetLastError(0);
    q14_report_result("delete_null", (DWORD) DeleteObject(NULL));
    SetLastError(0);
    q14_report_result("select_null", (DWORD) SelectObject(dc, NULL));
    SetLastError(0);
    q14_report_result("select_deleted", (DWORD) SelectObject(dc, other));

    q14_report_object("brush_back", SelectObject(dc, GetStockObject(WHITE_BRUSH)));
    SetLastError(0);
    q14_report_result("delete_brush", (DWORD) DeleteObject(brush));
    SetLastError(0);
    q14_report_result("stock_bad", (DWORD) GetStockObject(99));
}

static void q14_step(void)
{
    if (q14_stage == 0) {
        q14_read_cells();
    } else {
        q14_read_large();
    }
    q14_stage++;
    if (q14_stage < 3) {
        probe_phase(q14_stage == 1 ? "cross" : "ellipse");
        InvalidateRect(q14_window, NULL, TRUE);
        return;
    }
    probe_phase("objects");
    {
        HDC dc = GetDC(q14_window);

        q14_objects(dc);
        ReleaseDC(q14_window, dc);
    }
    probe_phase("destroy");
    DestroyWindow(q14_window);
}

static LRESULT CALLBACK q14_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);

        if (q14_stage == 0) {
            q14_report_object("paint_pen", SelectObject(dc, GetStockObject(BLACK_PEN)));
            q14_report_object("paint_brush", SelectObject(dc, GetStockObject(WHITE_BRUSH)));
            q14_draw_cells(dc);
        } else {
            q14_draw_large(dc);
        }
        EndPaint(window, &paint);
        PostMessageA(window, PROBE_STEP, 0, 0);
        return 0;
    }
    if (message == PROBE_STEP) {
        q14_step();
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;
    RECT client;

    probe_begin("Q14GDI");
    /* Keep the pointer off the client, so GetPixel never meets it. */
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q14_absolute(630, Q14_SCREEN_W),
                q14_absolute(470, Q14_SCREEN_H), 0, 0);

    probe_zero(&window_class, sizeof(window_class));
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q14_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "W95T_Q14";
    probe_check(RegisterClassA(&window_class) != 0, "class");

    probe_phase("cells");
    q14_window = CreateWindowExA(0, "W95T_Q14", "Q14GDI", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                                 NULL, NULL, instance, NULL);
    probe_check(q14_window != NULL, "created");
    if (q14_window == NULL) {
        probe_finish();
    }
    GetClientRect(q14_window, &client);
    probe_check(client.right == Q14_CLIENT_W && client.bottom == Q14_CLIENT_H, "client");
    ShowWindow(q14_window, SW_SHOW);
    UpdateWindow(q14_window);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    probe_finish();
}
