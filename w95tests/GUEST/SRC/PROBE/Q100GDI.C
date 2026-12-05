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
 * The drawing calls Paint and MFC brought in, where no earlier probe looked:
 * Q52BMP2 drew one RoundRect and Q66GDI one star, and every other rule for
 * them was written from the SDK. Four entries, chosen by a word:
 *
 *   Q100GDI /glines SetROP2's sixteen mixes on a line, inside a Rectangle and
 *            under FillRect, over eight colours; R2_XORPEN and R2_NOT where a
 *            stroke meets itself (joints, corners, wide pens, a fill under its
 *            border); the mixes on a monochrome bitmap, on an 8-bit DIB section
 *            (by index or by colour?) and on the screen; Polyline, PolylineTo,
 *            PolyBezier and PolyBezierTo with 0 to 8192 points; twelve Bezier
 *            curves; SetArcDirection's answers and Arc drawn clockwise.
 *   Q100GSHP /gshapes RoundRect with eighteen boxes and corners, outline and
 *            inside apart; ExtCreatePen's answers and GetObjectA for cosmetic
 *            and geometric styles; each end cap and join drawn straight and
 *            through a path, wide pens from both calls, PS_INSIDEFRAME;
 *            CreatePolygonRgn's rectangles in both fill modes against
 *            Polygon's pixels, Q66GDI's star among them, bad fill modes and
 *            counts up to 8192; ExtFloodFill's two kinds on 1-, 4-, 8- and
 *            24-bit surfaces, a diamond of diagonal lines (four or eight
 *            neighbours?), a mix, a hatch and a clip.
 *   Q100GCLP /gclips  ExtSelectClipRgn's modes from no clip and from one, with
 *            no region and bad modes, on a memory DC and a window DC;
 *            SelectClipPath with no path, an open one and closed ones, and
 *            PathToRegion; ScaleViewportExtEx and ScaleWindowExtEx under
 *            MM_TEXT and MM_ANISOTROPIC; StretchBlt of a DC onto itself
 *            mirrored, turned, grown and shrunk (Paint's Flip).
 *   Q100GBAD /gbad    what GDI32 cannot read or 16-bit GDI may not take, each in
 *            a child of its own ("/gbad /gkid N"), for the throwaway copy T2
 *            only, as a child stuck in 16-bit GDI would hold the machine: null
 *            and unreadable points and brushes, a brush given as a region,
 *            point counts at and past the 64 KB a 16-bit pointer reaches and
 *            the 16-bit count, zero denominators, a zero window extent and a
 *            break count of 0 (divisions?), GetCharABCWidthsA from C to A.
 *
 * Pictures are read with GetDIBits at 32 bits and written as
 *   pic   the call's answer, how many pixels the rule picks (not the
 *         background, or one colour, or changed by the call), their box and
 *         a CRC of every pixel of the canvas, 0x00RRGGBB, top row first;
 *   cols  the first four colours in reading order, RRGGBB*count, and the
 *         count of the rest;
 *   b     the picked pixels of the box's rows: hex digits from the box's left
 *         column, the leftmost pixel in the top bit, keys counting rows from
 *         y; "0" is a row with none, "-" a row the same as the one before.
 * Regions are "rgn" (type, box, size, count) and "rects" lines, as Q36RGN's.
 * Nothing here needs input; every case announces nothing until it has drawn,
 * and the last error is read right after each call.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define QG_ID_LINES "Q100GDI"
#define QG_ID_SHAPES "Q100GSHP"
#define QG_ID_CLIPS "Q100GCLP"
#define QG_ID_BAD "Q100GBAD"

/* probe_has_argument matches substrings: no word here is part of another. */
#define QG_WORD_LINES "/glines"
#define QG_WORD_SHAPES "/gshapes"
#define QG_WORD_CLIPS "/gclips"
#define QG_WORD_BAD "/gbad"
#define QG_WORD_KID "/gkid"

#define QG_CLASS "W95T_Q100G"
#define QG_SENTINEL 0x6464UL
#define QG_KID_CODE 0x64000000UL
#define QG_KID_WAIT_MS 3000
#define QG_LATE_MS 30000

#define QG_WHITE RGB(255, 255, 255)
#define QG_BLACK RGB(0, 0, 0)
#define QG_RED RGB(255, 0, 0)
#define QG_NEAR_RED RGB(254, 0, 0)
#define QG_BLUE RGB(0, 0, 255)
#define QG_PEN_COLOUR RGB(0x5A, 0xC3, 0x0F)
#define QG_BRUSH_COLOUR RGB(0x24, 0x81, 0xE6)

/* The serpentine every count case draws along: 128 points a row. */
#define QG_SERP 128
#define QG_POINTS 65540
#define QG_PIXELS (128 * 520)
#define QG_BEFORE 4096
#define QG_HEX_MAX 24
#define QG_ROWS_LINE 10
#define QG_REGION_DATA 65536

/* What a picture's pixels are picked by. */
#define QG_NOT 0
#define QG_IS 1
#define QG_CHANGED 2

/* The window cases' popup, on top of the console and Program Manager's icon. */
#define QG_WIN_X 360
#define QG_WIN_Y 300

typedef BOOL(WINAPI *QgPathCall)(HDC dc);
typedef HRGN(WINAPI *QgPathToRegion)(HDC dc);
typedef int(WINAPI *QgGetArcDirection)(HDC dc);

typedef struct QgInfo
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[256];
} QgInfo;

typedef struct QgPenBuffer
{
    EXTLOGPEN pen;
    DWORD more[15];
} QgPenBuffer;

typedef struct QgCurve
{
    const char *name;
    DWORD count;
    POINT points[7];
} QgCurve;

typedef struct QgArc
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
} QgArc;

typedef struct QgRound
{
    const char *name;
    int left;
    int top;
    int right;
    int bottom;
    int width;
    int height;
} QgRound;

typedef struct QgPen
{
    const char *name;
    DWORD style;
    DWORD width;
    UINT brush_style;
    LONG hatch;
    DWORD entries;
} QgPen;

typedef struct QgPolygon
{
    const char *name;
    const POINT *points;
    int count;
} QgPolygon;

typedef struct QgFlood
{
    const char *name;
    int x;
    int y;
    COLORREF colour;
    UINT kind;
    int extra;
} QgFlood;

typedef struct QgClipCase
{
    const char *name;
    int start;
    int region;
    int mode;
} QgClipCase;

typedef struct QgFlip
{
    const char *name;
    int dest_x;
    int dest_y;
    int dest_w;
    int dest_h;
    int src_x;
    int src_y;
    int src_w;
    int src_h;
    int mode;
    int other;
} QgFlip;

typedef struct QgBad
{
    const char *name;
    int what;
    long count;
} QgBad;

/* ---- state ------------------------------------------------------------------------------ */

static const char *qg_id;
static HINSTANCE qg_instance;
static HDC qg_screen;
static HDC qg_mem;
static HDC qg_mem2;
static HBITMAP qg_mem_default;
static HBITMAP qg_mem2_default;
static HBITMAP qg_bitmap;
static long qg_w;
static long qg_h;
static DWORD qg_started;
static int qg_late_said;
static int qg_kind;
static DWORD qg_key;
static HWND qg_win;
static QgInfo qg_info;
static QgPenBuffer qg_elp;
static DWORD qg_px[QG_PIXELS];
static DWORD qg_before[QG_BEFORE];
static POINT qg_points[QG_POINTS];
static BYTE qg_region_data[QG_REGION_DATA];
static char qg_values[QG_ROWS_LINE][QG_HEX_MAX + 2];
static char qg_previous[QG_HEX_MAX + 2];
static char qg_row_text[QG_HEX_MAX + 2];
static char qg_name[16];

static const char *const qg_keys[QG_ROWS_LINE] = {"0", "1", "2", "3", "4",
                                                  "5", "6", "7", "8", "9"};

/* ---- helpers ---------------------------------------------------------------------------- */

static FARPROC qg_proc_of(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);

    return handle != NULL ? GetProcAddress(handle, name) : NULL;
}

static void qg_arm(void)
{
    SetLastError(QG_SENTINEL);
}

