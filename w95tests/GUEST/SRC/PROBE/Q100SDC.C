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
 * ScrollDC, which RICHED32 scrolls WordPad's text with, where no probe looked:
 * on a memory DC, on a window DC and on DCs with a clip region; with both
 * rectangles, either one or none (NULL is "the DC's whole reach" here, an
 * assumption), a scroll wider than its rectangle, negative and zero offsets, a
 * window origin, no update rectangle or region asked for, and part of the
 * window under another window.
 *
 * Each case starts from a coded picture of 80 by 60, pixel x,y being red 3x,
 * green 4y and blue 0x77, so every pixel read back says where it came from:
 *   sdc   the answer and lprcUpdate (seeded -1,-1,-1,-1);
 *   rgn   hrgnUpdate (type, box, count) and its rects, three a line;
 *   wupd  for a window DC, what is invalid afterwards (ScrollDC invalidates
 *         nothing here: is that so?);
 *   mv    how many pixels moved by the offset, stayed, or are neither, and
 *         the boxes of the first and the last;
 *   b     the moved pixels, rows of hex digits as Q100GDI writes them.
 * The window (80x60 at 400,320, no border, no background brush, painting
 * nothing) is above every other window; the one laid over it is grey.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define QS_ID "Q100SDC"
#define QS_W 80
#define QS_H 60
#define QS_WIN_X 400
#define QS_WIN_Y 320
#define QS_CLASS "W95T_Q100S"
#define QS_COVER_CLASS "W95T_Q100SO"
#define QS_REGION_DATA 16384
#define QS_HEX_MAX 24
#define QS_ROWS_LINE 10

/* Where a case scrolls: a memory DC or the window's. */
#define QS_MEM 0
#define QS_WIN 1

/* What else a case brings. */
#define QS_PLAIN 0
#define QS_NO_UPDATE 1
#define QS_ORIGIN 2
#define QS_CLIPPED 3
#define QS_COVERED 4

typedef struct QsCase
{
    const char *name;
    int where;
    int dx;
    int dy;
    int has_scroll;
    RECT scroll;
    int has_clip;
    RECT clip;
    int extra;
} QsCase;

typedef struct QsInfo
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[4];
} QsInfo;

static const QsCase qs_cases[] = {
    {"m_r", QS_MEM, 5, 3, 1, {10, 10, 50, 40}, 1, {10, 10, 50, 40}, QS_PLAIN},
    {"m_null", QS_MEM, 5, 3, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"m_ns", QS_MEM, 5, 3, 0, {0, 0, 0, 0}, 1, {10, 10, 50, 40}, QS_PLAIN},
    {"m_nc", QS_MEM, 5, 3, 1, {10, 10, 50, 40}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"m_big", QS_MEM, 60, 0, 1, {10, 10, 50, 40}, 1, {10, 10, 50, 40}, QS_PLAIN},
    {"m_bigy", QS_MEM, 0, 70, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"m_neg", QS_MEM, -7, -4, 1, {10, 10, 50, 40}, 1, {0, 0, 80, 60}, QS_PLAIN},
    {"m_cin", QS_MEM, 5, 3, 1, {0, 0, 80, 60}, 1, {20, 20, 40, 40}, QS_PLAIN},
    {"m_cx", QS_MEM, 5, 3, 1, {10, 10, 50, 40}, 1, {30, 0, 80, 60}, QS_PLAIN},
    {"m_noupd", QS_MEM, 5, 3, 1, {10, 10, 50, 40}, 1, {10, 10, 50, 40}, QS_NO_UPDATE},
    {"m_org", QS_MEM, 5, 3, 1, {10, 10, 50, 40}, 1, {10, 10, 50, 40}, QS_ORIGIN},
    {"m_clip", QS_MEM, 8, 0, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_CLIPPED},
    {"m_zero", QS_MEM, 0, 0, 1, {10, 10, 50, 40}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"m_diag", QS_MEM, -3, 5, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"w_r", QS_WIN, 5, 3, 1, {10, 10, 50, 40}, 1, {10, 10, 50, 40}, QS_PLAIN},
    {"w_null", QS_WIN, 5, 3, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"w_big", QS_WIN, 60, 0, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_PLAIN},
    {"w_org", QS_WIN, 5, 3, 1, {10, 10, 50, 40}, 1, {10, 10, 50, 40}, QS_ORIGIN},
    {"w_clip", QS_WIN, 8, 0, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_CLIPPED},
    {"w_cov", QS_WIN, -10, -8, 0, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, QS_COVERED},
    {"w_covr", QS_WIN, -10, -8, 1, {0, 0, 80, 60}, 1, {0, 0, 80, 60}, QS_COVERED},
};