/* The last error as a key, or "kept" when the call left the sentinel. */
static void qg_error(DWORD error)
{
    if (error == QG_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void qg_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void qg_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Past the entry's 30 s, one line and nothing more. */
static int qg_late(const char *at)
{
    if (GetTickCount() - qg_started < QG_LATE_MS) {
        return 0;
    }
    if (!qg_late_said) {
        probe_start("late");
        probe_str("at", at);
        probe_end();
        qg_late_said = 1;
    }
    return 1;
}

static void qg_copy(char *target, const char *source, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

/* @p first then @p second, cut to fit qg_name. */
static const char *qg_join(const char *first, const char *second)
{
    DWORD used = 0;
    DWORD index;

    for (index = 0; first[index] != '\0' && used + 1 < sizeof(qg_name); index++) {
        qg_name[used++] = first[index];
    }
    for (index = 0; second[index] != '\0' && used + 1 < sizeof(qg_name); index++) {
        qg_name[used++] = second[index];
    }
    qg_name[used] = '\0';
    return qg_name;
}

/* @p first, @p second and @p third, cut to fit qg_name. */
static const char *qg_join3(const char *first, const char *second, const char *third)
{
    const char *parts[3];
    DWORD used = 0;
    DWORD part;

    parts[0] = first;
    parts[1] = second;
    parts[2] = third;
    for (part = 0; part < 3; part++) {
        DWORD index;

        for (index = 0; parts[part][index] != '\0' && used + 1 < sizeof(qg_name); index++) {
            qg_name[used++] = parts[part][index];
        }
    }
    qg_name[used] = '\0';
    return qg_name;
}

static int qg_same_text(const char *one, const char *other)
{
    DWORD index;

    for (index = 0; one[index] != '\0' || other[index] != '\0'; index++) {
        if (one[index] != other[index]) {
            return 0;
        }
    }
    return 1;
}

static DWORD qg_rgb(COLORREF colour)
{
    return ((DWORD) GetRValue(colour) << 16) | ((DWORD) GetGValue(colour) << 8) |
           (DWORD) GetBValue(colour);
}

/* Six hex digits, RRGGBB, at @p out (no terminator). */
static void qg_hex6(char *out, DWORD rgb)
{
    static const char digits[] = "0123456789ABCDEF";
    int index;

    for (index = 0; index < 6; index++) {
        out[index] = digits[(rgb >> (20 - 4 * index)) & 0xF];
    }
}

/* "RRGGBB*count" into @p out. */
static void qg_colour_count(char *out, DWORD rgb, DWORD count)
{
    char digits[12];
    int used = 0;
    int length = 7;

    qg_hex6(out, rgb);
    out[6] = '*';
    if (count == 0) {
        digits[used++] = '0';
    }
    while (count != 0 && used < 11) {
        digits[used++] = (char) ('0' + count % 10);
        count /= 10;
    }
    while (used > 0) {
        out[length++] = digits[--used];
    }
    out[length] = '\0';
}

static void qg_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void qg_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;

    qg_set_rect(&rect, left, top, right, bottom);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void qg_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* ---- canvases and pictures ----------------------------------------------------------------- */

/* @p bitmap in qg_mem, filled with @p background: the black pen, no brush,
 * R2_COPYPEN, ALTERNATE, no clip, both origins at 0,0. */
static void qg_canvas_with(HBITMAP bitmap, long width, long height, COLORREF background)
{
    qg_bitmap = bitmap;
    qg_w = width;
    qg_h = height;
    SelectObject(qg_mem, bitmap);
    SelectClipRgn(qg_mem, NULL);
    SetWindowOrgEx(qg_mem, 0, 0, NULL);
    SetViewportOrgEx(qg_mem, 0, 0, NULL);
    qg_fill(qg_mem, 0, 0, width, height, background);
    SelectObject(qg_mem, GetStockObject(BLACK_PEN));
    SelectObject(qg_mem, GetStockObject(NULL_BRUSH));
    SetROP2(qg_mem, R2_COPYPEN);
    SetPolyFillMode(qg_mem, ALTERNATE);
    SetBkMode(qg_mem, TRANSPARENT);
    SetBkColor(qg_mem, QG_WHITE);
    SetTextColor(qg_mem, QG_BLACK);
    MoveToEx(qg_mem, 0, 0, NULL);
}

static void qg_canvas(long width, long height, COLORREF background)
{
    qg_canvas_with(CreateCompatibleBitmap(qg_screen, width, height), width, height, background);
}

static void qg_canvas_end(void)
{
    SelectClipRgn(qg_mem, NULL);
    SetROP2(qg_mem, R2_COPYPEN);
    SelectObject(qg_mem, GetStockObject(BLACK_PEN));
    SelectObject(qg_mem, GetStockObject(WHITE_BRUSH));
    SelectObject(qg_mem, qg_mem_default);
    if (qg_bitmap != NULL) {
        DeleteObject(qg_bitmap);
    }
    qg_bitmap = NULL;
}

/* The canvas into qg_px, 0x00RRGGBB, top row first; a short read says so. */
static void qg_read(void)
{
    long total = qg_w * qg_h;
    long index;
    int lines;

    for (index = 0; index < total; index++) {
        qg_px[index] = 0x00FF00FFUL;
    }
    SelectObject(qg_mem, qg_mem_default);
    probe_zero(&qg_info.header, sizeof(qg_info.header));
    qg_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qg_info.header.biWidth = qg_w;
    qg_info.header.biHeight = -qg_h;
    qg_info.header.biPlanes = 1;
    qg_info.header.biBitCount = 32;
    qg_info.header.biCompression = BI_RGB;
    lines = GetDIBits(qg_screen, qg_bitmap, 0, (UINT) qg_h, qg_px, (BITMAPINFO *) &qg_info,
                      DIB_RGB_COLORS);
    SelectObject(qg_mem, qg_bitmap);
    for (index = 0; index < total; index++) {
        qg_px[index] &= 0x00FFFFFFUL;
    }
    if (lines != qg_h) {
        probe_start("rd");
        probe_s32("lines", lines);
        probe_s32("h", qg_h);
        probe_end();
    }
}

static void qg_snapshot(void)
{
    long total = qg_w * qg_h;
    long index;

    for (index = 0; index < total && index < QG_BEFORE; index++) {
        qg_before[index] = qg_px[index];
    }
}

static int qg_pick(long index)
{
    if (qg_kind == QG_CHANGED) {
        return index < QG_BEFORE && qg_px[index] != qg_before[index];
    }
    if (qg_kind == QG_IS) {
        return qg_px[index] == qg_key;
    }
    return qg_px[index] != qg_key;
}

static DWORD qg_crc(void)
{
    return probe_crc32(0, qg_px, (DWORD) (qg_w * qg_h) * sizeof(DWORD));
}

/* The first four colours in reading order and how many pixels hold each. */
static void qg_colours(const char *name)
{
    static const char *const keys[4] = {"c0", "c1", "c2", "c3"};
    DWORD colour[4];
    DWORD count[4];
    DWORD used = 0;
    DWORD rest = 0;
    long total = qg_w * qg_h;
    long index;
    DWORD slot;
    char text[24];

    for (index = 0; index < total; index++) {
        for (slot = 0; slot < used; slot++) {
            if (colour[slot] == qg_px[index]) {
                break;
            }
        }
        if (slot < used) {
            count[slot]++;
        } else if (used < 4) {
            colour[used] = qg_px[index];
            count[used] = 1;
            used++;
        } else {
            rest++;
        }
    }
    probe_start("cols");
    probe_str("f", name);
    for (slot = 0; slot < used; slot++) {
        qg_colour_count(text, colour[slot], count[slot]);
        probe_str(keys[slot], text);
    }
    probe_u32("rest", rest);
    probe_end();
}

static void qg_row_hex(long y, long left, long right, char *out)
{
    static const char digits[] = "0123456789ABCDEF";
    long count = (right - left + 3) / 4;
    long digit;

    for (digit = 0; digit < count; digit++) {
        DWORD nibble = 0;
        long bit;

        for (bit = 0; bit < 4; bit++) {
            long x = left + digit * 4 + bit;

            if (x < right && qg_pick(y * qg_w + x)) {
                nibble |= 8UL >> bit;
            }
        }
        out[digit] = digits[nibble];
    }
    out[count] = '\0';
}

static int qg_blank(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        if (text[index] != '0') {
            return 0;
        }
    }
    return 1;
}

/* The box's rows, as many to a line as fit in 120 characters. */
static void qg_rows(const char *name, const RECT *box)
{
    long right = box->right - box->left > QG_HEX_MAX * 4 ? box->left + QG_HEX_MAX * 4 : box->right;
    long digits = (right - box->left + 3) / 4;
    long per_line = 87 / (digits + 4);
    long first = box->top;
    long used = 0;
    long y;
    int have_previous = 0;

    if (per_line > QG_ROWS_LINE) {
        per_line = QG_ROWS_LINE;
    }
    if (per_line < 1) {
        per_line = 1;
    }
    for (y = box->top; y < box->bottom; y++) {
        long key;

        qg_row_hex(y, box->left, right, qg_row_text);
        if (have_previous && qg_same_text(qg_row_text, qg_previous)) {
            qg_copy(qg_values[used], "-", sizeof(qg_values[used]));
        } else if (qg_blank(qg_row_text)) {
            qg_copy(qg_values[used], "0", sizeof(qg_values[used]));
        } else {
            qg_copy(qg_values[used], qg_row_text, sizeof(qg_values[used]));
        }
        qg_copy(qg_previous, qg_row_text, sizeof(qg_previous));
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
            probe_str(qg_keys[key], qg_values[key]);
        }
        probe_end();
        first = y + 1;
        used = 0;
    }
}

/* One picture of the canvas just read: pic, cols and its rows. */
static void qg_pic(const char *name, long answer, int kind, COLORREF colour)
{
    RECT box;
    DWORD count = 0;
    long x;
    long y;

    qg_kind = kind;
    qg_key = qg_rgb(colour);
    qg_set_rect(&box, qg_w, qg_h, 0, 0);
    for (y = 0; y < qg_h; y++) {
        for (x = 0; x < qg_w; x++) {
            if (!qg_pick(y * qg_w + x)) {
                continue;
            }
            count++;
            if (x < box.left) {
                box.left = x;
            }
            if (y < box.top) {
                box.top = y;
            }
            if (x + 1 > box.right) {
                box.right = x + 1;
            }
            if (y + 1 > box.bottom) {
                box.bottom = y + 1;
            }
        }
    }
    if (count == 0) {
        qg_set_rect(&box, 0, 0, 0, 0);
    }
    probe_start("pic");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("n", count);
    probe_rect("box", &box);
    probe_hex("crc", qg_crc());
    probe_end();
    qg_colours(name);
    if (count != 0) {
        qg_rows(name, &box);
    }
}

/* A region as "rgn" and "rects" lines, three rectangles a line. */
static void qg_region_lines(const char *name, HRGN region)
{
    static const char *const keys[3] = {"r0", "r1", "r2"};
    RGNDATA *data = (RGNDATA *) qg_region_data;
    RECT box;
    int type = -1;
    DWORD size = 0;
    DWORD count = 0;
    DWORD area = 0;
    DWORD index;

    qg_set_rect(&box, 0, 0, 0, 0);
    if (region != NULL) {
        type = GetRgnBox(region, &box);
        size = GetRegionData(region, 0, NULL);
        if (size != 0 && size <= QG_REGION_DATA && GetRegionData(region, size, data) != 0) {
            count = data->rdh.nCount;
        }
    }
    for (index = 0; index < count; index++) {
        const RECT *rect = (const RECT *) data->Buffer + index;

        area += (DWORD) ((rect->right - rect->left) * (rect->bottom - rect->top));
    }
    probe_start("rgn");
    probe_str("f", name);
    probe_s32("type", type);
    probe_rect("box", &box);
    probe_u32("size", size);
    probe_u32("n", count);
    probe_u32("area", area);
    probe_end();
    for (index = 0; index < count && index < 60; index += 3) {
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
    if (count > 60) {
        probe_start("rcrc");
        probe_str("f", name);
        probe_hex("crc", probe_crc32(0, data->Buffer, count * sizeof(RECT)));
        probe_end();
    }
}

/* A DC's clip as GetClipBox and GetClipRgn report it, and the region. */
static void qg_clip_lines(const char *name, HDC dc)
{
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    RECT box;
    int type;
    int has;

    qg_set_rect(&box, 0, 0, 0, 0);
    type = GetClipBox(dc, &box);
    has = GetClipRgn(dc, region);
    probe_start("clip");
    probe_str("f", name);
    probe_s32("type", type);
    probe_rect("box", &box);
    probe_s32("has", has);
    probe_end();
    if (has == 1) {
        qg_region_lines(name, region);
    }
    DeleteObject(region);
}

/* ---- the window --------------------------------------------------------------------------- */

static LRESULT CALLBACK qg_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* A white popup at a fixed place, above every other window. */
static HWND qg_window(long width, long height)
{
    static int registered;
    HWND window;

    if (!registered) {
        WNDCLASSA wc;

        probe_zero(&wc, sizeof(wc));
        wc.lpfnWndProc = qg_window_proc;
        wc.hInstance = qg_instance;
        wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
        wc.lpszClassName = QG_CLASS;
        RegisterClassA(&wc);
        registered = 1;
    }
    window = CreateWindowExA(WS_EX_TOPMOST, QG_CLASS, "", WS_POPUP | WS_VISIBLE, QG_WIN_X,
                             QG_WIN_Y, width, height, NULL, NULL, qg_instance, NULL);
    UpdateWindow(window);
    qg_pump();
    return window;
}


/* A window case's precondition: the window up, where it was put, and in front at its middle
 * (top 1, or 2 when a child of it is). */
static void qg_window_line(const char *name, HWND window)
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

/* The window's client as it is on the screen, into a fresh canvas. */
static void qg_grab_window(long width, long height)
{
    HDC dc = GetDC(qg_win);

    qg_canvas(width, height, QG_BLACK);
    BitBlt(qg_mem, 0, 0, width, height, dc, 0, 0, SRCCOPY);
    ReleaseDC(qg_win, dc);
    qg_read();
}

static void qg_window_white(void)
{
    InvalidateRect(qg_win, NULL, TRUE);
    UpdateWindow(qg_win);
    qg_pump();
}

/* ---- Q100GDI: the mixes ------------------------------------------------------------------- */

static const COLORREF qg_bands[8] = {
    RGB(255, 255, 255), RGB(0, 0, 0),       RGB(255, 0, 0),       RGB(0, 255, 0),
    RGB(0, 0, 255),     RGB(128, 128, 128), RGB(192, 192, 192), RGB(0x3C, 0x6E, 0x91),
};

static void qg_bands_canvas(void)
{
    long band;

    qg_canvas(64, 16, QG_WHITE);
    for (band = 0; band < 8; band++) {
        qg_fill(qg_mem, band * 8, 0, band * 8 + 8, 16, qg_bands[band]);
    }
}

/* Row @p y at the middle of each band: two values of four RRGGBB colours. */
static void qg_band_line(const char *what, int mode, long y)
{
    char first[25];
    char second[25];
    long band;

    for (band = 0; band < 8; band++) {
        DWORD pixel = qg_px[y * qg_w + band * 8 + 3];

        qg_hex6(band < 4 ? first + band * 6 : second + (band - 4) * 6, pixel);
    }
    first[24] = '\0';
    second[24] = '\0';
    probe_start("rop");
    probe_str("f", what);
    probe_s32("m", mode);
    probe_str("c0", first);
    probe_str("c1", second);
    probe_end();
}

static void qg_rop_answers(void)
{
    int first;
    int set0;
    int after0;
    int set17;
    int after17;
    int set_not;

    qg_canvas(4, 4, QG_WHITE);
    first = GetROP2(qg_mem);
    qg_arm();
    set0 = SetROP2(qg_mem, 0);
    after0 = GetROP2(qg_mem);
    set17 = SetROP2(qg_mem, 17);
    after17 = GetROP2(qg_mem);
    set_not = SetROP2(qg_mem, R2_NOT);
    probe_start("r2set");
    probe_s32("def", first);
    probe_s32("s0", set0);
    probe_s32("g0", after0);
    probe_s32("s17", set17);
    probe_s32("g17", after17);
    probe_s32("snot", set_not);
    probe_s32("gnot", GetROP2(qg_mem));
    probe_end();
    qg_canvas_end();
}

static void qg_rop_bands(void)
{
    HPEN pen = CreatePen(PS_SOLID, 1, QG_PEN_COLOUR);
    HBRUSH brush = CreateSolidBrush(QG_BRUSH_COLOUR);
    int mode;

    for (mode = R2_BLACK; mode <= R2_WHITE; mode++) {
        if (qg_late("rop")) {
            break;
        }
        qg_bands_canvas();
        SelectObject(qg_mem, pen);
        SelectObject(qg_mem, brush);
        SetROP2(qg_mem, mode);
        MoveToEx(qg_mem, 0, 2, NULL);
        LineTo(qg_mem, 64, 2);
        Rectangle(qg_mem, 0, 5, 64, 12);
        qg_fill(qg_mem, 0, 13, 64, 16, QG_BRUSH_COLOUR);
        qg_read();
        qg_band_line("line", mode, 2);
        qg_band_line("brush", mode, 8);
        if (mode == R2_NOT || mode == R2_XORPEN) {
            qg_band_line("fillrect", mode, 14);
        }
        qg_canvas_end();
    }
    DeleteObject(pen);
    DeleteObject(brush);
}

/* A stroke that meets itself, under a mix: what is drawn twice? */
static void qg_rop_shape(const char *name, int shape, int mode, int width)
{
    static const POINT square[5] = {{2, 2}, {20, 2}, {20, 12}, {2, 12}, {2, 2}};
    static const POINT vee[3] = {{2, 14}, {11, 3}, {20, 14}};
    static const POINT triangle[3] = {{2, 14}, {11, 2}, {20, 14}};
    HPEN pen = CreatePen(PS_SOLID, width, QG_BLACK);
    HBRUSH brush = CreateSolidBrush(QG_RED);
    BOOL answer = FALSE;

    qg_canvas(24, 16, QG_WHITE);
    SelectObject(qg_mem, pen);
    SetROP2(qg_mem, mode);
    switch (shape) {
    case 0:
        answer = Polyline(qg_mem, square, 5);
        break;
    case 1:
        answer = Rectangle(qg_mem, 2, 2, 21, 13);
        break;
    case 2:
        answer = Polyline(qg_mem, vee, 3);
        break;
    case 3:
        MoveToEx(qg_mem, 3, 8, NULL);
        answer = LineTo(qg_mem, 20, 8);
        break;
    case 4:
        SelectObject(qg_mem, brush);
        answer = Polygon(qg_mem, triangle, 3);
        break;
    default:
        SelectObject(qg_mem, brush);
        answer = Ellipse(qg_mem, 2, 2, 22, 14);
        break;
    }
    qg_read();
    qg_pic(name, (long) answer, QG_NOT, QG_WHITE);
    qg_canvas_end();
    DeleteObject(pen);
    DeleteObject(brush);
}

/* Pixel @p x, @p y as 0 (black), 1 (white) or ? on the canvas just read. */
static char qg_bw(long x, long y)
{
    DWORD pixel = qg_px[y * qg_w + x];

    if (pixel == 0) {
        return '0';
    }
    return pixel == 0x00FFFFFFUL ? '1' : '?';
}

static void qg_rop_mono(void)
{
    static const COLORREF pens[6] = {RGB(0, 0, 0),       RGB(255, 255, 255), RGB(255, 0, 0),
                                     RGB(128, 128, 128), RGB(192, 192, 192), RGB(127, 127, 127)};
    char copied[7];
    char mixed[7];
    char kept[2];
    long row;

    qg_canvas_with(CreateBitmap(32, 8, 1, 1, NULL), 32, 8, QG_WHITE);
    for (row = 0; row < 6; row++) {
        HPEN pen = CreatePen(PS_SOLID, 1, pens[row]);

        SelectObject(qg_mem, pen);
        SetROP2(qg_mem, R2_COPYPEN);
        MoveToEx(qg_mem, 0, row, NULL);
        LineTo(qg_mem, 16, row);
        SetROP2(qg_mem, R2_XORPEN);
        MoveToEx(qg_mem, 16, row, NULL);
        LineTo(qg_mem, 32, row);
        SelectObject(qg_mem, GetStockObject(BLACK_PEN));
        DeleteObject(pen);
    }
    SetROP2(qg_mem, R2_NOT);
    MoveToEx(qg_mem, 0, 6, NULL);
    LineTo(qg_mem, 32, 6);
    qg_read();
    for (row = 0; row < 6; row++) {
        copied[row] = qg_bw(8, row);
        mixed[row] = qg_bw(24, row);
    }
    copied[6] = '\0';
    mixed[6] = '\0';
    kept[0] = qg_bw(8, 6);
    kept[1] = '\0';
    probe_start("mono");
    probe_str("pens", "0,FFF,F00,808,C0C,7F7");
    probe_str("copy", copied);
    probe_str("xor", mixed);
    probe_str("not", kept);
    probe_end();
    qg_canvas_end();
}

/* An 8-bit section whose table spells each index in its red: do the mixes
 * work on indexes or on colours? */
static void qg_rop_dib8(void)
{
    static const int modes[4] = {R2_XORPEN, R2_NOT, R2_MERGEPEN, R2_MASKPEN};
    QgInfo *info = &qg_info;
    BYTE *bits = NULL;
    HBITMAP section;
    HPEN pen;
    DWORD index;

    probe_zero(info, sizeof(*info));
    info->header.biSize = sizeof(BITMAPINFOHEADER);
    info->header.biWidth = 16;
    info->header.biHeight = -4;
    info->header.biPlanes = 1;
    info->header.biBitCount = 8;
    info->header.biCompression = BI_RGB;
    for (index = 0; index < 256; index++) {
        info->colours[index].rgbRed = (BYTE) index;
        info->colours[index].rgbGreen = (BYTE) (255 - index);
        info->colours[index].rgbBlue = (BYTE) ((index * 37) & 255);
    }
    section = CreateDIBSection(qg_screen, (BITMAPINFO *) info, DIB_RGB_COLORS, (VOID **) &bits,
                               NULL, 0);
    if (section == NULL || bits == NULL) {
        probe_start("rop8");
        probe_set("h", section);
        probe_end();
        return;
    }
    qg_canvas_with(section, 16, 4, RGB(5, 250, (5 * 37) & 255));
    pen = CreatePen(PS_SOLID, 1, RGB(3, 252, (3 * 37) & 255));
    SelectObject(qg_mem, pen);
    for (index = 0; index < 4; index++) {
        SetROP2(qg_mem, modes[index]);
        MoveToEx(qg_mem, 0, (int) index, NULL);
        LineTo(qg_mem, 16, (int) index);
    }
    SetROP2(qg_mem, R2_COPYPEN);
    GdiFlush();
    for (index = 0; index < 4; index++) {
        char text[8];

        qg_hex6(text, qg_rgb(GetPixel(qg_mem, 4, (int) index)));
        text[6] = '\0';
        probe_start("rop8");
        probe_s32("m", modes[index]);
        probe_u32("bg", 5);
        probe_u32("pen", 3);
        probe_u32("idx", bits[index * 16 + 4]);
        probe_str("px", text);
        probe_end();
    }
    SelectObject(qg_mem, GetStockObject(BLACK_PEN));
    DeleteObject(pen);
    qg_canvas_end();
}

/* The mixes on the screen itself, through a window DC. */
static void qg_rop_screen(void)
{
    static const char *const names[5] = {"not", "not2", "xor", "xor2", "xorbr"};
    HPEN pen = CreatePen(PS_SOLID, 1, QG_PEN_COLOUR);
    HBRUSH brush = CreateSolidBrush(QG_BRUSH_COLOUR);
    HDC dc;
    COLORREF read[5];
    DWORD index;

    qg_win = qg_window(64, 24);
    qg_window_line("w", qg_win);
    dc = GetDC(qg_win);
    SelectObject(dc, pen);
    SelectObject(dc, brush);
    SetROP2(dc, R2_NOT);
    MoveToEx(dc, 0, 2, NULL);
    LineTo(dc, 64, 2);
    MoveToEx(dc, 0, 5, NULL);
    LineTo(dc, 64, 5);
    MoveToEx(dc, 0, 5, NULL);
    LineTo(dc, 64, 5);
    SetROP2(dc, R2_XORPEN);
    MoveToEx(dc, 0, 8, NULL);
    LineTo(dc, 64, 8);
    MoveToEx(dc, 0, 11, NULL);
    LineTo(dc, 64, 11);
    MoveToEx(dc, 0, 11, NULL);
    LineTo(dc, 64, 11);
    Rectangle(dc, 0, 14, 64, 22);
    read[0] = GetPixel(dc, 10, 2);
    read[1] = GetPixel(dc, 10, 5);
    read[2] = GetPixel(dc, 10, 8);
    read[3] = GetPixel(dc, 10, 11);
    read[4] = GetPixel(dc, 10, 18);
    SelectObject(dc, GetStockObject(BLACK_PEN));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    ReleaseDC(qg_win, dc);
    for (index = 0; index < 5; index++) {
        char text[8];

        qg_hex6(text, qg_rgb(read[index]));
        text[6] = '\0';
        probe_start("scr");
        probe_str("f", names[index]);
        probe_str("px", read[index] == CLR_INVALID ? "invalid" : text);
        probe_end();
    }
    DestroyWindow(qg_win);
    qg_win = NULL;
    qg_pump();
    DeleteObject(pen);
    DeleteObject(brush);
}

static void qg_rop_phase(void)
{
    qg_phase("rop2");
    qg_rop_answers();
    qg_rop_bands();
    if (qg_late("ropshape")) {
        return;
    }
    qg_rop_shape("xpoly", 0, R2_XORPEN, 1);
    qg_rop_shape("xrect", 1, R2_XORPEN, 1);
    qg_rop_shape("xvee5", 2, R2_XORPEN, 5);
    qg_rop_shape("xline5", 3, R2_XORPEN, 5);
    qg_rop_shape("xtri", 4, R2_XORPEN, 1);
    qg_rop_shape("xell", 5, R2_XORPEN, 1);
    qg_rop_shape("nvee5", 2, R2_NOT, 5);
    qg_rop_shape("nell", 5, R2_NOT, 1);
    qg_rop_mono();
    qg_rop_dib8();
    qg_rop_screen();
}

/* ---- Q100GDI: counts -------------------------------------------------------------------- */

/* Point k on row k / 128, rows run left to right and back: each point is one
 * pixel from the one before, so a line through the first n draws n - 1. */
static void qg_serpentine(long count)
{
    long k;

    for (k = 0; k < count && k < QG_POINTS; k++) {
        long row = k / QG_SERP;
        long column = k % QG_SERP;

        qg_points[k].x = (row & 1) ? QG_SERP - 1 - column : column;
        qg_points[k].y = row;
    }
}

static long qg_serp_rows(long count)
{
    long rows = (count + QG_SERP - 1) / QG_SERP;

    return rows < 1 ? 1 : rows;
}

/* How many pixels are not white, and the last of the first @p count points whose pixel is ink. */
static void qg_serp_ink(long count, DWORD *ink, long *last)
{
    long total = qg_w * qg_h;
    long index;
    long k;

    *ink = 0;
    *last = -1;
    for (index = 0; index < total; index++) {
        if (qg_px[index] != 0x00FFFFFFUL) {
            (*ink)++;
        }
    }
    for (k = 0; k < count && k < QG_POINTS && k < total; k++) {
        if (qg_px[qg_points[k].y * qg_w + qg_points[k].x] != 0x00FFFFFFUL) {
            *last = k;
        }
    }
}

/* One count case: @p kind 0 Polyline, 1 PolylineTo, 2 PolyBezier, 3 PolyBezierTo. */
static void qg_count_case(const char *tag, int kind, long count)
{
    static const char *const names[4] = {"pl", "plt", "pb", "pbt"};
    long total = kind == 1 || kind == 3 ? count + 1 : count;
    BOOL answer = FALSE;
    DWORD error;
    DWORD ink;
    long last;
    POINT position;

    qg_canvas(QG_SERP, qg_serp_rows(total), QG_WHITE);
    MoveToEx(qg_mem, qg_points[0].x, qg_points[0].y, NULL);
    qg_arm();
    switch (kind) {
    case 0:
        answer = Polyline(qg_mem, qg_points, (int) count);
        break;
    case 1:
        answer = PolylineTo(qg_mem, qg_points + 1, (DWORD) count);
        break;
    case 2:
        answer = PolyBezier(qg_mem, qg_points, (DWORD) count);
        break;
    default:
        answer = PolyBezierTo(qg_mem, qg_points + 1, (DWORD) count);
        break;
    }
    error = GetLastError();
    position.x = -1;
    position.y = -1;
    GetCurrentPositionEx(qg_mem, &position);
    qg_read();
    qg_serp_ink(total, &ink, &last);
    probe_start(tag);
    probe_str("f", names[kind]);
    probe_s32("n", count);
    probe_s32("r", (long) answer);
    qg_error(error);
    probe_u32("ink", ink);
    probe_s32("last", last);
    probe_point("cp", position.x, position.y);
    probe_hex("crc", qg_crc());
    probe_end();
    qg_canvas_end();
}

static void qg_count_phase(void)
{
    static const long lines[] = {0, 1, 2, 3, 127, 128, 129, 1024, 1025, 8191, 8192};
    static const long lines_to[] = {0, 1, 2, 127, 128, 129, 1024, 1025, 8191};
    static const long beziers[] = {0, 1, 2, 3, 4, 5, 6, 7, 127, 129, 130, 1024, 1025, 8191};
    static const long beziers_to[] = {0, 1, 2, 3, 6, 127, 129, 8190};
    DWORD index;

    qg_phase("counts");
    qg_serpentine(8193);
    for (index = 0; index < sizeof(lines) / sizeof(lines[0]); index++) {
        if (qg_late("pl")) {
            return;
        }
        qg_count_case("cnt", 0, lines[index]);
    }
    for (index = 0; index < sizeof(lines_to) / sizeof(lines_to[0]); index++) {
        if (qg_late("plt")) {
            return;
        }
        qg_count_case("cnt", 1, lines_to[index]);
    }
    for (index = 0; index < sizeof(beziers) / sizeof(beziers[0]); index++) {
        if (qg_late("pb")) {
            return;
        }
        qg_count_case("cnt", 2, beziers[index]);
    }
    for (index = 0; index < sizeof(beziers_to) / sizeof(beziers_to[0]); index++) {
        if (qg_late("pbt")) {
            return;
        }
        qg_count_case("cnt", 3, beziers_to[index]);
    }
}

/* ---- Q100GDI: curves ---------------------------------------------------------------------- */

static const QgCurve qg_curves[] = {
    {"b_tiny", 4, {{10, 10}, {11, 10}, {12, 11}, {12, 12}}},
    {"b_small", 4, {{4, 12}, {8, 2}, {16, 2}, {20, 12}}},
    {"b_arch", 4, {{4, 40}, {16, 4}, {48, 4}, {60, 40}}},
    {"b_s", 4, {{4, 60}, {60, 60}, {4, 4}, {60, 4}}},
    {"b_loop", 4, {{8, 56}, {63, 8}, {0, 8}, {56, 56}}},
    {"b_line", 4, {{4, 4}, {20, 20}, {40, 40}, {60, 60}}},
    {"b_back", 4, {{4, 4}, {60, 60}, {20, 20}, {40, 40}}},
    {"b_point", 4, {{30, 30}, {30, 30}, {30, 30}, {30, 30}}},
    {"b_two", 7, {{4, 32}, {16, 4}, {28, 4}, {32, 32}, {36, 60}, {48, 60}, {60, 32}}},
    {"b_big", 4, {{0, 63}, {0, 0}, {63, 0}, {63, 63}}},
    {"b_flat", 4, {{4, 30}, {30, 29}, {34, 31}, {60, 30}}},
    {"b_cusp", 4, {{4, 50}, {60, 4}, {4, 4}, {60, 50}}},
};

static void qg_curve_phase(void)
{
    static const POINT arch_to[3] = {{16, 4}, {48, 4}, {60, 40}};
    DWORD index;
    BOOL answer;
    POINT position;

    qg_phase("curves");
    for (index = 0; index < sizeof(qg_curves) / sizeof(qg_curves[0]); index++) {
        if (qg_late("curves")) {
            return;
        }
        qg_canvas(64, 64, QG_WHITE);
        answer = PolyBezier(qg_mem, qg_curves[index].points, qg_curves[index].count);
        qg_read();
        qg_pic(qg_curves[index].name, (long) answer, QG_NOT, QG_WHITE);
        qg_canvas_end();
    }
    qg_canvas(64, 64, QG_WHITE);
    MoveToEx(qg_mem, 4, 40, NULL);
    answer = PolyBezierTo(qg_mem, arch_to, 3);
    position.x = -1;
    position.y = -1;
    GetCurrentPositionEx(qg_mem, &position);
    qg_read();
    probe_start("bto");
    probe_point("cp", position.x, position.y);
    probe_end();
    qg_pic("bt_arch", (long) answer, QG_NOT, QG_WHITE);
    qg_canvas_end();
}

/* ---- Q100GDI: arcs ------------------------------------------------------------------------ */

/* Q66GDI's boxes, their centre at 16,14. */
static const QgArc qg_arcs[] = {
    {"q1", 4, 4, 28, 24, 28, 14, 16, 4},      {"q2", 4, 4, 28, 24, 16, 4, 4, 14},
    {"q3", 4, 4, 28, 24, 4, 14, 16, 24},      {"q4", 4, 4, 28, 24, 16, 24, 28, 14},
    {"full", 4, 4, 28, 24, 28, 14, 28, 14},   {"a270", 4, 4, 28, 24, 28, 14, 16, 24},
    {"a270b", 4, 4, 28, 24, 16, 4, 28, 14},   {"far", 4, 4, 28, 24, 100, -60, -80, 30},
    {"diag", 4, 4, 28, 24, 28, 4, 4, 24},     {"odd", 5, 5, 26, 22, 26, 13, 15, 5},
    {"small", 4, 4, 8, 8, 8, 6, 6, 4},
};

static void qg_arc_case(const char *name, const QgArc *arc, int direction)
{
    BOOL answer;

    qg_canvas(32, 28, QG_WHITE);
    SetArcDirection(qg_mem, direction);
    answer = Arc(qg_mem, arc->left, arc->top, arc->right, arc->bottom, arc->start_x, arc->start_y,
                 arc->end_x, arc->end_y);
    SetArcDirection(qg_mem, AD_COUNTERCLOCKWISE);
    qg_read();
    qg_pic(name, (long) answer, QG_NOT, QG_WHITE);
    qg_canvas_end();
}

static void qg_arc_phase(void)
{
    QgGetArcDirection get_direction =
        (QgGetArcDirection) qg_proc_of("GDI32.DLL", "GetArcDirection");
    DWORD index;
    int set2;
    int get2 = -1;
    int set0;
    DWORD error0;
    int get0 = -1;
    int set3;
    DWORD error3;
    int set1;
    int first = -1;

    qg_phase("arcs");
    if (get_direction == NULL) {
        qg_missing("adir", "GetArcDirection");
    }
    qg_canvas(4, 4, QG_WHITE);
    if (get_direction != NULL) {
        first = get_direction(qg_mem);
    }
    qg_arm();
    set2 = SetArcDirection(qg_mem, AD_CLOCKWISE);
    if (get_direction != NULL) {
        get2 = get_direction(qg_mem);
    }
    qg_arm();
    set0 = SetArcDirection(qg_mem, 0);
    error0 = GetLastError();
    if (get_direction != NULL) {
        get0 = get_direction(qg_mem);
    }
    qg_arm();
    set3 = SetArcDirection(qg_mem, 3);
    error3 = GetLastError();
    set1 = SetArcDirection(qg_mem, AD_COUNTERCLOCKWISE);
    probe_start("adir");
    probe_s32("get", first);
    probe_s32("set2", set2);
    probe_s32("get2", get2);
    probe_s32("set0", set0);
    probe_u32("e0", error0);
    probe_s32("get0", get0);
    probe_s32("set3", set3);
    probe_u32("e3", error3);
    probe_s32("set1", set1);
    probe_end();
    qg_canvas_end();
    if (get_direction != NULL) {
        probe_start("adir");
        probe_str("f", "screen");
        probe_s32("get", get_direction(qg_screen));
        probe_end();
    }
    for (index = 0; index < sizeof(qg_arcs) / sizeof(qg_arcs[0]); index++) {
        if (qg_late("arcs")) {
            return;
        }
        qg_arc_case(qg_join("cw_", qg_arcs[index].name), &qg_arcs[index], AD_CLOCKWISE);
    }
    qg_arc_case("ccw_q1", &qg_arcs[0], AD_COUNTERCLOCKWISE);
    qg_arc_case("ccw_270", &qg_arcs[5], AD_COUNTERCLOCKWISE);
}

/* ---- Q100GSHP: rounded rectangles ----------------------------------------------------------- */

static const QgRound qg_rounds[] = {
    {"0", 2, 2, 34, 26, 0, 0},       {"1", 2, 2, 34, 26, 1, 1},
    {"2", 2, 2, 34, 26, 2, 2},       {"3", 2, 2, 34, 26, 3, 3},
    {"4", 2, 2, 34, 26, 4, 4},       {"5", 2, 2, 34, 26, 5, 5},
    {"8", 2, 2, 34, 26, 8, 8},       {"12x6", 2, 2, 34, 26, 12, 6},
    {"6x12", 2, 2, 34, 26, 6, 12},   {"31x23", 2, 2, 34, 26, 31, 23},
    {"32x24", 2, 2, 34, 26, 32, 24}, {"40", 2, 2, 34, 26, 40, 40},
    {"neg8", 2, 2, 34, 26, -8, -8},  {"32x0", 2, 2, 34, 26, 32, 0},
    {"odd", 3, 3, 20, 14, 7, 5},     {"thin", 2, 2, 30, 5, 8, 8},
    {"tall", 2, 2, 7, 26, 8, 8},     {"q52", 1, 1, 15, 15, 6, 6},
};

static void qg_round_phase(void)
{
    HPEN wide = CreatePen(PS_SOLID, 3, QG_BLACK);
    DWORD index;
    BOOL answer;

    qg_phase("rrect");
    for (index = 0; index < sizeof(qg_rounds) / sizeof(qg_rounds[0]); index++) {
        const QgRound *round = &qg_rounds[index];

        if (qg_late("rrect")) {
            break;
        }
        qg_canvas(36, 28, QG_WHITE);
        answer = RoundRect(qg_mem, round->left, round->top, round->right, round->bottom,
                           round->width, round->height);
        qg_read();
        qg_pic(qg_join("o_", round->name), (long) answer, QG_NOT, QG_WHITE);
        qg_canvas_end();
        qg_canvas(36, 28, QG_WHITE);
        SelectObject(qg_mem, GetStockObject(NULL_PEN));
        SelectObject(qg_mem, GetStockObject(BLACK_BRUSH));
        answer = RoundRect(qg_mem, round->left, round->top, round->right, round->bottom,
                           round->width, round->height);
        qg_read();
        qg_pic(qg_join("i_", round->name), (long) answer, QG_NOT, QG_WHITE);
        qg_canvas_end();
    }
    qg_canvas(36, 28, QG_WHITE);
    SelectObject(qg_mem, wide);
    answer = RoundRect(qg_mem, 2, 2, 34, 26, 8, 8);
    qg_read();
    qg_pic("w3_8", (long) answer, QG_NOT, QG_WHITE);
    qg_canvas_end();
    DeleteObject(wide);
}

/* ---- Q100GSHP: pens ------------------------------------------------------------------------ */

#define QG_GEO (PS_GEOMETRIC | PS_SOLID)

static const QgPen qg_pens[] = {
    {"c_s1", PS_COSMETIC | PS_SOLID, 1, BS_SOLID, 0, 0},
    {"c_s2", PS_COSMETIC | PS_SOLID, 2, BS_SOLID, 0, 0},
    {"c_s0", PS_COSMETIC | PS_SOLID, 0, BS_SOLID, 0, 0},
    {"c_dot", PS_COSMETIC | PS_DOT, 1, BS_SOLID, 0, 0},
    {"c_alt", PS_COSMETIC | PS_ALTERNATE, 1, BS_SOLID, 0, 0},
    {"c_hatch", PS_COSMETIC | PS_SOLID, 1, BS_HATCHED, HS_CROSS, 0},
    {"g_rr5", QG_GEO | PS_ENDCAP_ROUND | PS_JOIN_ROUND, 5, BS_SOLID, 0, 0},
    {"g_sb5", QG_GEO | PS_ENDCAP_SQUARE | PS_JOIN_BEVEL, 5, BS_SOLID, 0, 0},
    {"g_fm5", QG_GEO | PS_ENDCAP_FLAT | PS_JOIN_MITER, 5, BS_SOLID, 0, 0},
    {"g_dash", PS_GEOMETRIC | PS_DASH, 5, BS_SOLID, 0, 0},
    {"g_null", PS_GEOMETRIC | PS_NULL, 5, BS_SOLID, 0, 0},
    {"g_frame", PS_GEOMETRIC | PS_INSIDEFRAME, 5, BS_SOLID, 0, 0},
    {"g_w0", QG_GEO, 0, BS_SOLID, 0, 0},
    {"g_w1", QG_GEO, 1, BS_SOLID, 0, 0},
    {"g_hatch", QG_GEO, 8, BS_HATCHED, HS_CROSS, 0},
    {"g_nobr", QG_GEO, 5, BS_NULL, 0, 0},
    {"g_user", PS_GEOMETRIC | PS_USERSTYLE, 3, BS_SOLID, 0, 2},
    {"t_bad", 0x00020000UL | PS_SOLID, 1, BS_SOLID, 0, 0},
};

/* What ExtCreatePen answers, and what GetObjectA then reads of the pen. */
static void qg_pen_answer(const QgPen *spec)
{
    static const DWORD entries[2] = {3, 2};
    LOGBRUSH brush;
    LOGPEN old;
    HPEN pen;
    DWORD error;
    int size = 0;
    int got = 0;
    int old_got = 0;

    brush.lbStyle = spec->brush_style;
    brush.lbColor = QG_BLACK;
    brush.lbHatch = spec->hatch;
    qg_arm();
    pen = ExtCreatePen(spec->style, spec->width, &brush, spec->entries,
                       spec->entries != 0 ? entries : NULL);
    error = GetLastError();
    probe_zero(&qg_elp, sizeof(qg_elp));
    probe_zero(&old, sizeof(old));
    if (pen != NULL) {
        size = GetObjectA(pen, 0, NULL);
        got = GetObjectA(pen, sizeof(qg_elp), &qg_elp);
        old_got = GetObjectA(pen, sizeof(old), &old);
    }
    probe_start("epen");
    probe_str("f", spec->name);
    probe_set("h", pen);
    qg_error(error);
    probe_u32("type", pen != NULL ? GetObjectType(pen) : 0);
    probe_s32("size", size);
    probe_s32("got", got);
    probe_s32("lgot", old_got);
    probe_end();
    if (pen != NULL) {
        probe_start("epen2");
        probe_str("f", spec->name);
        probe_hex("st", qg_elp.pen.elpPenStyle);
        probe_u32("w", qg_elp.pen.elpWidth);
        probe_u32("bs", qg_elp.pen.elpBrushStyle);
        probe_hex("c", qg_elp.pen.elpColor);
        probe_s32("hat", qg_elp.pen.elpHatch);
        probe_u32("n", qg_elp.pen.elpNumEntries);
        probe_end();
        probe_start("epen3");
        probe_str("f", spec->name);
        probe_hex("ls", old.lopnStyle);
        probe_s32("lw", old.lopnWidth.x);
        probe_hex("lc", old.lopnColor);
        probe_end();
        DeleteObject(pen);
    }
}

/* A V for the join, a level and a slanted segment for the ends. */
static BOOL qg_pen_figure(HDC dc)
{
    static const POINT vee[3] = {{6, 30}, {20, 6}, {34, 30}};
    BOOL answer = Polyline(dc, vee, 3);

    MoveToEx(dc, 42, 10, NULL);
    answer = LineTo(dc, 58, 10) && answer;
    MoveToEx(dc, 42, 20, NULL);
    answer = LineTo(dc, 58, 30) && answer;
    return answer;
}

/* @p pen drawn straight, or (@p path) as a path StrokePath draws. */
static void qg_pen_drawn(const char *name, HPEN pen, int path)
{
    QgPathCall begin = (QgPathCall) qg_proc_of("GDI32.DLL", "BeginPath");
    QgPathCall end = (QgPathCall) qg_proc_of("GDI32.DLL", "EndPath");
    QgPathCall stroke = (QgPathCall) qg_proc_of("GDI32.DLL", "StrokePath");
    BOOL answer = FALSE;

    if (pen == NULL) {
        probe_start("pdraw");
        probe_str("f", name);
        probe_str("pen", "null");
        probe_end();
        return;
    }
    if (path && (begin == NULL || end == NULL || stroke == NULL)) {
        qg_missing("pdraw", "BeginPath");
        return;
    }
    qg_canvas(64, 36, QG_WHITE);
    SelectObject(qg_mem, pen);
    if (path) {
        begin(qg_mem);
        qg_pen_figure(qg_mem);
        end(qg_mem);
        answer = stroke(qg_mem);
    } else {
        answer = qg_pen_figure(qg_mem);
    }
    qg_read();
    qg_pic(name, (long) answer, QG_NOT, QG_WHITE);
    qg_canvas_end();
}

static HPEN qg_geometric(DWORD style, DWORD width, UINT brush_style, LONG hatch)
{
    LOGBRUSH brush;

    brush.lbStyle = brush_style;
    brush.lbColor = QG_BLACK;
    brush.lbHatch = hatch;
    return ExtCreatePen(style, width, &brush, 0, NULL);
}

static void qg_pen_phase(void)
{
    static const DWORD caps[3] = {PS_ENDCAP_ROUND, PS_ENDCAP_SQUARE, PS_ENDCAP_FLAT};
    static const DWORD joins[3] = {PS_JOIN_ROUND, PS_JOIN_BEVEL, PS_JOIN_MITER};
    static const char *const cap_names[3] = {"r", "s", "f"};
    static const char *const join_names[3] = {"r", "b", "m"};
    static const DWORD widths[4] = {2, 3, 4, 7};
    static const char *const width_names[4] = {"2", "3", "4", "7"};
    DWORD index;
    DWORD cap;
    DWORD join;
    int path;
    HPEN pen;

    qg_phase("pens");
    for (index = 0; index < sizeof(qg_pens) / sizeof(qg_pens[0]); index++) {
        qg_pen_answer(&qg_pens[index]);
    }
    for (path = 0; path < 2; path++) {
        for (cap = 0; cap < 3; cap++) {
            for (join = 0; join < 3; join++) {
                char name[8];

                if (qg_late("pens")) {
                    return;
                }
                name[0] = path ? 'p' : 'd';
                name[1] = '_';
                name[2] = cap_names[cap][0];
                name[3] = join_names[join][0];
                name[4] = '\0';
                pen = qg_geometric(QG_GEO | caps[cap] | joins[join], 5, BS_SOLID, 0);
                qg_pen_drawn(name, pen, path);
                if (pen != NULL) {
                    DeleteObject(pen);
                }
            }
        }
    }
    for (index = 0; index < 4; index++) {
        if (qg_late("widths")) {
            return;
        }
        pen = qg_geometric(QG_GEO, widths[index], BS_SOLID, 0);
        qg_pen_drawn(qg_join("gw", width_names[index]), pen, 0);
        if (pen != NULL) {
            DeleteObject(pen);
        }
        pen = CreatePen(PS_SOLID, (int) widths[index], QG_BLACK);
        qg_pen_drawn(qg_join("cw", width_names[index]), pen, 0);
        DeleteObject(pen);
    }
    pen = qg_geometric(PS_GEOMETRIC | PS_NULL, 5, BS_SOLID, 0);
    qg_pen_drawn("g_null", pen, 0);
    if (pen != NULL) {
        DeleteObject(pen);
    }
    pen = qg_geometric(QG_GEO, 8, BS_HATCHED, HS_CROSS);
    qg_pen_drawn("g_hatch", pen, 0);
    if (pen != NULL) {
        DeleteObject(pen);
    }
    pen = qg_geometric(PS_GEOMETRIC | PS_DASH, 5, BS_SOLID, 0);
    qg_pen_drawn("g_dash", pen, 0);
    if (pen != NULL) {
        DeleteObject(pen);
    }
    pen = qg_geometric(PS_COSMETIC | PS_DOT, 1, BS_SOLID, 0);
    qg_pen_drawn("c_dot", pen, 0);
    if (pen != NULL) {
        DeleteObject(pen);
    }
    for (index = 0; index < 2; index++) {
        BOOL answer;

        pen = CreatePen(index == 0 ? PS_INSIDEFRAME : PS_SOLID, 5, QG_BLACK);
        qg_canvas(64, 28, QG_WHITE);
        SelectObject(qg_mem, pen);
        answer = Rectangle(qg_mem, 4, 4, 30, 24);
        answer = Ellipse(qg_mem, 34, 4, 60, 24) && answer;
        qg_read();
        qg_pic(index == 0 ? "inframe" : "solid5", (long) answer, QG_NOT, QG_WHITE);
        qg_canvas_end();
        DeleteObject(pen);
    }
}

/* ---- Q100GSHP: polygons and their regions --------------------------------------------------- */

static const POINT qg_star[5] = {{16, 2}, {8, 27}, {29, 12}, {3, 12}, {24, 27}};
static const POINT qg_steep[3] = {{10, 2}, {4, 26}, {20, 26}};
static const POINT qg_square[4] = {{2, 2}, {20, 2}, {20, 12}, {2, 12}};
static const POINT qg_square_ccw[4] = {{2, 2}, {2, 12}, {20, 12}, {20, 2}};
static const POINT qg_twice[8] = {{2, 2}, {20, 2}, {20, 12}, {2, 12},
                                  {2, 2}, {20, 2}, {20, 12}, {2, 12}};
static const POINT qg_bow[4] = {{2, 2}, {20, 12}, {20, 2}, {2, 12}};
static const POINT qg_cee[8] = {{2, 2},   {20, 2},  {20, 6},  {8, 6},
                                {8, 10},  {20, 10}, {20, 14}, {2, 14}};
static const POINT qg_level[3] = {{2, 2}, {10, 2}, {20, 2}};

static const QgPolygon qg_polygons[] = {
    {"star", qg_star, 5},   {"steep", qg_steep, 3}, {"sq", qg_square, 4},
    {"sqccw", qg_square_ccw, 4}, {"twice", qg_twice, 8}, {"bow", qg_bow, 4},
    {"cee", qg_cee, 8},     {"level", qg_level, 3},
};

/* The star again, for fill modes 0 and 3. */
static const QgPolygon qg_bad_modes[2] = {{"star0", qg_star, 5}, {"star3", qg_star, 5}};

/* CreatePolygonRgn's answer and region, FillRgn's pixels of it, and Polygon's. */
static void qg_polygon_case(const QgPolygon *shape, int mode)
{
    const char *prefix = mode == ALTERNATE ? "a" : (mode == WINDING ? "w" : "x");
    HRGN region;
    DWORD error;
    BOOL answer;
    char name[16];

    qg_arm();
    region = CreatePolygonRgn(shape->points, shape->count, mode);
    error = GetLastError();
    qg_copy(name, qg_join3("r", prefix, shape->name), sizeof(name));
    probe_start("prgn");
    probe_str("f", name);
    probe_s32("mode", mode);
    probe_set("h", region);
    qg_error(error);
    probe_end();
    if (region != NULL) {
        qg_region_lines(name, region);
        qg_canvas(32, 28, QG_WHITE);
        answer = FillRgn(qg_mem, region, (HBRUSH) GetStockObject(BLACK_BRUSH));
        qg_read();
        qg_pic(name, (long) answer, QG_NOT, QG_WHITE);
        qg_canvas_end();
        DeleteObject(region);
    }
    if (mode != ALTERNATE && mode != WINDING) {
        return;
    }
    qg_canvas(32, 28, QG_WHITE);
    SelectObject(qg_mem, GetStockObject(NULL_PEN));
    SelectObject(qg_mem, GetStockObject(BLACK_BRUSH));
    SetPolyFillMode(qg_mem, mode);
    answer = Polygon(qg_mem, shape->points, shape->count);
    qg_read();
    qg_pic(qg_join3("p", prefix, shape->name), (long) answer, QG_NOT, QG_WHITE);
    qg_canvas_end();
}

/* N points around the square 10,10 to 110,110, as evenly as whole pixels go. */
static void qg_ring(long count)
{
    long k;

    for (k = 0; k < count && k < QG_POINTS; k++) {
        long along = (long) (((DWORD) k * 400UL) / (DWORD) count);

        if (along < 100) {
            qg_points[k].x = 10 + along;
            qg_points[k].y = 10;
        } else if (along < 200) {
            qg_points[k].x = 110;
            qg_points[k].y = 10 + along - 100;
        } else if (along < 300) {
            qg_points[k].x = 110 - (along - 200);
            qg_points[k].y = 110;
        } else {
            qg_points[k].x = 10;
            qg_points[k].y = 110 - (along - 300);
        }
    }
}

static void qg_polygon_phase(void)
{
    static const long rings[] = {128, 129, 1024, 1025, 8192};
    static const int few[3] = {0, 1, 2};
    DWORD index;
    HRGN region;
    HRGN plain;
    DWORD error;

    qg_phase("polygons");
    for (index = 0; index < sizeof(qg_polygons) / sizeof(qg_polygons[0]); index++) {
        if (qg_late("polygons")) {
            return;
        }
        qg_polygon_case(&qg_polygons[index], ALTERNATE);
        qg_polygon_case(&qg_polygons[index], WINDING);
    }
    qg_polygon_case(&qg_bad_modes[0], 0);
    qg_polygon_case(&qg_bad_modes[1], 3);
    region = CreatePolygonRgn(qg_square, 4, ALTERNATE);
    plain = CreateRectRgn(2, 2, 20, 12);
    probe_start("sqeq");
    probe_u32("rect", region != NULL ? (DWORD) EqualRgn(region, plain) : 9);
    SetRectRgn(plain, 2, 2, 21, 13);
    probe_u32("rect1", region != NULL ? (DWORD) EqualRgn(region, plain) : 9);
    probe_end();
    if (region != NULL) {
        DeleteObject(region);
    }
    DeleteObject(plain);
    for (index = 0; index < 3; index++) {
        qg_arm();
        region = CreatePolygonRgn(qg_star, few[index], ALTERNATE);
        error = GetLastError();
        probe_start("pcnt");
        probe_s32("n", few[index]);
        probe_set("h", region);
        qg_error(error);
        probe_end();
        if (region != NULL) {
            qg_region_lines("few", region);
            DeleteObject(region);
        }
    }
    for (index = 0; index < sizeof(rings) / sizeof(rings[0]); index++) {
        if (qg_late("rings")) {
            return;
        }
        qg_ring(rings[index]);
        qg_arm();
        region = CreatePolygonRgn(qg_points, (int) rings[index], ALTERNATE);
        error = GetLastError();
        probe_start("ring");
        probe_s32("n", rings[index]);
        probe_set("h", region);
        qg_error(error);
        probe_end();
        if (region != NULL) {
            qg_region_lines("ring", region);
            DeleteObject(region);
        }
    }
}

/* ---- Q100GSHP: flood fills ------------------------------------------------------------------ */

#define QG_SURF_MONO 0
#define QG_SURF_DIB4 1
#define QG_SURF_DIB8 2
#define QG_SURF_DDB 3
#define QG_SURF_DIB24 4

static const char *const qg_surface_names[5] = {"f1", "f4", "f8", "fc", "fd"};

static const COLORREF qg_vga[16] = {
    RGB(0, 0, 0),     RGB(128, 0, 0),   RGB(0, 128, 0),   RGB(128, 128, 0),
    RGB(0, 0, 128),     RGB(128, 0, 128), RGB(0, 128, 128), RGB(192, 192, 192),
    RGB(128, 128, 128), RGB(255, 0, 0),   RGB(0, 255, 0),   RGB(255, 255, 0),
    RGB(0, 0, 255),     RGB(255, 0, 255), RGB(0, 255, 255), RGB(255, 255, 255),
};

/* What else each fill brings: nothing, a mix, a hatched brush, or a clip (cl starts inside it,
 * cx outside). */
#define QG_FLOOD_PLAIN 0
#define QG_FLOOD_NOT 1
#define QG_FLOOD_HATCH 2
#define QG_FLOOD_CLIP 3

static const QgFlood qg_floods[] = {
    {"sw", 4, 4, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_PLAIN},
    {"bb", 4, 4, RGB(0, 0, 0), FLOODFILLBORDER, QG_FLOOD_PLAIN},
    {"sr", 6, 6, RGB(255, 0, 0), FLOODFILLSURFACE, QG_FLOOD_PLAIN},
    {"sn", 6, 6, RGB(254, 0, 0), FLOODFILLSURFACE, QG_FLOOD_PLAIN},
    {"bo", 18, 14, RGB(0, 0, 0), FLOODFILLBORDER, QG_FLOOD_PLAIN},
    {"sd", 19, 8, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_PLAIN},
    {"sm", 4, 4, RGB(255, 0, 0), FLOODFILLSURFACE, QG_FLOOD_PLAIN},
    {"bn", 2, 2, RGB(0, 0, 0), FLOODFILLBORDER, QG_FLOOD_PLAIN},
    {"so", 30, 30, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_PLAIN},
    {"nt", 4, 4, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_NOT},
    {"ht", 4, 4, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_HATCH},
    {"cl", 4, 4, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_CLIP},
    {"cx", 10, 4, RGB(255, 255, 255), FLOODFILLSURFACE, QG_FLOOD_CLIP},
};

static HBITMAP qg_surface(int kind)
{
    QgInfo *info = &qg_info;
    void *bits = NULL;
    DWORD index;

    if (kind == QG_SURF_MONO) {
        return CreateBitmap(24, 16, 1, 1, NULL);
    }
    if (kind == QG_SURF_DDB) {
        return CreateCompatibleBitmap(qg_screen, 24, 16);
    }
    probe_zero(info, sizeof(*info));
    info->header.biSize = sizeof(BITMAPINFOHEADER);
    info->header.biWidth = 24;
    info->header.biHeight = 16;
    info->header.biPlanes = 1;
    info->header.biCompression = BI_RGB;
    if (kind == QG_SURF_DIB4) {
        info->header.biBitCount = 4;
        for (index = 0; index < 16; index++) {
            info->colours[index].rgbRed = GetRValue(qg_vga[index]);
            info->colours[index].rgbGreen = GetGValue(qg_vga[index]);
            info->colours[index].rgbBlue = GetBValue(qg_vga[index]);
        }
    } else if (kind == QG_SURF_DIB8) {
        info->header.biBitCount = 8;
        for (index = 5; index < 256; index++) {
            info->colours[index].rgbRed = (BYTE) index;
            info->colours[index].rgbGreen = (BYTE) (index / 2);
            info->colours[index].rgbBlue = (BYTE) (255 - index);
        }
        info->colours[1].rgbRed = 255;
        info->colours[2].rgbRed = 254;
        info->colours[3].rgbRed = 255;
        info->colours[3].rgbGreen = 255;
        info->colours[3].rgbBlue = 255;
        info->colours[4].rgbBlue = 255;
    } else {
        info->header.biBitCount = 24;
    }
    return CreateDIBSection(qg_screen, (BITMAPINFO *) info, DIB_RGB_COLORS, &bits, NULL, 0);
}

/* White, a black frame from 2,2 to 13,13, a near-red and a red block side by side inside it,
 * and a diamond of 1-pixel diagonal lines to its right. */
static void qg_flood_scene(void)
{
    static const POINT diamond[5] = {{19, 4}, {23, 8}, {19, 12}, {15, 8}, {19, 4}};

    Rectangle(qg_mem, 2, 2, 14, 14);
    qg_fill(qg_mem, 5, 5, 8, 8, QG_NEAR_RED);
    qg_fill(qg_mem, 8, 5, 11, 8, QG_RED);
    Polyline(qg_mem, diamond, 5);
}

static void qg_flood_case(int kind, const QgFlood *flood)
{
    HBITMAP surface = qg_surface(kind);
    HBRUSH brush;
    HRGN clip;
    DWORD error;
    BOOL answer;

    if (surface == NULL) {
        probe_start("flood");
        probe_str("f", qg_join(qg_surface_names[kind], flood->name));
        probe_str("surface", "null");
        probe_end();
        return;
    }
    qg_canvas_with(surface, 24, 16, QG_WHITE);
    qg_flood_scene();
    /* Read before the brush, the mix and the clip: reading selects the bitmap out and in. */
    qg_read();
    qg_snapshot();
    brush = flood->extra == QG_FLOOD_HATCH ? CreateHatchBrush(HS_DIAGCROSS, QG_BLUE)
                                           : CreateSolidBrush(QG_BLUE);
    SelectObject(qg_mem, brush);
    if (flood->extra == QG_FLOOD_NOT) {
        SetROP2(qg_mem, R2_NOT);
    }
    if (flood->extra == QG_FLOOD_CLIP) {
        clip = CreateRectRgn(0, 0, 8, 16);
        SelectClipRgn(qg_mem, clip);
        DeleteObject(clip);
    }
    qg_arm();
    answer = ExtFloodFill(qg_mem, flood->x, flood->y, flood->colour, flood->kind);
    error = GetLastError();
    qg_read();
    probe_start("flood");
    probe_str("f", qg_join(qg_surface_names[kind], flood->name));
    probe_s32("r", (long) answer);
    qg_error(error);
    probe_end();
    qg_pic(qg_join(qg_surface_names[kind], flood->name), (long) answer, QG_CHANGED, QG_WHITE);
    SelectObject(qg_mem, GetStockObject(NULL_BRUSH));
    DeleteObject(brush);
    qg_canvas_end();
}

static void qg_flood_phase(void)
{
    int kind;
    DWORD index;

    qg_phase("flood");
    for (kind = QG_SURF_MONO; kind <= QG_SURF_DIB24; kind++) {
        for (index = 0; index < sizeof(qg_floods) / sizeof(qg_floods[0]); index++) {
            if (qg_floods[index].extra != QG_FLOOD_PLAIN && kind != QG_SURF_DDB) {
                continue;
            }
            if (qg_late("flood")) {
                return;
            }
            qg_flood_case(kind, &qg_floods[index]);
        }
    }
}

/* ---- Q100GCLP: ExtSelectClipRgn ------------------------------------------------------------ */

#define QG_REGION_NONE 0
#define QG_REGION_A 1
#define QG_REGION_FAR 2
#define QG_REGION_TWO 3

static const QgClipCase qg_clip_cases[] = {
    {"and0", 0, QG_REGION_A, RGN_AND},      {"or0", 0, QG_REGION_A, RGN_OR},
    {"xor0", 0, QG_REGION_A, RGN_XOR},      {"diff0", 0, QG_REGION_A, RGN_DIFF},
    {"copy0", 0, QG_REGION_A, RGN_COPY},    {"andc", 1, QG_REGION_A, RGN_AND},
    {"orc", 1, QG_REGION_A, RGN_OR},        {"xorc", 1, QG_REGION_A, RGN_XOR},
    {"diffc", 1, QG_REGION_A, RGN_DIFF},    {"copyc", 1, QG_REGION_A, RGN_COPY},
    {"copyn", 1, QG_REGION_NONE, RGN_COPY}, {"andn", 1, QG_REGION_NONE, RGN_AND},
    {"orn", 1, QG_REGION_NONE, RGN_OR},     {"xorn", 1, QG_REGION_NONE, RGN_XOR},
    {"diffn", 1, QG_REGION_NONE, RGN_DIFF}, {"and0n", 0, QG_REGION_NONE, RGN_AND},
    {"mode0", 1, QG_REGION_A, 0},           {"mode6", 1, QG_REGION_A, 6},
    {"far", 0, QG_REGION_FAR, RGN_AND},
    {"or2", 0, QG_REGION_TWO, RGN_OR},      {"diff2", 1, QG_REGION_TWO, RGN_DIFF},
};

static HRGN qg_clip_region(int which)
{
    HRGN region;
    HRGN second;

    switch (which) {
    case QG_REGION_A:
        return CreateRectRgn(4, 4, 20, 20);
    case QG_REGION_FAR:
        return CreateRectRgn(40, 40, 50, 50);
    case QG_REGION_TWO:
        region = CreateRectRgn(2, 2, 10, 10);
        second = CreateRectRgn(20, 20, 30, 30);
        CombineRgn(region, region, second, RGN_OR);
        DeleteObject(second);
        return region;
    default:
        return NULL;
    }
}

/* What @p dc's clip is after the case, and what a red fill of everything reaches. */
static void qg_clip_answer(const char *name, HDC dc, int answer, DWORD error)
{
    probe_start("ecl");
    probe_str("f", name);
    probe_s32("r", answer);
    qg_error(error);
    probe_end();
    qg_clip_lines(name, dc);
}

static void qg_clip_case(const QgClipCase *spec)
{
    HRGN region = qg_clip_region(spec->region);
    HRGN start;
    DWORD error;
    int answer;

    qg_canvas(32, 32, QG_WHITE);
    if (spec->start) {
        start = CreateRectRgn(0, 0, 16, 16);
        SelectClipRgn(qg_mem, start);
        DeleteObject(start);
    }
    qg_arm();
    answer = ExtSelectClipRgn(qg_mem, region, spec->mode);
    error = GetLastError();
    qg_clip_answer(spec->name, qg_mem, answer, error);
    qg_fill(qg_mem, 0, 0, 32, 32, QG_RED);
    qg_read();
    qg_pic(spec->name, answer, QG_IS, QG_RED);
    qg_canvas_end();
    if (region != NULL) {
        DeleteObject(region);
    }
}

static void qg_window_clip(const char *name, int mode, int start)
{
    HRGN region = CreateRectRgn(4, 4, 20, 20);
    HRGN first;
    HDC dc = GetDC(qg_win);
    DWORD error;
    int answer;

    if (start) {
        first = CreateRectRgn(0, 0, 16, 16);
        SelectClipRgn(dc, first);
        DeleteObject(first);
    }
    qg_arm();
    answer = ExtSelectClipRgn(dc, region, mode);
    error = GetLastError();
    qg_clip_answer(name, dc, answer, error);
    qg_fill(dc, 0, 0, 64, 48, QG_RED);
    ReleaseDC(qg_win, dc);
    DeleteObject(region);
    qg_grab_window(64, 48);
    qg_pic(name, answer, QG_IS, QG_RED);
    qg_canvas_end();
    qg_window_white();
}

static void qg_eclip_phase(void)
{
    HRGN region;
    HDC fresh;
    DWORD error;
    DWORD index;
    int answer;

    qg_phase("eclip");
    for (index = 0; index < sizeof(qg_clip_cases) / sizeof(qg_clip_cases[0]); index++) {
        if (qg_late("eclip")) {
            return;
        }
        qg_clip_case(&qg_clip_cases[index]);
    }
    qg_canvas(32, 32, QG_WHITE);
    SetWindowOrgEx(qg_mem, 5, 5, NULL);
    region = CreateRectRgn(4, 4, 20, 20);
    qg_arm();
    answer = ExtSelectClipRgn(qg_mem, region, RGN_AND);
    error = GetLastError();
    qg_clip_answer("org", qg_mem, answer, error);
    SetWindowOrgEx(qg_mem, 0, 0, NULL);
    qg_fill(qg_mem, 0, 0, 32, 32, QG_RED);
    qg_read();
    qg_pic("org", answer, QG_IS, QG_RED);
    qg_canvas_end();
    fresh = CreateCompatibleDC(qg_screen);
    qg_arm();
    answer = ExtSelectClipRgn(fresh, region, RGN_OR);
    error = GetLastError();
    qg_clip_answer("fresh", fresh, answer, error);
    DeleteDC(fresh);
    DeleteObject(region);
    qg_win = qg_window(64, 48);
    qg_window_line("w", qg_win);
    qg_window_clip("wand0", RGN_AND, 0);
    qg_window_clip("wor0", RGN_OR, 0);
    qg_window_clip("wxor0", RGN_XOR, 0);
    qg_window_clip("wdiff0", RGN_DIFF, 0);
    qg_window_clip("wcopy0", RGN_COPY, 0);
    qg_window_clip("worc", RGN_OR, 1);
    DestroyWindow(qg_win);
    qg_win = NULL;
    qg_pump();
}

/* ---- Q100GCLP: SelectClipPath --------------------------------------------------------------- */

static QgPathCall qg_begin_path;
static QgPathCall qg_end_path;
static QgPathCall qg_abort_path;
static QgPathToRegion qg_path_to_region;

/* Shape 0 a rectangle, 1 an ellipse, 2 an open line; @p close ends the path. */
static void qg_make_path(int shape, int close)
{
    qg_begin_path(qg_mem);
    if (shape == 0) {
        Rectangle(qg_mem, 4, 4, 20, 20);
    } else if (shape == 1) {
        Ellipse(qg_mem, 4, 4, 28, 20);
    } else {
        MoveToEx(qg_mem, 4, 4, NULL);
        LineTo(qg_mem, 28, 20);
    }
    if (close) {
        qg_end_path(qg_mem);
    }
}

/* Start 0 no clip, 1 the clip 0,0,16,16; @p shape -1 no path, else qg_make_path's. */
static void qg_path_case(const char *name, int start, int shape, int close, int mode, int again)
{
    HRGN first;
    DWORD error;
    int answer;

    qg_canvas(32, 32, QG_WHITE);
    if (start) {
        first = CreateRectRgn(0, 0, 16, 16);
        SelectClipRgn(qg_mem, first);
        DeleteObject(first);
    }
    if (shape >= 0) {
        qg_make_path(shape, close);
    }
    qg_arm();
    answer = SelectClipPath(qg_mem, mode);
    error = GetLastError();
    qg_clip_answer(name, qg_mem, answer, error);
    if (again) {
        qg_arm();
        answer = SelectClipPath(qg_mem, RGN_COPY);
        error = GetLastError();
        qg_clip_answer(qg_join(name, "+"), qg_mem, answer, error);
    }
    if (shape >= 0 && !close) {
        probe_start("abort");
        probe_str("f", name);
        probe_s32("r", qg_abort_path(qg_mem));
        probe_end();
    }
    qg_fill(qg_mem, 0, 0, 32, 32, QG_RED);
    qg_read();
    qg_pic(name, answer, QG_IS, QG_RED);
    qg_canvas_end();
}

static void qg_cpath_phase(void)
{
    HRGN region;
    DWORD error;

    qg_phase("cpath");
    qg_begin_path = (QgPathCall) qg_proc_of("GDI32.DLL", "BeginPath");
    qg_end_path = (QgPathCall) qg_proc_of("GDI32.DLL", "EndPath");
    qg_abort_path = (QgPathCall) qg_proc_of("GDI32.DLL", "AbortPath");
    qg_path_to_region = (QgPathToRegion) qg_proc_of("GDI32.DLL", "PathToRegion");
    qg_path_case("pnone", 1, -1, 0, RGN_AND, 0);
    qg_path_case("pnone0", 0, -1, 0, RGN_COPY, 0);
    if (qg_begin_path == NULL || qg_end_path == NULL || qg_abort_path == NULL ||
        qg_path_to_region == NULL) {
        qg_missing("cpath", "BeginPath");
        return;
    }
    qg_path_case("popen", 0, 0, 0, RGN_COPY, 0);
    qg_path_case("pcopy", 0, 0, 1, RGN_COPY, 1);
    qg_path_case("pand", 1, 0, 1, RGN_AND, 0);
    qg_path_case("por", 1, 0, 1, RGN_OR, 0);
    qg_path_case("pxor", 1, 0, 1, RGN_XOR, 0);
    qg_path_case("pdiff", 1, 0, 1, RGN_DIFF, 0);
    qg_path_case("pell", 0, 1, 1, RGN_COPY, 0);
    qg_path_case("pline", 0, 2, 1, RGN_COPY, 0);
    qg_path_case("pmode0", 1, 0, 1, 0, 1);
    qg_canvas(32, 32, QG_WHITE);
    qg_make_path(0, 1);
    qg_arm();
    region = qg_path_to_region(qg_mem);
    error = GetLastError();
    probe_start("p2r");
    probe_set("h", region);
    qg_error(error);
    probe_end();
    if (region != NULL) {
        qg_region_lines("p2r", region);
        DeleteObject(region);
    }
    qg_canvas_end();
}

/* ---- Q100GCLP: the extents under MM_TEXT ----------------------------------------------------- */

/* The extents and where 10,10 lands; @p call 0 for a line after no call of its own. */
static void qg_extent_line(const char *name, HDC dc, int call, BOOL answer, DWORD error,
                           const SIZE *size)
{
    SIZE viewport;
    SIZE window;
    POINT point;

    viewport.cx = viewport.cy = -1;
    window.cx = window.cy = -1;
    GetViewportExtEx(dc, &viewport);
    GetWindowExtEx(dc, &window);
    point.x = 10;
    point.y = 10;
    LPtoDP(dc, &point, 1);
    probe_start("ext");
    probe_str("f", name);
    if (call) {
        probe_s32("r", (long) answer);
        qg_error(error);
    }
    if (size != NULL) {
        probe_point("old", size->cx, size->cy);
    }
    probe_point("vp", viewport.cx, viewport.cy);
    probe_point("win", window.cx, window.cy);
    probe_point("lp10", point.x, point.y);
    probe_s32("mm", GetMapMode(dc));
    probe_end();
}

static void qg_scale_phase(void)
{
    SIZE size;
    BOOL answer;
    DWORD error;
    HDC window_dc;

    qg_phase("scale");
    qg_canvas(4, 4, QG_WHITE);
    qg_extent_line("start", qg_mem, 0, TRUE, QG_SENTINEL, NULL);
    size.cx = size.cy = -1;
    qg_arm();
    answer = ScaleViewportExtEx(qg_mem, 2, 1, 3, 1, &size);
    error = GetLastError();
    qg_extent_line("svp", qg_mem, 1, answer, error, &size);
    size.cx = size.cy = -1;
    qg_arm();
    answer = ScaleWindowExtEx(qg_mem, 2, 1, 3, 1, &size);
    error = GetLastError();
    qg_extent_line("swin", qg_mem, 1, answer, error, &size);
    qg_arm();
    answer = ScaleViewportExtEx(qg_mem, -1, 1, 1, 1, NULL);
    error = GetLastError();
    qg_extent_line("svpneg", qg_mem, 1, answer, error, NULL);
    size.cx = size.cy = -1;
    qg_arm();
    answer = SetViewportExtEx(qg_mem, 5, 5, &size);
    error = GetLastError();
    qg_extent_line("setvp", qg_mem, 1, answer, error, &size);
    size.cx = size.cy = -1;
    qg_arm();
    answer = SetWindowExtEx(qg_mem, 7, 7, &size);
    error = GetLastError();
    qg_extent_line("setwin", qg_mem, 1, answer, error, &size);
    probe_start("mmode");
    probe_s32("set", SetMapMode(qg_mem, MM_ANISOTROPIC));
    probe_end();
    qg_extent_line("aniso", qg_mem, 0, TRUE, QG_SENTINEL, NULL);
    SetWindowExtEx(qg_mem, 10, 10, NULL);
    SetViewportExtEx(qg_mem, 20, 30, NULL);
    qg_extent_line("aset", qg_mem, 0, TRUE, QG_SENTINEL, NULL);
    size.cx = size.cy = -1;
    qg_arm();
    answer = ScaleViewportExtEx(qg_mem, 1, 2, 1, 3, &size);
    error = GetLastError();
    qg_extent_line("asvp", qg_mem, 1, answer, error, &size);
    size.cx = size.cy = -1;
    qg_arm();
    answer = ScaleWindowExtEx(qg_mem, 3, 1, 2, 1, &size);
    error = GetLastError();
    qg_extent_line("aswin", qg_mem, 1, answer, error, &size);
    probe_start("mmode");
    probe_s32("set", SetMapMode(qg_mem, MM_TEXT));
    probe_end();
    qg_extent_line("text", qg_mem, 0, TRUE, QG_SENTINEL, NULL);
    qg_canvas_end();
    window_dc = GetDC(NULL);
    size.cx = size.cy = -1;
    qg_arm();
    answer = ScaleViewportExtEx(window_dc, 2, 1, 2, 1, &size);
    error = GetLastError();
    qg_extent_line("screen", window_dc, 1, answer, error, &size);
    ReleaseDC(NULL, window_dc);
}

/* ---- Q100GCLP: a DC stretched onto itself -------------------------------------------------- */

static const QgFlip qg_flips[] = {
    {"fliph", 15, 0, -16, 8, 0, 0, 16, 8, COLORONCOLOR, 0},
    {"fliph2", 0, 0, 16, 8, 15, 0, -16, 8, COLORONCOLOR, 0},
    {"flipv", 0, 7, 16, -8, 0, 0, 16, 8, COLORONCOLOR, 0},
    {"turn", 15, 7, -16, -8, 0, 0, 16, 8, COLORONCOLOR, 0},
    {"fliph16", 16, 0, -16, 8, 0, 0, 16, 8, COLORONCOLOR, 0},
    {"grow", 0, 0, 16, 8, 0, 0, 8, 4, COLORONCOLOR, 0},
    {"growbr", 0, 0, 16, 8, 8, 4, 8, 4, COLORONCOLOR, 0},
    {"shrink", 0, 0, 8, 4, 0, 0, 16, 8, COLORONCOLOR, 0},
    {"shrinkb", 0, 0, 8, 4, 0, 0, 16, 8, BLACKONWHITE, 0},
    {"flipst", 14, 0, -15, 8, 0, 0, 16, 8, COLORONCOLOR, 0},
    {"shift", 1, 0, 15, 8, 0, 0, 15, 8, COLORONCOLOR, 0},
    {"fliphx", 15, 0, -16, 8, 0, 0, 16, 8, COLORONCOLOR, 1},
};

/* Pixel x, y of the coded canvas: red 16x + 8, green 16y + 8, blue 0x5A. */
static COLORREF qg_code(long x, long y)
{
    return RGB(x * 16 + 8, y * 16 + 8, 0x5A);
}

static char qg_digit(DWORD value)
{
    return (char) (value < 10 ? '0' + value : 'A' + value - 10);
}

/* Which source column (@p row 0) or row (1) the pixel came from, or '?'. */
static char qg_decode(DWORD pixel, int row)
{
    DWORD red = (pixel >> 16) & 0xFF;
    DWORD green = (pixel >> 8) & 0xFF;

    if ((pixel & 0xFF) != 0x5A || (red & 15) != 8 || (green & 15) != 8) {
        return '?';
    }
    return qg_digit(row ? green >> 4 : red >> 4);
}

static void qg_coded(HDC dc)
{
    long x;
    long y;

    for (y = 0; y < 8; y++) {
        for (x = 0; x < 16; x++) {
            SetPixel(dc, (int) x, (int) y, qg_code(x, y));
        }
    }
}

/* Two rows a line: each pixel's source column, then its source row. */
static void qg_flip_rows(const char *name)
{
    static const char *const keys[4] = {"x0", "y0", "x1", "y1"};
    char text[4][17];
    long y;

    for (y = 0; y < 8; y += 2) {
        long row;

        for (row = 0; row < 2; row++) {
            long x;

            for (x = 0; x < 16; x++) {
                DWORD pixel = qg_px[(y + row) * 16 + x];

                text[row * 2][x] = qg_decode(pixel, 0);
                text[row * 2 + 1][x] = qg_decode(pixel, 1);
            }
            text[row * 2][16] = '\0';
            text[row * 2 + 1][16] = '\0';
        }
        probe_start("fr");
        probe_str("f", name);
        probe_s32("y", y);
        for (row = 0; row < 4; row++) {
            probe_str(keys[row], text[row]);
        }
        probe_end();
    }
}

static void qg_flip_case(const QgFlip *flip)
{
    HBITMAP other = NULL;
    HDC source = qg_mem;
    int previous;
    BOOL answer;

    qg_canvas(16, 8, QG_WHITE);
    qg_coded(qg_mem);
    if (flip->other) {
        other = CreateCompatibleBitmap(qg_screen, 16, 8);
        SelectObject(qg_mem2, other);
        qg_coded(qg_mem2);
        source = qg_mem2;
        qg_fill(qg_mem, 0, 0, 16, 8, QG_WHITE);
    }
    previous = SetStretchBltMode(qg_mem, flip->mode);
    answer = StretchBlt(qg_mem, flip->dest_x, flip->dest_y, flip->dest_w, flip->dest_h, source,
                        flip->src_x, flip->src_y, flip->src_w, flip->src_h, SRCCOPY);
    SetStretchBltMode(qg_mem, previous);
    qg_read();
    probe_start("flip");
    probe_str("f", flip->name);
    probe_s32("r", (long) answer);
    probe_s32("m", flip->mode);
    probe_s32("prev", previous);
    probe_hex("crc", qg_crc());
    probe_end();
    qg_flip_rows(flip->name);
    qg_canvas_end();
    if (other != NULL) {
        SelectObject(qg_mem2, qg_mem2_default);
        DeleteObject(other);
    }
}

static void qg_flip_phase(void)
{
    DWORD index;

    qg_phase("flip");
    for (index = 0; index < sizeof(qg_flips) / sizeof(qg_flips[0]); index++) {
        if (qg_late("flip")) {
            return;
        }
        qg_flip_case(&qg_flips[index]);
    }
}

/* ---- Q100GBAD: what GDI cannot read or take, in children ---------------------------------- */

#define QG_BAD_PL_NULL 0
#define QG_BAD_PB_NULL 1
#define QG_BAD_PBT_NULL 2
#define QG_BAD_RGN_NULL 3
#define QG_BAD_PEN_NULL 4
#define QG_BAD_PEN_STYLES 5
#define QG_BAD_CLIP_BRUSH 6
#define QG_BAD_INVERT_BRUSH 7
#define QG_BAD_PL_NOACCESS 8
#define QG_BAD_RGN_NOACCESS 9
#define QG_BAD_PEN_NOACCESS 10
#define QG_BAD_PL_SHORT 11
#define QG_BAD_PL_COUNT 12
#define QG_BAD_PLT_COUNT 13
#define QG_BAD_PB_COUNT 14
#define QG_BAD_RGN_COUNT 15
#define QG_BAD_JUSTIFY_ZERO 16
#define QG_BAD_SCALE_TEXT 17
#define QG_BAD_SCALE_ANISO 18
#define QG_BAD_SCALE_ZERO_EXT 19
#define QG_BAD_ABC_REVERSED 20

/*
 * The safer first: null pointers, objects of the wrong kind, pages it cannot read; then point
 * arrays at the edge of a 64 KB segment and past what a 16-bit count holds; then what 16-bit
 * GDI may divide by zero for (no break characters, zero denominators, a zero window extent);
 * then GetCharABCWidthsA asked for C to A, a count of -1; a negative point count last.
 */
static const QgBad qg_bads[] = {
    {"plnull", QG_BAD_PL_NULL, 3},          {"pbnull", QG_BAD_PB_NULL, 4},
    {"pbtnull", QG_BAD_PBT_NULL, 3},        {"rgnnull", QG_BAD_RGN_NULL, 3},
    {"pennull", QG_BAD_PEN_NULL, 0},        {"penstyl", QG_BAD_PEN_STYLES, 2},
    {"eclbrush", QG_BAD_CLIP_BRUSH, 0},     {"invbrush", QG_BAD_INVERT_BRUSH, 0},
    {"plnoacc", QG_BAD_PL_NOACCESS, 3},     {"rgnnoacc", QG_BAD_RGN_NOACCESS, 3},
    {"pennoacc", QG_BAD_PEN_NOACCESS, 0},   {"plshort", QG_BAD_PL_SHORT, 200},
    {"pl16383", QG_BAD_PL_COUNT, 16383},    {"pl16384", QG_BAD_PL_COUNT, 16384},
    {"plt16383", QG_BAD_PLT_COUNT, 16383},  {"pb16381", QG_BAD_PB_COUNT, 16381},
    {"pb16384", QG_BAD_PB_COUNT, 16384},    {"rgn16384", QG_BAD_RGN_COUNT, 16384},
    {"pl16385", QG_BAD_PL_COUNT, 16385},    {"pl32767", QG_BAD_PL_COUNT, 32767},
    {"pl32768", QG_BAD_PL_COUNT, 32768},    {"pl65535", QG_BAD_PL_COUNT, 65535},
    {"pl65536", QG_BAD_PL_COUNT, 65536},    {"pl65537", QG_BAD_PL_COUNT, 65537},
    {"rgn65537", QG_BAD_RGN_COUNT, 65537},  {"tjzero", QG_BAD_JUSTIFY_ZERO, 0},
    {"scale0d", QG_BAD_SCALE_TEXT, 0},      {"scale0da", QG_BAD_SCALE_ANISO, 0},
    {"scale0na", QG_BAD_SCALE_ZERO_EXT, 0}, {"abcrev", QG_BAD_ABC_REVERSED, 0},
    {"plneg1", QG_BAD_PL_COUNT, -1},
};

/* Room for whatever GetCharABCWidthsA writes for a count of -1, until it faults. */
#define QG_ABC_ROOM 4096

static ABC qg_abc[QG_ABC_ROOM];

/* A page this process cannot read (NULL when VirtualAlloc refuses). */
static BYTE *qg_no_access(void)
{
    return (BYTE *) VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_NOACCESS);
}

/* @p count points that end where a page nobody can read begins. */
static POINT *qg_short_points(long count)
{
    BYTE *base = (BYTE *) VirtualAlloc(NULL, 8192, MEM_RESERVE, PAGE_NOACCESS);
    POINT *points;
    long k;

    if (base == NULL || VirtualAlloc(base, 4096, MEM_COMMIT, PAGE_READWRITE) == NULL) {
        return NULL;
    }
    points = (POINT *) (base + 4096 - count * (long) sizeof(POINT));
    for (k = 0; k < count; k++) {
        points[k] = qg_points[k];
    }
    return points;
}

/* Scaling @p kind's extents: zero denominators under MM_TEXT or MM_ANISOTROPIC, or a window
 * extent scaled to nothing; the extents and where 10,10 lands after. */
static void qg_bad_scale(const char *name, int kind)
{
    SIZE size;
    DWORD error;
    BOOL answer;

    if (kind != QG_BAD_SCALE_TEXT) {
        SetMapMode(qg_mem, MM_ANISOTROPIC);
        SetWindowExtEx(qg_mem, 10, 10, NULL);
        SetViewportExtEx(qg_mem, 20, 30, NULL);
    }
    size.cx = size.cy = -1;
    qg_arm();
    if (kind == QG_BAD_SCALE_ZERO_EXT) {
        answer = ScaleWindowExtEx(qg_mem, 0, 1, 0, 1, &size);
    } else {
        answer = ScaleViewportExtEx(qg_mem, 1, 0, 1, 0, &size);
    }
    error = GetLastError();
    qg_extent_line(name, qg_mem, 1, answer, error, &size);
    SetMapMode(qg_mem, MM_TEXT);
}

static void qg_bad_kid(DWORD which)
{
    const QgBad *bad;
    LOGBRUSH brush;
    HBRUSH object = NULL;
    HFONT font = NULL;
    HPEN pen = NULL;
    HRGN region = NULL;
    POINT *points;
    BYTE *page;
    long answer = 0;
    DWORD error;
    DWORD ink;
    DWORD index;
    long last;
    long drawn;
    SIZE size;
    int handle_kind = 0;

    if (which >= sizeof(qg_bads) / sizeof(qg_bads[0])) {
        ExitProcess(QG_KID_CODE | 0xFFFF);
    }
    bad = &qg_bads[which];
    qg_screen = GetDC(NULL);
    qg_mem = CreateCompatibleDC(qg_screen);
    qg_mem_default = (HBITMAP) GetCurrentObject(qg_mem, OBJ_BITMAP);
    qg_serpentine(QG_POINTS);
    drawn = bad->count > 0 && bad->count <= 65537 ? bad->count : 1;
    if (bad->what == QG_BAD_PLT_COUNT) {
        drawn = bad->count + 1;
    }
    if (bad->what == QG_BAD_JUSTIFY_ZERO) {
        drawn = QG_SERP * 16;
    }
    qg_canvas(QG_SERP, qg_serp_rows(drawn), QG_WHITE);
    brush.lbStyle = BS_SOLID;
    brush.lbColor = QG_BLACK;
    brush.lbHatch = 0;
    page = qg_no_access();
    if (bad->what == QG_BAD_CLIP_BRUSH || bad->what == QG_BAD_INVERT_BRUSH) {
        object = CreateSolidBrush(QG_BLUE);
    }
    if (bad->what == QG_BAD_JUSTIFY_ZERO || bad->what == QG_BAD_ABC_REVERSED) {
        font = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, "Arial");
        SelectObject(qg_mem, font);
        for (index = 0; index < QG_ABC_ROOM; index++) {
            qg_abc[index].abcA = -99;
            qg_abc[index].abcB = 99;
            qg_abc[index].abcC = -99;
        }
    }
    if (bad->what >= QG_BAD_SCALE_TEXT && bad->what <= QG_BAD_SCALE_ZERO_EXT) {
        qg_bad_scale(bad->name, bad->what);
    }
    qg_arm();
    switch (bad->what) {
    case QG_BAD_PL_NULL:
        answer = Polyline(qg_mem, NULL, (int) bad->count);
        break;
    case QG_BAD_PB_NULL:
        answer = PolyBezier(qg_mem, NULL, (DWORD) bad->count);
        break;
    case QG_BAD_PBT_NULL:
        answer = PolyBezierTo(qg_mem, NULL, (DWORD) bad->count);
        break;
    case QG_BAD_RGN_NULL:
        region = CreatePolygonRgn(NULL, (int) bad->count, ALTERNATE);
        handle_kind = 1;
        break;
    case QG_BAD_PEN_NULL:
        pen = ExtCreatePen(QG_GEO, 5, NULL, 0, NULL);
        handle_kind = 2;
        break;
    case QG_BAD_PEN_STYLES:
        pen = ExtCreatePen(PS_GEOMETRIC | PS_USERSTYLE, 3, &brush, (DWORD) bad->count, NULL);
        handle_kind = 2;
        break;
    case QG_BAD_CLIP_BRUSH:
        answer = ExtSelectClipRgn(qg_mem, (HRGN) object, RGN_AND);
        break;
    case QG_BAD_INVERT_BRUSH:
        answer = InvertRgn(qg_mem, (HRGN) object);
        break;
    case QG_BAD_PL_NOACCESS:
        answer = Polyline(qg_mem, (const POINT *) page, (int) bad->count);
        break;
    case QG_BAD_RGN_NOACCESS:
        region = CreatePolygonRgn((const POINT *) page, (int) bad->count, ALTERNATE);
        handle_kind = 1;
        break;
    case QG_BAD_PEN_NOACCESS:
        pen = ExtCreatePen(QG_GEO, 5, (const LOGBRUSH *) page, 0, NULL);
        handle_kind = 2;
        break;
    case QG_BAD_PL_SHORT:
        points = qg_short_points(100);
        answer = Polyline(qg_mem, points, (int) bad->count);
        break;
    case QG_BAD_PLT_COUNT:
        MoveToEx(qg_mem, qg_points[0].x, qg_points[0].y, NULL);
        answer = PolylineTo(qg_mem, qg_points + 1, (DWORD) bad->count);
        break;
    case QG_BAD_PB_COUNT:
        answer = PolyBezier(qg_mem, qg_points, (DWORD) bad->count);
        break;
    case QG_BAD_RGN_COUNT:
        qg_ring(bad->count);
        region = CreatePolygonRgn(qg_points, (int) bad->count, ALTERNATE);
        handle_kind = 1;
        break;
    case QG_BAD_JUSTIFY_ZERO:
        answer = SetTextJustification(qg_mem, 10, 0);
        break;
    case QG_BAD_ABC_REVERSED:
        answer = GetCharABCWidthsA(qg_mem, 'C', 'A', qg_abc);
        break;
    case QG_BAD_SCALE_TEXT:
    case QG_BAD_SCALE_ANISO:
    case QG_BAD_SCALE_ZERO_EXT:
        answer = 1;
        break;
    default:
        answer = Polyline(qg_mem, qg_points, (int) bad->count);
        break;
    }
    error = GetLastError();
    probe_start("bad");
    probe_str("f", bad->name);
    probe_s32("n", bad->count);
    if (handle_kind == 1) {
        probe_set("h", region);
    } else if (handle_kind == 2) {
        probe_set("h", pen);
    } else {
        probe_s32("r", answer);
    }
    qg_error(error);
    probe_set("page", page);
    probe_end();
    if (bad->what == QG_BAD_CLIP_BRUSH) {
        qg_clip_lines(bad->name, qg_mem);
    }
    if (bad->what == QG_BAD_JUSTIFY_ZERO) {
        size.cx = -1;
        answer = TextOutA(qg_mem, 0, 0, "ab cd ef", 8);
        GetTextExtentPoint32A(qg_mem, "ab cd ef", 8, &size);
        probe_start("badtx");
        probe_str("f", bad->name);
        probe_s32("out", answer);
        probe_s32("cx", size.cx);
        probe_end();
    }
    if (bad->what == QG_BAD_ABC_REVERSED) {
        DWORD changed = 0;

        for (index = 0; index < QG_ABC_ROOM; index++) {
            if (qg_abc[index].abcA != -99 || qg_abc[index].abcB != 99 ||
                qg_abc[index].abcC != -99) {
                changed = index + 1;
            }
        }
        probe_start("badabc");
        probe_str("f", bad->name);
        probe_u32("upto", changed);
        probe_end();
    }
    if (region != NULL) {
        qg_region_lines(bad->name, region);
        DeleteObject(region);
    }
    if (pen != NULL) {
        DeleteObject(pen);
    }
    SelectClipRgn(qg_mem, NULL);
    SelectObject(qg_mem, GetStockObject(SYSTEM_FONT));
    if (font != NULL) {
        DeleteObject(font);
    }
    if (object != NULL) {
        DeleteObject(object);
    }
    qg_read();
    qg_serp_ink(drawn, &ink, &last);
    probe_start("badpx");
    probe_str("f", bad->name);
    probe_u32("ink", ink);
    probe_s32("last", last);
    probe_hex("crc", qg_crc());
    probe_end();
    qg_canvas_end();
    ExitProcess(QG_KID_CODE | which);
}