static HINSTANCE qs_instance;
static HDC qs_screen;
static HDC qs_mem;
static HBITMAP qs_mem_default;
static HWND qs_win;
static HWND qs_cover;
static QsInfo qs_info;
static BYTE qs_coded[QS_W * 3 * QS_H];
static DWORD qs_px[QS_W * QS_H];
static BYTE qs_region_data[QS_REGION_DATA];
static int qs_dx;
static int qs_dy;
static char qs_values[QS_ROWS_LINE][QS_HEX_MAX + 2];
static char qs_previous[QS_HEX_MAX + 2];
static char qs_row_text[QS_HEX_MAX + 2];

static const char *const qs_keys[QS_ROWS_LINE] = {"0", "1", "2", "3", "4",
                                                  "5", "6", "7", "8", "9"};

/* ---- helpers ---------------------------------------------------------------------------- */

static void qs_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void qs_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void qs_copy(char *target, const char *source, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

static int qs_same_text(const char *one, const char *other)
{
    DWORD index;

    for (index = 0; one[index] != '\0' || other[index] != '\0'; index++) {
        if (one[index] != other[index]) {
            return 0;
        }
    }
    return 1;
}

/* The coded picture as a top-down 24-bit DIB, built once. */
static void qs_build_coded(void)
{
    long x;
    long y;

    probe_zero(&qs_info, sizeof(qs_info));
    qs_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qs_info.header.biWidth = QS_W;
    qs_info.header.biHeight = -QS_H;
    qs_info.header.biPlanes = 1;
    qs_info.header.biBitCount = 24;
    qs_info.header.biCompression = BI_RGB;
    for (y = 0; y < QS_H; y++) {
        for (x = 0; x < QS_W; x++) {
            BYTE *pixel = qs_coded + y * QS_W * 3 + x * 3;

            pixel[0] = 0x77;
            pixel[1] = (BYTE) (y * 4);
            pixel[2] = (BYTE) (x * 3);
        }
    }
}

static void qs_draw_coded(HDC dc)
{
    SetDIBitsToDevice(dc, 0, 0, QS_W, QS_H, 0, 0, 0, QS_H, qs_coded, (BITMAPINFO *) &qs_info,
                      DIB_RGB_COLORS);
}

/* 0 the pixel is where it was drawn, 1 it moved by the case's offset, 2 neither. */
static int qs_class(long index)
{
    DWORD pixel = qs_px[index];
    DWORD red = (pixel >> 16) & 0xFF;
    DWORD green = (pixel >> 8) & 0xFF;
    long x = index % QS_W;
    long y = index / QS_W;
    long from_x;
    long from_y;

    if ((pixel & 0xFF) != 0x77 || red % 3 != 0 || green % 4 != 0) {
        return 2;
    }
    from_x = (long) (red / 3);
    from_y = (long) (green / 4);
    if (from_x == x && from_y == y) {
        return 0;
    }
    if (from_x == x - qs_dx && from_y == y - qs_dy) {
        return 1;
    }
    return 2;
}

/* @p bitmap's pixels into qs_px; it must not be selected into a DC. */
static int qs_grab(HBITMAP bitmap)
{
    BITMAPINFOHEADER header;
    long index;
    int lines;

    for (index = 0; index < QS_W * QS_H; index++) {
        qs_px[index] = 0x00FF00FFUL;
    }
    probe_zero(&header, sizeof(header));
    header.biSize = sizeof(BITMAPINFOHEADER);
    header.biWidth = QS_W;
    header.biHeight = -QS_H;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    lines = GetDIBits(qs_screen, bitmap, 0, QS_H, qs_px, (BITMAPINFO *) &header, DIB_RGB_COLORS);
    for (index = 0; index < QS_W * QS_H; index++) {
        qs_px[index] &= 0x00FFFFFFUL;
    }
    return lines;
}

static void qs_region_lines(const char *name, HRGN region)
{
    static const char *const keys[3] = {"r0", "r1", "r2"};
    RGNDATA *data = (RGNDATA *) qs_region_data;
    RECT box;
    int type = -1;
    DWORD size = 0;
    DWORD count = 0;
    DWORD index;

    qs_set_rect(&box, 0, 0, 0, 0);
    if (region != NULL) {
        type = GetRgnBox(region, &box);
        size = GetRegionData(region, 0, NULL);
        if (size != 0 && size <= QS_REGION_DATA && GetRegionData(region, size, data) != 0) {
            count = data->rdh.nCount;
        }
    }
    probe_start("rgn");
    probe_str("f", name);
    probe_s32("type", type);
    probe_rect("box", &box);
    probe_u32("n", count);
    probe_end();
    for (index = 0; index < count && index < 30; index += 3) {
        const RECT *rects = (const RECT *) data->Buffer;
        DWORD column;

        probe_start("rects");
        probe_str("f", name);
        probe_u32("at", index);
        for (column = 0; column < 3 && index + column < count; column++) {
            probe_rect(keys[column], &rects[index + column]);
        }
        probe_end();
    }
}

static void qs_row_hex(long y, long left, long right, char *out)
{
    static const char digits[] = "0123456789ABCDEF";
    long count = (right - left + 3) / 4;
    long digit;

    for (digit = 0; digit < count; digit++) {
        DWORD nibble = 0;
        long bit;

        for (bit = 0; bit < 4; bit++) {
            long x = left + digit * 4 + bit;

            if (x < right && qs_class(y * QS_W + x) == 1) {
                nibble |= 8UL >> bit;
            }
        }
        out[digit] = digits[nibble];
    }
    out[count] = '\0';
}

static int qs_blank(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        if (text[index] != '0') {
            return 0;
        }
    }
    return 1;
}