static void qg_bad_phase(void)
{
    DWORD index;

    qg_phase("bad");
    for (index = 0; index < sizeof(qg_bads) / sizeof(qg_bads[0]); index++) {
        PROCESS_INFORMATION process;
        char arguments[40];
        DWORD length;
        DWORD waited;
        DWORD code = 0;

        if (qg_late("bad")) {
            return;
        }
        lstrcpyA(arguments, QG_WORD_BAD " " QG_WORD_KID " ");
        length = (DWORD) lstrlenA(arguments);
        probe_format_hex(arguments, length, index);
        probe_start("kid");
        probe_str("f", qg_bads[index].name);
        probe_end();
        if (!probe_spawn_self(arguments, &process)) {
            probe_start("kidend");
            probe_str("f", qg_bads[index].name);
            probe_str("spawn", "failed");
            probe_end();
            continue;
        }
        waited = WaitForSingleObject(process.hProcess, QG_KID_WAIT_MS);
        if (waited != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, QG_KID_WAIT_MS);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        probe_start("kidend");
        probe_str("f", qg_bads[index].name);
        probe_u32("stopped", waited != WAIT_OBJECT_0);
        probe_hex("code", code);
        probe_end();
    }
}

/* ---- the program ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    int mode;

    probe_no_fault_box();
    if (probe_has_argument(QG_WORD_SHAPES)) {
        qg_id = QG_ID_SHAPES;
        mode = 1;
    } else if (probe_has_argument(QG_WORD_CLIPS)) {
        qg_id = QG_ID_CLIPS;
        mode = 2;
    } else if (probe_has_argument(QG_WORD_BAD)) {
        qg_id = QG_ID_BAD;
        mode = 3;
    } else {
        qg_id = QG_ID_LINES;
        mode = 0;
    }
    probe_begin(qg_id);
    if (mode == 3 && probe_has_argument(QG_WORD_KID)) {
        qg_bad_kid(probe_argument_hex(QG_WORD_KID));
    }
    probe_in_init(qg_id);
    qg_started = GetTickCount();
    qg_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    qg_screen = GetDC(NULL);
    qg_mem = CreateCompatibleDC(qg_screen);
    qg_mem2 = CreateCompatibleDC(qg_screen);
    qg_mem_default = (HBITMAP) GetCurrentObject(qg_mem, OBJ_BITMAP);
    qg_mem2_default = (HBITMAP) GetCurrentObject(qg_mem2, OBJ_BITMAP);

    switch (mode) {
    case 1:
        qg_round_phase();
        qg_pen_phase();
        qg_polygon_phase();
        qg_flood_phase();
        break;
    case 2:
        qg_eclip_phase();
        qg_cpath_phase();
        qg_scale_phase();
        qg_flip_phase();
        break;
    case 3:
        qg_bad_phase();
        break;
    default:
        qg_rop_phase();
        qg_count_phase();
        qg_curve_phase();
        qg_arc_phase();
        break;
    }

    DeleteDC(qg_mem);
    DeleteDC(qg_mem2);
    ReleaseDC(NULL, qg_screen);
    qg_pump();
    probe_env("end");
    probe_finish();
}