/* The moved pixels' rows inside @p box, as many to a line as fit. */
static void qs_rows(const char *name, const RECT *box)
{
    long digits = (box->right - box->left + 3) / 4;
    long per_line = 87 / (digits + 4);
    long first = box->top;
    long used = 0;
    long y;
    int have_previous = 0;

    if (per_line > QS_ROWS_LINE) {
        per_line = QS_ROWS_LINE;
    }
    if (per_line < 1) {
        per_line = 1;
    }
    for (y = box->top; y < box->bottom; y++) {
        long key;

        qs_row_hex(y, box->left, box->right, qs_row_text);
        if (have_previous && qs_same_text(qs_row_text, qs_previous)) {
            qs_copy(qs_values[used], "-", sizeof(qs_values[used]));
        } else if (qs_blank(qs_row_text)) {
            qs_copy(qs_values[used], "0", sizeof(qs_values[used]));
        } else {
            qs_copy(qs_values[used], qs_row_text, sizeof(qs_values[used]));
        }
        qs_copy(qs_previous, qs_row_text, sizeof(qs_previous));
        have_previous = 1;
        used++;
        if (used < per_line && y + 1 < box->bottom) {
            continue;
        }
        probe_start("b");
        probe_str("f", name);
        probe_s32("x", box->left);
        probe_s32("y", first);
        for (key = 0; key < used; key++) {
            probe_str(qs_keys[key], qs_values[key]);
        }
        probe_end();
        first = y + 1;
        used = 0;
    }
}

static void qs_grow(RECT *box, long x, long y)
{
    if (x < box->left) {
        box->left = x;
    }
    if (y < box->top) {
        box->top = y;
    }
    if (x + 1 > box->right) {
        box->right = x + 1;
    }
    if (y + 1 > box->bottom) {
        box->bottom = y + 1;
    }
}

/* What moved, what stayed and what is neither, then the moved pixels' rows. */
static void qs_moves(const char *name, int lines)
{
    RECT moved;
    RECT other;
    DWORD counts[3];
    long index;

    counts[0] = counts[1] = counts[2] = 0;
    qs_set_rect(&moved, QS_W, QS_H, 0, 0);
    qs_set_rect(&other, QS_W, QS_H, 0, 0);
    for (index = 0; index < QS_W * QS_H; index++) {
        int kind = qs_class(index);

        counts[kind]++;
        if (kind == 1) {
            qs_grow(&moved, index % QS_W, index / QS_W);
        } else if (kind == 2) {
            qs_grow(&other, index % QS_W, index / QS_W);
        }
    }
    if (counts[1] == 0) {
        qs_set_rect(&moved, 0, 0, 0, 0);
    }
    if (counts[2] == 0) {
        qs_set_rect(&other, 0, 0, 0, 0);
    }
    probe_start("mv");
    probe_str("f", name);
    probe_s32("rd", lines);
    probe_u32("mv", counts[1]);
    probe_u32("st", counts[0]);
    probe_u32("ot", counts[2]);
    probe_rect("mbox", &moved);
    probe_rect("obox", &other);
    probe_end();
    if (counts[1] != 0 && (qs_dx != 0 || qs_dy != 0)) {
        qs_rows(name, &moved);
    }
}

/* ---- the windows ---------------------------------------------------------------------------- */

static LRESULT CALLBACK qs_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;

    if (message == WM_ERASEBKGND) {
        return 1;
    }
    if (message == WM_PAINT) {
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void qs_register(const char *name, HBRUSH background)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qs_window_proc;
    wc.hInstance = qs_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = background;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}


/* A window case's precondition: the window up, where it was put, and in front at its middle
 * (top 1, or 2 when a child of it is). */
static void qs_window_line(const char *name, HWND window)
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

/* ---- the cases ------------------------------------------------------------------------------- */

static void qs_case(const QsCase *spec)
{
    HBITMAP canvas = CreateCompatibleBitmap(qs_screen, QS_W, QS_H);
    HRGN update = CreateRectRgn(0, 0, 0, 0);
    HRGN pending = CreateRectRgn(0, 0, 0, 0);
    HRGN clip;
    HRGN second;
    HDC dc;
    RECT rect;
    RECT invalid;
    BOOL answer;
    BOOL has;
    int lines;

    SelectObject(qs_mem, canvas);
    if (spec->where == QS_WIN) {
        if (spec->extra == QS_COVERED) {
            POINT overlap;
            HWND front;

            ShowWindow(qs_cover, SW_SHOWNOACTIVATE);
            UpdateWindow(qs_cover);
            qs_pump();
            overlap.x = QS_WIN_X + 70;
            overlap.y = QS_WIN_Y + 50;
            front = WindowFromPoint(overlap);
            probe_start("cov");
            probe_str("f", spec->name);
            probe_u32("vis", IsWindowVisible(qs_cover) != 0);
            probe_u32("top", front == qs_cover);
            probe_end();
        }
        qs_pump();
        dc = GetDC(qs_win);
        qs_draw_coded(dc);
        ValidateRect(qs_win, NULL);
    } else {
        dc = qs_mem;
        qs_draw_coded(dc);
    }
    if (spec->extra == QS_ORIGIN) {
        SetWindowOrgEx(dc, 10, 5, NULL);
    }
    if (spec->extra == QS_CLIPPED) {
        clip = CreateRectRgn(0, 0, 30, 60);
        second = CreateRectRgn(50, 0, 80, 60);
        CombineRgn(clip, clip, second, RGN_OR);
        SelectClipRgn(dc, clip);
        DeleteObject(second);
        DeleteObject(clip);
    }
    qs_set_rect(&rect, -1, -1, -1, -1);
    qs_dx = spec->dx;
    qs_dy = spec->dy;
    answer = ScrollDC(dc, spec->dx, spec->dy, spec->has_scroll ? &spec->scroll : NULL,
                      spec->has_clip ? &spec->clip : NULL,
                      spec->extra == QS_NO_UPDATE ? NULL : update,
                      spec->extra == QS_NO_UPDATE ? NULL : &rect);
    SetWindowOrgEx(dc, 0, 0, NULL);
    SelectClipRgn(dc, NULL);
    probe_start("sdc");
    probe_str("f", spec->name);
    probe_s32("r", (long) answer);
    probe_point("d", spec->dx, spec->dy);
    probe_rect("upd", &rect);
    probe_end();
    if (spec->extra != QS_NO_UPDATE) {
        qs_region_lines(spec->name, update);
    }
    if (spec->where == QS_WIN) {
        ReleaseDC(qs_win, dc);
        qs_set_rect(&invalid, 0, 0, 0, 0);
        has = GetUpdateRect(qs_win, &invalid, FALSE);
        probe_start("wupd");
        probe_str("f", spec->name);
        probe_u32("has", (DWORD) has);
        probe_rect("rect", &invalid);
        probe_s32("type", GetUpdateRgn(qs_win, pending, FALSE));
        probe_end();
        if (has) {
            qs_region_lines("pending", pending);
        }
        dc = GetDC(qs_win);
        BitBlt(qs_mem, 0, 0, QS_W, QS_H, dc, 0, 0, SRCCOPY);
        ReleaseDC(qs_win, dc);
        ValidateRect(qs_win, NULL);
        if (spec->extra == QS_COVERED) {
            ShowWindow(qs_cover, SW_HIDE);
            qs_pump();
        }
    }
    SelectObject(qs_mem, qs_mem_default);
    lines = qs_grab(canvas);
    qs_moves(spec->name, lines);
    DeleteObject(canvas);
    DeleteObject(update);
    DeleteObject(pending);
}

void w95t_entry(void)
{
    DWORD started;
    DWORD index;

    probe_no_fault_box();
    probe_begin(QS_ID);
    probe_in_init(QS_ID);
    started = GetTickCount();
    qs_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    qs_screen = GetDC(NULL);
    qs_mem = CreateCompatibleDC(qs_screen);
    qs_mem_default = (HBITMAP) GetCurrentObject(qs_mem, OBJ_BITMAP);
    qs_build_coded();
    qs_register(QS_CLASS, NULL);
    qs_register(QS_COVER_CLASS, (HBRUSH) GetStockObject(GRAY_BRUSH));
    qs_win = CreateWindowExA(WS_EX_TOPMOST, QS_CLASS, "", WS_POPUP | WS_VISIBLE, QS_WIN_X,
                             QS_WIN_Y, QS_W, QS_H, NULL, NULL, qs_instance, NULL);
    qs_cover = CreateWindowExA(WS_EX_TOPMOST, QS_COVER_CLASS, "", WS_POPUP, QS_WIN_X + 60,
                               QS_WIN_Y + 40, 40, 40, NULL, NULL, qs_instance, NULL);
    UpdateWindow(qs_win);
    qs_pump();
    qs_window_line("w", qs_win);

    for (index = 0; index < sizeof(qs_cases) / sizeof(qs_cases[0]); index++) {
        if (GetTickCount() - started > 30000) {
            probe_start("late");
            probe_str("at", qs_cases[index].name);
            probe_end();
            break;
        }
        qs_case(&qs_cases[index]);
    }

    DestroyWindow(qs_cover);
    DestroyWindow(qs_win);
    qs_pump();
    DeleteDC(qs_mem);
    ReleaseDC(NULL, qs_screen);
    probe_env("end");
    probe_finish();
}
