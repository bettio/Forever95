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
 * Palettes and device-independent bitmaps as Paint, MFC and COMCTL32 use them
 * on a True Colour screen, where Q34BMP and Q52BMP2 left the rules to the SDK.
 * Three entries, chosen by a word:
 *
 *   Q100PAL  /ppal  CreatePalette with 0 to 4096 entries and five versions,
 *            each entry's flags read back; SetPaletteEntries and
 *            GetPaletteEntries past the end and on the default palette (read
 *            only: the stock palette is everybody's); ResizePalette larger,
 *            smaller, to 0 and past 1024, and of a halftone palette;
 *            GetNearestPaletteIndex for colours that tell a sum of squares
 *            from other distances, for ties among equal entries and against
 *            the default and halftone palettes; PALETTEINDEX and PALETTERGB
 *            in SetPixel, pens, brushes and text with and without a palette
 *            selected and realized, in an 8-bit section and on the screen;
 *            GetSystemPaletteEntries' 256 entries on a screen with no
 *            palette; CreateHalftonePalette for no DC, the screen and two
 *            memory DCs, every entry.
 *   Q100PDIB /pdib  CreateDIBitmap's depth for nine headers in six DCs (a
 *            fresh memory DC among them), with CBM_INIT's pixels, fdwInit's
 *            other bits and headers it should refuse; the bitmap
 *            CreateCompatibleBitmap makes from a DC holding each kind of DIB
 *            section (GetObjectA's DIBSECTION: depth, the height's sign, the
 *            masks, its bits' row order and colour table); CreateDCA and
 *            CreateICA with "DISPLAY" and other names, and drawing through the
 *            display DC onto this probe's own window; well-formed RLE8 and
 *            RLE4 pictures through the four calls that take a DIB.
 *   Q100PBAD /pbad  for the throwaway copy T2 only, each case in a child of
 *            its own ("/pbad /pkid N"): CreatePalette with no structure and
 *            16384 or 65535 entries, ResizePalette and SetPaletteEntries on
 *            the default palette (everybody's: put back after),
 *            GetNearestPaletteIndex of a brush, CreateDIBitmap with headers it
 *            cannot read, and RLE streams that end inside a run, a literal or
 *            a delta, lack the end mark, run past their row or past their
 *            buffer: bad input to 16-bit GDI, the worst last.
 *
 * Colours are RRGGBB; a picture's pixels are letters, '0' to 'F' for the
 * table's entries, '.' for the colour it was filled with first and '?' for
 * any other. The last error is read right after each call.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define QP_ID_PAL "Q100PAL"
#define QP_ID_DIB "Q100PDIB"
#define QP_ID_BAD "Q100PBAD"

/* probe_has_argument matches substrings: no word here is part of another. */
#define QP_WORD_PAL "/ppal"
#define QP_WORD_DIB "/pdib"
#define QP_WORD_BAD "/pbad"
#define QP_WORD_KID "/pkid"

#define QP_CLASS "W95T_Q100P"
#define QP_SENTINEL 0x7070UL
#define QP_KID_CODE 0x70000000UL
#define QP_KID_WAIT_MS 3000
#define QP_LATE_MS 30000
#define QP_ENTRIES 65536
#define QP_WIN_X 380
#define QP_WIN_Y 320

/* qp_index_line's mark for a colour no SetPixel answered. */
#define QP_NOT_SET 0xFFFFFFFEUL

/* Pixels nothing drew keep this; no table here holds it. */
#define QP_UNTOUCHED RGB(0x13, 0x57, 0x9B)

typedef struct QpPalette
{
    WORD version;
    WORD count;
    PALETTEENTRY entries[QP_ENTRIES];
} QpPalette;

typedef struct QpInfo
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[256];
} QpInfo;

typedef struct QpFields
{
    BITMAPINFOHEADER header;
    DWORD masks[3];
} QpFields;

typedef struct QpCore
{
    BITMAPCOREHEADER header;
    RGBTRIPLE colours[2];
} QpCore;

typedef struct QpQuery
{
    BYTE red;
    BYTE green;
    BYTE blue;
} QpQuery;

typedef struct QpBad
{
    const char *name;
    int what;
} QpBad;

/* ---- state ------------------------------------------------------------------------------ */

static const char *qp_id;
static HINSTANCE qp_instance;
static HDC qp_screen;
static HDC qp_mem;
static HDC qp_mem2;
static HBITMAP qp_mem_default;
static HBITMAP qp_mem2_default;
static DWORD qp_started;
static int qp_late_said;
static HWND qp_win;
static QpPalette qp_log;
static PALETTEENTRY qp_read[QP_ENTRIES];
static QpInfo qp_info;
static QpInfo qp_read_info;
static DIBSECTION qp_section;
static DWORD qp_px[64];
static BYTE qp_bits[256];

/* ---- helpers ---------------------------------------------------------------------------- */

static void qp_arm(void)
{
    SetLastError(QP_SENTINEL);
}

static void qp_error(DWORD error)
{
    if (error == QP_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void qp_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int qp_late(const char *at)
{
    if (GetTickCount() - qp_started < QP_LATE_MS) {
        return 0;
    }
    if (!qp_late_said) {
        probe_start("late");
        probe_str("at", at);
        probe_end();
        qp_late_said = 1;
    }
    return 1;
}

static DWORD qp_rgb(COLORREF colour)
{
    return ((DWORD) GetRValue(colour) << 16) | ((DWORD) GetGValue(colour) << 8) |
           (DWORD) GetBValue(colour);
}

static void qp_hex(char *out, DWORD value, int digits)
{
    static const char table[] = "0123456789ABCDEF";
    int index;

    for (index = 0; index < digits; index++) {
        out[index] = table[(value >> (4 * (digits - 1 - index))) & 0xF];
    }
}

/* "|key=RRGGBB" for a COLORREF, "invalid" for CLR_INVALID. */
static void qp_colour(const char *key, COLORREF colour)
{
    char text[8];

    if (colour == CLR_INVALID) {
        probe_str(key, "invalid");
        return;
    }
    qp_hex(text, qp_rgb(colour), 6);
    text[6] = '\0';
    probe_str(key, text);
}

/* An entry as RRGGBBFF: its colour and its flags. */
static void qp_entry_text(char *out, const PALETTEENTRY *entry)
{
    qp_hex(out, ((DWORD) entry->peRed << 24) | ((DWORD) entry->peGreen << 16) |
                    ((DWORD) entry->peBlue << 8) | (DWORD) entry->peFlags,
           8);
}

/* @p count entries, nine a line in three values. */
static void qp_entry_lines(const char *name, const PALETTEENTRY *entries, DWORD count)
{
    static const char *const keys[3] = {"e0", "e1", "e2"};
    char text[3][25];
    DWORD at;

    for (at = 0; at < count; at += 9) {
        DWORD value;

        probe_start("ent");
        probe_str("f", name);
        probe_u32("at", at);
        for (value = 0; value < 3 && at + value * 3 < count; value++) {
            DWORD index;
            DWORD used = 0;

            for (index = 0; index < 3 && at + value * 3 + index < count; index++) {
                qp_entry_text(text[value] + used, &entries[at + value * 3 + index]);
                used += 8;
            }
            text[value][used] = '\0';
            probe_str(keys[value], text[value]);
        }
        probe_end();
    }
}

static void qp_set_entry(PALETTEENTRY *entry, int red, int green, int blue, int flags)
{
    entry->peRed = (BYTE) red;
    entry->peGreen = (BYTE) green;
    entry->peBlue = (BYTE) blue;
    entry->peFlags = (BYTE) flags;
}

static void qp_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;

    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void qp_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static HPALETTE qp_make(DWORD count, WORD version)
{
    qp_log.version = version;
    qp_log.count = (WORD) count;
    return CreatePalette((LOGPALETTE *) &qp_log);
}

static WORD qp_count_of(HPALETTE palette)
{
    WORD count = 0;

    if (palette != NULL) {
        GetObjectA(palette, sizeof(count), &count);
    }
    return count;
}

static LRESULT CALLBACK qp_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* A white popup at a fixed place, above every other window. */
static HWND qp_window(long width, long height)
{
    WNDCLASSA wc;
    HWND window;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qp_window_proc;
    wc.hInstance = qp_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = QP_CLASS;
    RegisterClassA(&wc);
    window = CreateWindowExA(WS_EX_TOPMOST, QP_CLASS, "", WS_POPUP | WS_VISIBLE, QP_WIN_X,
                             QP_WIN_Y, width, height, NULL, NULL, qp_instance, NULL);
    UpdateWindow(window);
    qp_pump();
    return window;
}


/* A window case's precondition: the window up, where it was put, and in front at its middle
 * (top 1, or 2 when a child of it is). */
static void qp_window_line(const char *name, HWND window)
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

/* ---- pictures --------------------------------------------------------------------------- */

/* Sixteen colours no two alike, for the RLE pictures and the depth cases. */
static const COLORREF qp_table16[16] = {
    RGB(0, 0, 0),       RGB(0xFF, 0xFF, 0xFF), RGB(0xC0, 0x10, 0x10), RGB(0x10, 0xC0, 0x10),
    RGB(0x10, 0x10, 0xC0), RGB(0xC0, 0xC0, 0x10), RGB(0x10, 0xC0, 0xC0), RGB(0xC0, 0x10, 0xC0),
    RGB(0x80, 0x40, 0x20), RGB(0x20, 0x80, 0x40), RGB(0x40, 0x20, 0x80), RGB(0x60, 0x60, 0x60),
    RGB(0xA0, 0xA0, 0xA0), RGB(0xE0, 0x80, 0x30), RGB(0x30, 0xE0, 0x80), RGB(0x80, 0x30, 0xE0),
};

/* A 24-bit canvas of @p width by @p height in qp_mem, filled with QP_UNTOUCHED. */
static HBITMAP qp_canvas(long width, long height)
{
    HBITMAP bitmap = CreateCompatibleBitmap(qp_screen, width, height);

    SelectObject(qp_mem, bitmap);
    qp_fill(qp_mem, 0, 0, width, height, QP_UNTOUCHED);
    return bitmap;
}

static void qp_canvas_end(HBITMAP bitmap)
{
    SelectObject(qp_mem, qp_mem_default);
    DeleteObject(bitmap);
}

/* @p bitmap's pixels into qp_px, 0x00RRGGBB, top row first; it must not be selected. */
static int qp_grab(HBITMAP bitmap, long width, long height)
{
    long index;
    int lines;

    for (index = 0; index < width * height && index < 64; index++) {
        qp_px[index] = 0x00FF00FFUL;
    }
    probe_zero(&qp_read_info.header, sizeof(qp_read_info.header));
    qp_read_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qp_read_info.header.biWidth = width;
    qp_read_info.header.biHeight = -height;
    qp_read_info.header.biPlanes = 1;
    qp_read_info.header.biBitCount = 32;
    qp_read_info.header.biCompression = BI_RGB;
    lines = GetDIBits(qp_screen, bitmap, 0, (UINT) height, qp_px, (BITMAPINFO *) &qp_read_info,
                      DIB_RGB_COLORS);
    for (index = 0; index < width * height && index < 64; index++) {
        qp_px[index] &= 0x00FFFFFFUL;
    }
    return lines;
}

static char qp_letter(DWORD pixel)
{
    static const char letters[] = "0123456789ABCDEF";
    DWORD index;

    if (pixel == qp_rgb(QP_UNTOUCHED)) {
        return '.';
    }
    for (index = 0; index < 16; index++) {
        if (pixel == qp_rgb(qp_table16[index])) {
            return letters[index];
        }
    }
    return '?';
}

/* The canvas just grabbed, a row a value, as table letters. */
static void qp_letters(const char *name, int lines, long width, long height)
{
    static const char *const keys[4] = {"r0", "r1", "r2", "r3"};
    char text[4][17];
    long y;

    probe_start("rp");
    probe_str("f", name);
    probe_s32("rd", lines);
    for (y = 0; y < height && y < 4; y++) {
        long x;

        for (x = 0; x < width && x < 16; x++) {
            text[y][x] = qp_letter(qp_px[y * width + x]);
        }
        text[y][x] = '\0';
        probe_str(keys[y], text[y]);
    }
    probe_end();
}

/* ---- Q100PAL: making palettes ---------------------------------------------------------------- */

static void qp_make_phase(void)
{
    static const DWORD counts[] = {0, 1, 16, 256, 257, 1024, 1025, 4096};
    static const WORD versions[] = {0x300, 0, 0x100, 0x400, 0xFFFF};
    static const int flags[7] = {0, PC_RESERVED, PC_EXPLICIT, PC_NOCOLLAPSE, 0x08, 0x80, 0xFF};
    char in_text[16];
    char out_text[16];
    HPALETTE palette;
    DWORD error;
    DWORD index;

    qp_phase("make");
    for (index = 0; index < QP_ENTRIES; index++) {
        qp_set_entry(&qp_log.entries[index], (int) (index & 255), (int) ((index >> 2) & 255),
                     (int) ((index * 3) & 255), 0);
    }
    for (index = 0; index < sizeof(counts) / sizeof(counts[0]); index++) {
        UINT total = 0;
        UINT read = 0;
        char first[10];
        char last[10];

        qp_arm();
        palette = qp_make(counts[index], 0x300);
        error = GetLastError();
        first[0] = last[0] = '\0';
        if (palette != NULL) {
            total = GetPaletteEntries(palette, 0, 0, NULL);
            probe_zero(qp_read, sizeof(qp_read[0]) * 4096);
            read = GetPaletteEntries(palette, 0, counts[index] > 4096 ? 4096 : counts[index],
                                     qp_read);
            if (read > 0) {
                qp_entry_text(first, &qp_read[0]);
                qp_entry_text(last, &qp_read[read - 1]);
                first[8] = last[8] = '\0';
            }
        }
        probe_start("pmake");
        probe_u32("n", counts[index]);
        probe_set("h", palette);
        qp_error(error);
        probe_u32("obj", qp_count_of(palette));
        probe_u32("cnt", total);
        probe_u32("read", read);
        probe_hex("crc", probe_crc32(0, qp_read, read * sizeof(PALETTEENTRY)));
        probe_str("e0", first);
        probe_str("el", last);
        probe_end();
        if (palette != NULL) {
            DeleteObject(palette);
        }
    }
    for (index = 0; index < sizeof(versions) / sizeof(versions[0]); index++) {
        qp_arm();
        palette = qp_make(4, versions[index]);
        error = GetLastError();
        probe_start("pver");
        probe_hex("v", versions[index]);
        probe_set("h", palette);
        qp_error(error);
        probe_u32("obj", qp_count_of(palette));
        probe_end();
        if (palette != NULL) {
            DeleteObject(palette);
        }
    }
    for (index = 0; index < 7; index++) {
        qp_set_entry(&qp_log.entries[index], 0x10 * (int) index, 0x20, 0x30, flags[index]);
        qp_hex(in_text + index * 2, (DWORD) flags[index], 2);
    }
    in_text[14] = '\0';
    palette = qp_make(7, 0x300);
    probe_zero(qp_read, sizeof(qp_read[0]) * 8);
    if (palette != NULL) {
        GetPaletteEntries(palette, 0, 7, qp_read);
    }
    for (index = 0; index < 7; index++) {
        qp_hex(out_text + index * 2, qp_read[index].peFlags, 2);
    }
    out_text[14] = '\0';
    probe_start("pflag");
    probe_set("h", palette);
    probe_str("in", in_text);
    probe_str("out", out_text);
    probe_end();
    if (palette != NULL) {
        qp_entry_lines("flags", qp_read, 7);
        DeleteObject(palette);
    }
}

/* ---- Q100PAL: entries past the end, the default palette, resizing -------------------------- */

static void qp_range_line(const char *name, UINT answer, DWORD error, HPALETTE palette)
{
    probe_start("prange");
    probe_str("f", name);
    probe_u32("r", answer);
    qp_error(error);
    probe_end();
    if (palette != NULL) {
        UINT count = qp_count_of(palette);

        probe_zero(qp_read, sizeof(qp_read[0]) * 40);
        GetPaletteEntries(palette, 0, count > 40 ? 40 : count, qp_read);
        qp_entry_lines(name, qp_read, count > 40 ? 40 : count);
    }
}

static void qp_range_phase(void)
{
    static const PALETTEENTRY fresh[5] = {{0xA1, 0xA2, 0xA3, 0}, {0xB1, 0xB2, 0xB3, 0},
                                          {0xC1, 0xC2, 0xC3, 0}, {0xD1, 0xD2, 0xD3, 0},
                                          {0xE1, 0xE2, 0xE3, 0}};
    HPALETTE stock = (HPALETTE) GetStockObject(DEFAULT_PALETTE);
    HPALETTE palette;
    HPALETTE halftone;
    PALETTEENTRY spare[8];
    UINT answer;
    DWORD error;
    DWORD index;

    qp_phase("range");
    for (index = 0; index < 4; index++) {
        qp_set_entry(&qp_log.entries[index], 0x11 * (int) (index + 1), 0x22, 0x33, 0);
    }
    palette = qp_make(4, 0x300);
    if (palette == NULL) {
        probe_start("prange");
        probe_str("make", "null");
        probe_end();
        return;
    }
    qp_arm();
    answer = SetPaletteEntries(palette, 2, 5, fresh);
    error = GetLastError();
    qp_range_line("set2x5", answer, error, palette);
    qp_arm();
    answer = SetPaletteEntries(palette, 4, 1, fresh);
    error = GetLastError();
    qp_range_line("set4x1", answer, error, NULL);
    qp_arm();
    answer = GetPaletteEntries(palette, 3, 5, spare);
    error = GetLastError();
    qp_range_line("get3x5", answer, error, NULL);
    qp_arm();
    answer = GetPaletteEntries(palette, 4, 1, spare);
    error = GetLastError();
    qp_range_line("get4x1", answer, error, NULL);
    qp_arm();
    answer = GetPaletteEntries(palette, 5, 1, spare);
    error = GetLastError();
    qp_range_line("get5x1", answer, error, NULL);
    qp_arm();
    answer = GetPaletteEntries(stock, 0, 256, qp_read);
    error = GetLastError();
    probe_start("pdef");
    probe_u32("r", answer);
    qp_error(error);
    probe_u32("obj", qp_count_of(stock));
    probe_u32("cnt", GetPaletteEntries(stock, 0, 0, NULL));
    probe_end();
    qp_entry_lines("default", qp_read, answer > 256 ? 256 : answer);

    qp_arm();
    answer = (UINT) ResizePalette(palette, 8);
    error = GetLastError();
    qp_range_line("rsz8", answer, error, palette);
    qp_arm();
    answer = (UINT) ResizePalette(palette, 2);
    error = GetLastError();
    qp_range_line("rsz2", answer, error, palette);
    qp_arm();
    answer = (UINT) ResizePalette(palette, 6);
    error = GetLastError();
    qp_range_line("rsz6", answer, error, palette);
    qp_arm();
    answer = (UINT) ResizePalette(palette, 0);
    error = GetLastError();
    qp_range_line("rsz0", answer, error, palette);
    qp_arm();
    answer = (UINT) ResizePalette(palette, 1025);
    error = GetLastError();
    probe_start("prange");
    probe_str("f", "rsz1025");
    probe_u32("r", answer);
    qp_error(error);
    probe_u32("obj", qp_count_of(palette));
    probe_end();
    DeleteObject(palette);
    halftone = CreateHalftonePalette(qp_screen);
    if (halftone != NULL) {
        UINT before = qp_count_of(halftone);

        qp_arm();
        answer = (UINT) ResizePalette(halftone, 30);
        error = GetLastError();
        probe_start("prange");
        probe_str("f", "rszhalf");
        probe_u32("before", before);
        probe_u32("r", answer);
        qp_error(error);
        probe_u32("obj", qp_count_of(halftone));
        probe_end();
        DeleteObject(halftone);
    }
}

/* ---- Q100PAL: GetNearestPaletteIndex ------------------------------------------------------- */

/* Against black, a sum of squares picks 4, of absolute values 0, the largest difference 3. */
static const QpQuery qp_metric[8] = {{10, 0, 0}, {7, 7, 0},       {0, 0, 12},   {6, 6, 6},
                                     {0, 9, 4},  {200, 200, 200}, {255, 0, 255}, {0, 255, 0}};
static const QpQuery qp_ties1[4] = {{0, 0, 20}, {0, 20, 0}, {20, 0, 0}, {0, 20, 0}};
static const QpQuery qp_ties2[3] = {{20, 0, 0}, {0, 20, 0}, {0, 0, 20}};
static const QpQuery qp_twins[2] = {{50, 50, 50}, {50, 50, 50}};

static const QpQuery qp_queries[16] = {
    {0, 0, 0},       {5, 5, 5},     {12, 0, 0},      {8, 8, 8},
    {0, 10, 10},     {9, 3, 3},     {3, 9, 3},       {3, 3, 9},
    {100, 100, 100}, {128, 128, 128}, {255, 255, 255}, {0, 128, 0},
    {128, 0, 128},   {6, 6, 0},     {0, 6, 6},       {2, 8, 2},
};
static const QpQuery qp_tie_queries[8] = {{0, 0, 0},   {0, 10, 0},  {10, 10, 0}, {10, 0, 10},
                                          {0, 10, 10}, {10, 10, 10}, {50, 50, 50}, {5, 5, 5}};

static HPALETTE qp_palette_of(const QpQuery *colours, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        qp_set_entry(&qp_log.entries[index], colours[index].red, colours[index].green,
                     colours[index].blue, 0);
    }
    return qp_make(count, 0x300);
}

/* Each query's index, two hex digits, 'XX' for CLR_INVALID; two values of eight. */
static void qp_near_line(const char *name, HPALETTE palette, const QpQuery *queries,
                         DWORD count)
{
    char text[2][17];
    DWORD index;

    for (index = 0; index < count && index < 16; index++) {
        UINT nearest = GetNearestPaletteIndex(
            palette, RGB(queries[index].red, queries[index].green, queries[index].blue));
        char *at = text[index / 8] + (index % 8) * 2;

        if (nearest == CLR_INVALID) {
            at[0] = 'X';
            at[1] = 'X';
        } else {
            qp_hex(at, nearest, 2);
        }
    }
    text[0][count < 8 ? count * 2 : 16] = '\0';
    text[1][count > 8 ? (count - 8) * 2 : 0] = '\0';
    probe_start("near");
    probe_str("p", name);
    probe_set("h", palette);
    probe_str("q0", text[0]);
    if (count > 8) {
        probe_str("q1", text[1]);
    }
    probe_end();
}

static void qp_near_phase(void)
{
    HPALETTE palette;
    HPALETTE halftone;
    UINT answer;
    DWORD error;

    qp_phase("near");
    palette = qp_palette_of(qp_metric, 8);
    qp_near_line("metric", palette, qp_queries, 16);
    probe_start("nearx");
    probe_hex("pidx3", GetNearestPaletteIndex(palette, PALETTEINDEX(3)));
    probe_hex("prgb", GetNearestPaletteIndex(palette, PALETTERGB(9, 3, 3)));
    probe_hex("pidx9", GetNearestPaletteIndex(palette, PALETTEINDEX(9)));
    probe_end();
    if (palette != NULL) {
        DeleteObject(palette);
    }
    palette = qp_palette_of(qp_ties1, 4);
    qp_near_line("ties1", palette, qp_tie_queries, 8);
    if (palette != NULL) {
        DeleteObject(palette);
    }
    palette = qp_palette_of(qp_ties2, 3);
    qp_near_line("ties2", palette, qp_tie_queries, 8);
    if (palette != NULL) {
        DeleteObject(palette);
    }
    palette = qp_palette_of(qp_twins, 2);
    qp_near_line("twins", palette, qp_tie_queries, 8);
    if (palette != NULL) {
        DeleteObject(palette);
    }
    qp_near_line("default", (HPALETTE) GetStockObject(DEFAULT_PALETTE), qp_queries, 16);
    halftone = CreateHalftonePalette(qp_screen);
    qp_near_line("half", halftone, qp_queries, 16);
    if (halftone != NULL) {
        DeleteObject(halftone);
    }
    qp_arm();
    answer = GetNearestPaletteIndex(NULL, RGB(0, 0, 0));
    error = GetLastError();
    probe_start("nearbad");
    probe_str("f", "null");
    probe_hex("r", answer);
    qp_error(error);
    probe_end();
}

/* ---- Q100PAL: PALETTEINDEX in a DC --------------------------------------------------------- */

/* @p set is SetPixel's answer, or 0xFFFFFFFE where nothing was set by SetPixel. */
static void qp_index_line(const char *where, const char *what, COLORREF asked, COLORREF set,
                          COLORREF got)
{
    probe_start("pidx");
    probe_str("dc", where);
    probe_str("f", what);
    probe_hex("c", asked);
    if (set != QP_NOT_SET) {
        qp_colour("set", set);
    }
    qp_colour("get", got);
    probe_end();
}

/* SetPixel of each index at its own place in @p dc's first row. */
static void qp_index_pixels(const char *where, HDC dc, const DWORD *indexes, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        COLORREF asked = PALETTEINDEX((WORD) indexes[index]);
        COLORREF set = SetPixel(dc, (int) index, 0, asked);

        qp_index_line(where, "px", asked, set, GetPixel(dc, (int) index, 0));
    }
}

/* A pen, a brush, text and background colours given by index, with @p dc's palette. */
static void qp_index_tools(const char *where, HDC dc)
{
    HPEN pen = CreatePen(PS_SOLID, 1, PALETTEINDEX(4));
    HBRUSH brush = CreateSolidBrush(PALETTEINDEX(2));
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RECT rect;
    COLORREF previous;

    MoveToEx(dc, 0, 1, NULL);
    LineTo(dc, 4, 1);
    qp_index_line(where, "pen", PALETTEINDEX(4), QP_NOT_SET, GetPixel(dc, 1, 1));
    rect.left = 0;
    rect.top = 2;
    rect.right = 4;
    rect.bottom = 3;
    FillRect(dc, &rect, brush);
    qp_index_line(where, "brush", PALETTEINDEX(2), QP_NOT_SET, GetPixel(dc, 1, 2));
    previous = SetTextColor(dc, PALETTEINDEX(5));
    probe_start("pidxc");
    probe_str("dc", where);
    probe_hex("text", GetTextColor(dc));
    probe_end();
    SetTextColor(dc, previous);
    previous = SetBkColor(dc, PALETTEINDEX(6));
    probe_start("pidxc");
    probe_str("dc", where);
    probe_hex("bk", GetBkColor(dc));
    probe_end();
    SetBkColor(dc, previous);
    SelectObject(dc, old_pen);
    DeleteObject(pen);
    DeleteObject(brush);
}

static void qp_index_phase(void)
{
    static const DWORD plain[7] = {0, 3, 7, 12, 19, 20, 255};
    static const DWORD chosen[5] = {0, 3, 7, 8, 255};
    HPALETTE palette = qp_palette_of(qp_metric, 8);
    HPALETTE old;
    HBITMAP canvas;
    HBITMAP section;
    BYTE *bits = NULL;
    COLORREF set;
    HDC dc;
    UINT realized;
    DWORD index;

    qp_phase("pindex");
    canvas = qp_canvas(16, 4);
    qp_index_pixels("def", qp_mem, plain, 7);
    qp_index_tools("def", qp_mem);
    old = SelectPalette(qp_mem, palette, FALSE);
    qp_index_pixels("sel", qp_mem, chosen, 5);
    qp_index_tools("sel", qp_mem);
    set = SetPixel(qp_mem, 9, 0, PALETTERGB(9, 3, 3));
    qp_index_line("sel", "prgb", PALETTERGB(9, 3, 3), set, GetPixel(qp_mem, 9, 0));
    qp_index_line("sel", "near", RGB(9, 3, 3), QP_NOT_SET,
                  GetNearestColor(qp_mem, RGB(9, 3, 3)));
    realized = RealizePalette(qp_mem);
    probe_start("preal");
    probe_str("dc", "mem");
    probe_u32("r", realized);
    probe_set("old", old);
    probe_end();
    qp_index_pixels("real", qp_mem, chosen, 5);
    SelectPalette(qp_mem, old, FALSE);
    qp_canvas_end(canvas);

    probe_zero(&qp_info, sizeof(qp_info));
    qp_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qp_info.header.biWidth = 8;
    qp_info.header.biHeight = -2;
    qp_info.header.biPlanes = 1;
    qp_info.header.biBitCount = 8;
    qp_info.header.biCompression = BI_RGB;
    for (index = 0; index < 256; index++) {
        qp_info.colours[index].rgbRed = (BYTE) (255 - index);
        qp_info.colours[index].rgbGreen = (BYTE) index;
        qp_info.colours[index].rgbBlue = (BYTE) (index / 2);
    }
    section = CreateDIBSection(qp_screen, (BITMAPINFO *) &qp_info, DIB_RGB_COLORS,
                               (VOID **) &bits, NULL, 0);
    if (section != NULL && bits != NULL) {
        SelectObject(qp_mem, section);
        old = SelectPalette(qp_mem, palette, FALSE);
        set = SetPixel(qp_mem, 0, 0, PALETTEINDEX(2));
        GdiFlush();
        probe_start("pidx8");
        probe_u32("byte", bits[0]);
        qp_colour("set", set);
        qp_colour("get", GetPixel(qp_mem, 0, 0));
        probe_end();
        SelectPalette(qp_mem, old, FALSE);
        SelectObject(qp_mem, qp_mem_default);
    }
    if (section != NULL) {
        DeleteObject(section);
    }

    qp_win = qp_window(32, 8);
    qp_window_line("w", qp_win);
    dc = GetDC(qp_win);
    old = SelectPalette(dc, palette, FALSE);
    realized = RealizePalette(dc);
    probe_start("preal");
    probe_str("dc", "win");
    probe_u32("r", realized);
    probe_set("old", old);
    probe_end();
    qp_index_pixels("win", dc, chosen, 5);
    SelectPalette(dc, old, FALSE);
    ReleaseDC(qp_win, dc);
    DestroyWindow(qp_win);
    qp_win = NULL;
    qp_pump();
    if (palette != NULL) {
        DeleteObject(palette);
    }
}

/* ---- Q100PAL: CreateHalftonePalette ---------------------------------------------------------- */

static void qp_half_line(const char *name, HDC dc, int entries)
{
    HPALETTE halftone;
    DWORD error;
    UINT count = 0;

    qp_arm();
    halftone = CreateHalftonePalette(dc);
    error = GetLastError();
    if (halftone != NULL) {
        count = GetPaletteEntries(halftone, 0, 256, qp_read);
    }
    probe_start("half");
    probe_str("f", name);
    probe_set("h", halftone);
    qp_error(error);
    probe_u32("obj", qp_count_of(halftone));
    probe_u32("n", count);
    probe_hex("crc", probe_crc32(0, qp_read, count * sizeof(PALETTEENTRY)));
    probe_end();
    if (entries && count != 0) {
        qp_entry_lines(name, qp_read, count > 256 ? 256 : count);
    }
    if (halftone != NULL) {
        DeleteObject(halftone);
    }
}

static void qp_half_phase(void)
{
    HDC fresh = CreateCompatibleDC(qp_screen);
    HGDIOBJ fresh_default = GetCurrentObject(fresh, OBJ_BITMAP);
    HBITMAP section;
    void *bits = NULL;
    DWORD index;
    DWORD error;
    UINT count;
    UINT asked;

    qp_phase("half");
    probe_zero(qp_read, sizeof(qp_read[0]) * 256);
    qp_arm();
    count = GetSystemPaletteEntries(qp_screen, 0, 256, qp_read);
    error = GetLastError();
    asked = GetSystemPaletteEntries(qp_screen, 0, 0, NULL);
    probe_start("syspal");
    probe_u32("r", count);
    qp_error(error);
    probe_u32("n0", asked);
    probe_hex("crc", probe_crc32(0, qp_read, (count > 256 ? 256 : count) * sizeof(PALETTEENTRY)));
    probe_end();
    qp_entry_lines("syspal", qp_read, count > 256 ? 256 : count);
    qp_half_line("null", NULL, 1);
    qp_half_line("screen", qp_screen, 1);
    qp_half_line("fresh", fresh, 0);
    probe_zero(&qp_info, sizeof(qp_info));
    qp_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qp_info.header.biWidth = 4;
    qp_info.header.biHeight = 4;
    qp_info.header.biPlanes = 1;
    qp_info.header.biBitCount = 8;
    qp_info.header.biCompression = BI_RGB;
    for (index = 0; index < 256; index++) {
        qp_info.colours[index].rgbRed = (BYTE) index;
        qp_info.colours[index].rgbGreen = (BYTE) index;
        qp_info.colours[index].rgbBlue = (BYTE) index;
    }
    section = CreateDIBSection(qp_screen, (BITMAPINFO *) &qp_info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (section != NULL) {
        SelectObject(fresh, section);
        qp_half_line("dib8", fresh, 0);
        SelectObject(fresh, fresh_default);
    }
    DeleteDC(fresh);
    if (section != NULL) {
        DeleteObject(section);
    }
}

/* ---- Q100PDIB: CreateDIBitmap ------------------------------------------------------------- */

#define QP_DC_FRESH 0
#define QP_DC_SCREEN 1
#define QP_DC_NULL 2
#define QP_DC_MEM24 3
#define QP_DC_MEM8 4
#define QP_DC_MONO 5

static const char *const qp_dc_names[6] = {"fresh", "screen", "null", "mem24", "mem8", "mono"};

#define QP_HD_1 0
#define QP_HD_1C 1
#define QP_HD_4 2
#define QP_HD_8 3
#define QP_HD_24 4
#define QP_HD_32 5
#define QP_HD_CORE 6
#define QP_HD_24T 7
#define QP_HD_1W 8

static const char *const qp_header_names[9] = {"h1", "h1c", "h4", "h8", "h24", "h32", "core",
                                               "h24t", "h1w"};

static QpCore qp_core;

/* A 4x2 DIB of each kind in qp_info and qp_bits, its pixels table entries 0, 9, 12, 15 over
 * 15, 12, 9, 0 where the depth allows, the same colours spelled out at 24 and 32 bits; the
 * 1-bit ones 1010 over 0101, their tables black and white, red and blue, or white and black. */
static const BITMAPINFO *qp_header(int which)
{
    static const BYTE order[8] = {0, 9, 12, 15, 15, 12, 9, 0};
    DWORD index;

    probe_zero(&qp_info, sizeof(qp_info));
    probe_zero(qp_bits, sizeof(qp_bits));
    qp_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qp_info.header.biWidth = 4;
    qp_info.header.biHeight = which == QP_HD_24T ? -2 : 2;
    qp_info.header.biPlanes = 1;
    qp_info.header.biCompression = BI_RGB;
    for (index = 0; index < 16; index++) {
        qp_info.colours[index].rgbRed = GetRValue(qp_table16[index]);
        qp_info.colours[index].rgbGreen = GetGValue(qp_table16[index]);
        qp_info.colours[index].rgbBlue = GetBValue(qp_table16[index]);
    }
    switch (which) {
    case QP_HD_1:
    case QP_HD_1C:
    case QP_HD_1W:
        qp_info.header.biBitCount = 1;
        if (which == QP_HD_1C) {
            qp_info.colours[0] = qp_info.colours[2];
            qp_info.colours[1] = qp_info.colours[4];
        } else if (which == QP_HD_1W) {
            qp_info.colours[0] = qp_info.colours[1];
            qp_info.colours[1].rgbRed = 0;
            qp_info.colours[1].rgbGreen = 0;
            qp_info.colours[1].rgbBlue = 0;
        }
        /* Rows are bottom up: the first is the picture's second row. */
        qp_bits[0] = 0x50;
        qp_bits[4] = 0xA0;
        break;
    case QP_HD_4:
        qp_info.header.biBitCount = 4;
        qp_bits[0] = 0xFC;
        qp_bits[1] = 0x90;
        qp_bits[4] = 0x09;
        qp_bits[5] = 0xCF;
        break;
    case QP_HD_8:
        qp_info.header.biBitCount = 8;
        for (index = 0; index < 4; index++) {
            qp_bits[index] = order[4 + index];
            qp_bits[4 + index] = order[index];
        }
        break;
    case QP_HD_CORE:
        probe_zero(&qp_core, sizeof(qp_core));
        qp_core.header.bcSize = sizeof(BITMAPCOREHEADER);
        qp_core.header.bcWidth = 4;
        qp_core.header.bcHeight = 2;
        qp_core.header.bcPlanes = 1;
        qp_core.header.bcBitCount = 1;
        qp_core.colours[1].rgbtRed = 0xFF;
        qp_core.colours[1].rgbtGreen = 0xFF;
        qp_core.colours[1].rgbtBlue = 0xFF;
        qp_bits[0] = 0x50;
        qp_bits[4] = 0xA0;
        return (const BITMAPINFO *) &qp_core;
    default:
        qp_info.header.biBitCount = (WORD) (which == QP_HD_32 ? 32 : 24);
        for (index = 0; index < 8; index++) {
            /* Top-down rows for h24t, bottom-up otherwise: the picture is the same. */
            DWORD row = which == QP_HD_24T ? index / 4 : 1 - index / 4;
            DWORD stride = which == QP_HD_32 ? 16 : 12;
            DWORD size = which == QP_HD_32 ? 4 : 3;
            BYTE *pixel = qp_bits + row * stride + (index % 4) * size;
            COLORREF colour = qp_table16[order[index]];

            pixel[0] = GetBValue(colour);
            pixel[1] = GetGValue(colour);
            pixel[2] = GetRValue(colour);
        }
        break;
    }
    return (const BITMAPINFO *) &qp_info;
}

static HDC qp_dc_of(int which, HBITMAP *made)
{
    void *bits = NULL;
    HDC dc;

    *made = NULL;
    switch (which) {
    case QP_DC_SCREEN:
        return qp_screen;
    case QP_DC_NULL:
        return NULL;
    default:
        break;
    }
    dc = CreateCompatibleDC(qp_screen);
    if (which == QP_DC_MEM24) {
        *made = CreateCompatibleBitmap(qp_screen, 8, 8);
    } else if (which == QP_DC_MONO) {
        *made = CreateBitmap(8, 8, 1, 1, NULL);
    } else if (which == QP_DC_MEM8) {
        QpInfo *info = &qp_read_info;
        DWORD index;

        probe_zero(info, sizeof(*info));
        info->header.biSize = sizeof(BITMAPINFOHEADER);
        info->header.biWidth = 8;
        info->header.biHeight = 8;
        info->header.biPlanes = 1;
        info->header.biBitCount = 8;
        info->header.biCompression = BI_RGB;
        for (index = 0; index < 256; index++) {
            info->colours[index].rgbRed = (BYTE) index;
            info->colours[index].rgbGreen = (BYTE) (index ^ 0x55);
            info->colours[index].rgbBlue = (BYTE) (255 - index);
        }
        *made = CreateDIBSection(qp_screen, (BITMAPINFO *) info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    if (*made != NULL) {
        SelectObject(dc, *made);
    }
    return dc;
}

static void qp_dc_done(int which, HDC dc, HBITMAP made)
{
    if (which == QP_DC_SCREEN || which == QP_DC_NULL) {
        return;
    }
    DeleteDC(dc);
    if (made != NULL) {
        DeleteObject(made);
    }
}

/* What CreateDIBitmap made: its type, GetObjectA's size and BITMAP. */
static void qp_bitmap_line(const char *tag, const char *dc_name, const char *header_name,
                           HBITMAP bitmap, DWORD error)
{
    BITMAP info;
    int size = 0;

    probe_zero(&info, sizeof(info));
    if (bitmap != NULL) {
        size = GetObjectA(bitmap, 0, NULL);
        GetObjectA(bitmap, sizeof(info), &info);
    }
    probe_start(tag);
    probe_str("dc", dc_name);
    probe_str("hd", header_name);
    probe_set("r", bitmap);
    qp_error(error);
    probe_u32("t", bitmap != NULL ? GetObjectType(bitmap) : 0);
    probe_s32("sz", size);
    probe_point("wh", info.bmWidth, info.bmHeight);
    probe_u32("bpp", info.bmBitsPixel);
    probe_u32("pl", info.bmPlanes);
    probe_s32("wb", info.bmWidthBytes);
    probe_set("bits", info.bmBits);
    probe_end();
}

/* The made bitmap's pixels, through a memory DC it can be selected into. */
static void qp_bitmap_pixels(const char *name, HBITMAP bitmap)
{
    char rows[2][25];
    long x;
    long y;

    if (bitmap == NULL || SelectObject(qp_mem2, bitmap) == NULL) {
        probe_start("cpx");
        probe_str("f", name);
        probe_str("sel", "null");
        probe_end();
        return;
    }
    for (y = 0; y < 2; y++) {
        for (x = 0; x < 4; x++) {
            qp_hex(rows[y] + x * 6, qp_rgb(GetPixel(qp_mem2, (int) x, (int) y)), 6);
        }
        rows[y][24] = '\0';
    }
    SelectObject(qp_mem2, qp_mem2_default);
    probe_start("cpx");
    probe_str("f", name);
    probe_str("r0", rows[0]);
    probe_str("r1", rows[1]);
    probe_end();
}

static void qp_cdib_phase(void)
{
    static const DWORD odd_init[2] = {2, 6};
    int dc_kind;
    int header;
    DWORD index;

    qp_phase("cdib");
    for (dc_kind = QP_DC_FRESH; dc_kind <= QP_DC_MONO; dc_kind++) {
        HBITMAP made;
        HDC dc = qp_dc_of(dc_kind, &made);

        for (header = QP_HD_1; header <= QP_HD_1W; header++) {
            const BITMAPINFO *info = qp_header(header);
            HBITMAP bitmap;
            DWORD error;

            if (qp_late("cdib")) {
                qp_dc_done(dc_kind, dc, made);
                return;
            }
            qp_arm();
            bitmap = CreateDIBitmap(dc, &info->bmiHeader, 0, NULL, NULL, 0);
            error = GetLastError();
            qp_bitmap_line("cdib", qp_dc_names[dc_kind], qp_header_names[header], bitmap, error);
            if (bitmap != NULL) {
                DeleteObject(bitmap);
            }
            if (dc_kind > QP_DC_NULL) {
                continue;
            }
            info = qp_header(header);
            qp_arm();
            bitmap = CreateDIBitmap(dc, &info->bmiHeader, CBM_INIT, qp_bits, info, DIB_RGB_COLORS);
            error = GetLastError();
            qp_bitmap_line("cdibi", qp_dc_names[dc_kind], qp_header_names[header], bitmap, error);
            qp_bitmap_pixels(qp_header_names[header], bitmap);
            if (bitmap != NULL) {
                DeleteObject(bitmap);
            }
        }
        qp_dc_done(dc_kind, dc, made);
    }
    for (index = 0; index < 2; index++) {
        const BITMAPINFO *info = qp_header(QP_HD_8);
        HBITMAP bitmap;
        DWORD error;

        qp_arm();
        bitmap = CreateDIBitmap(qp_screen, &info->bmiHeader, odd_init[index], qp_bits, info,
                                DIB_RGB_COLORS);
        error = GetLastError();
        qp_bitmap_line("cdibx", index == 0 ? "init2" : "init6", "h8", bitmap, error);
        qp_bitmap_pixels(index == 0 ? "init2" : "init6", bitmap);
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
    }
    for (index = 0; index < 5; index++) {
        static const char *const names[5] = {"bc2", "planes2", "size20", "w0", "h0"};
        BITMAPINFO *info = (BITMAPINFO *) qp_header(QP_HD_8);
        HBITMAP bitmap;
        DWORD error;

        if (index == 0) {
            info->bmiHeader.biBitCount = 2;
        } else if (index == 1) {
            info->bmiHeader.biPlanes = 2;
        } else if (index == 2) {
            info->bmiHeader.biSize = 20;
        } else if (index == 3) {
            info->bmiHeader.biWidth = 0;
        } else {
            info->bmiHeader.biHeight = 0;
        }
        qp_arm();
        bitmap = CreateDIBitmap(qp_screen, &info->bmiHeader, CBM_INIT, qp_bits, info,
                                DIB_RGB_COLORS);
        error = GetLastError();
        qp_bitmap_line("cdibv", names[index], "h8", bitmap, error);
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
    }
}

/* ---- Q100PDIB: a bitmap compatible with a DC holding a section ------------------------------- */

#define QP_SEC_16F 0
#define QP_SEC_16 1
#define QP_SEC_8 2
#define QP_SEC_24T 3
#define QP_SEC_32 4
#define QP_SEC_32FT 5
#define QP_SEC_4 6
#define QP_SEC_1 7

static const char *const qp_section_names[8] = {"s16f", "s16", "s8", "s24t", "s32", "s32ft", "s4",
                                                "s1"};

static HBITMAP qp_section_of(int which)
{
    QpFields *fields = (QpFields *) &qp_info;
    void *bits = NULL;
    DWORD index;

    probe_zero(&qp_info, sizeof(qp_info));
    qp_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qp_info.header.biWidth = 5;
    qp_info.header.biHeight = which == QP_SEC_24T || which == QP_SEC_32FT ? -3 : 3;
    qp_info.header.biPlanes = 1;
    qp_info.header.biCompression = BI_RGB;
    for (index = 0; index < 256; index++) {
        qp_info.colours[index].rgbRed = (BYTE) index;
        qp_info.colours[index].rgbGreen = (BYTE) (index * 3);
        qp_info.colours[index].rgbBlue = (BYTE) (255 - index);
    }
    switch (which) {
    case QP_SEC_16F:
        qp_info.header.biBitCount = 16;
        qp_info.header.biCompression = BI_BITFIELDS;
        fields->masks[0] = 0xF800;
        fields->masks[1] = 0x07E0;
        fields->masks[2] = 0x001F;
        break;
    case QP_SEC_16:
        qp_info.header.biBitCount = 16;
        break;
    case QP_SEC_8:
        qp_info.header.biBitCount = 8;
        break;
    case QP_SEC_24T:
        qp_info.header.biBitCount = 24;
        break;
    case QP_SEC_32:
        qp_info.header.biBitCount = 32;
        break;
    case QP_SEC_32FT:
        qp_info.header.biBitCount = 32;
        qp_info.header.biCompression = BI_BITFIELDS;
        fields->masks[0] = 0xFF0000;
        fields->masks[1] = 0x00FF00;
        fields->masks[2] = 0x0000FF;
        break;
    case QP_SEC_4:
        qp_info.header.biBitCount = 4;
        break;
    default:
        qp_info.header.biBitCount = 1;
        break;
    }
    return CreateDIBSection(qp_screen, (BITMAPINFO *) &qp_info, DIB_RGB_COLORS, &bits, NULL, 0);
}

/* GetObjectA's DIBSECTION of @p bitmap, on two lines. */
static void qp_section_lines(const char *tag, const char *name, HBITMAP bitmap)
{
    int size;
    int got;

    probe_zero(&qp_section, sizeof(qp_section));
    size = bitmap != NULL ? GetObjectA(bitmap, 0, NULL) : 0;
    got = bitmap != NULL ? GetObjectA(bitmap, sizeof(qp_section), &qp_section) : 0;
    probe_start(tag);
    probe_str("f", name);
    probe_set("h", bitmap);
    probe_s32("sz", size);
    probe_s32("got", got);
    probe_u32("bpp", qp_section.dsBm.bmBitsPixel);
    probe_s32("wb", qp_section.dsBm.bmWidthBytes);
    probe_point("wh", qp_section.dsBm.bmWidth, qp_section.dsBm.bmHeight);
    probe_set("bits", qp_section.dsBm.bmBits);
    probe_end();
    probe_start("sec2");
    probe_str("f", name);
    probe_s32("ht", qp_section.dsBmih.biHeight);
    probe_u32("bc", qp_section.dsBmih.biBitCount);
    probe_u32("comp", qp_section.dsBmih.biCompression);
    probe_u32("img", qp_section.dsBmih.biSizeImage);
    probe_u32("clr", qp_section.dsBmih.biClrUsed);
    probe_hex("m0", qp_section.dsBitfields[0]);
    probe_hex("m1", qp_section.dsBitfields[1]);
    probe_hex("m2", qp_section.dsBitfields[2]);
    probe_end();
}

/* Where SetPixel's two pixels landed in the bits: the first and the last twelve bytes. */
static void qp_section_bytes(const char *name)
{
    const BYTE *bits = (const BYTE *) qp_section.dsBm.bmBits;
    DWORD size = (DWORD) qp_section.dsBm.bmWidthBytes * (DWORD) qp_section.dsBm.bmHeight;
    char head[25];
    char tail[25];
    DWORD index;

    if (bits == NULL || size < 12) {
        return;
    }
    for (index = 0; index < 12; index++) {
        qp_hex(head + index * 2, bits[index], 2);
        qp_hex(tail + index * 2, bits[size - 12 + index], 2);
    }
    head[24] = '\0';
    tail[24] = '\0';
    probe_start("secb");
    probe_str("f", name);
    probe_str("head", head);
    probe_str("tail", tail);
    probe_end();
}

static void qp_csec_phase(void)
{
    static RGBQUAD table[256];
    int which;

    qp_phase("csec");
    for (which = QP_SEC_16F; which <= QP_SEC_1; which++) {
        HBITMAP section = qp_section_of(which);
        HBITMAP compatible;
        DWORD error;
        UINT colours;

        if (qp_late("csec")) {
            return;
        }
        qp_section_lines("sec", qp_section_names[which], section);
        if (section == NULL) {
            continue;
        }
        SelectObject(qp_mem, section);
        colours = GetDIBColorTable(qp_mem, 0, 256, table);
        probe_start("sect");
        probe_str("f", qp_section_names[which]);
        probe_u32("n", colours);
        probe_hex("crc", probe_crc32(0, table, colours * sizeof(RGBQUAD)));
        probe_end();
        qp_arm();
        compatible = CreateCompatibleBitmap(qp_mem, 6, 4);
        error = GetLastError();
        probe_start("csec");
        probe_str("f", qp_section_names[which]);
        probe_set("r", compatible);
        qp_error(error);
        probe_u32("t", compatible != NULL ? GetObjectType(compatible) : 0);
        probe_end();
        if (compatible != NULL) {
            qp_section_lines("csec1", qp_section_names[which], compatible);
            if (SelectObject(qp_mem2, compatible) != NULL) {
                SetPixel(qp_mem2, 0, 0, RGB(0x11, 0x22, 0x33));
                SetPixel(qp_mem2, 5, 3, RGB(0x44, 0x55, 0x66));
                GdiFlush();
                colours = GetDIBColorTable(qp_mem2, 0, 256, table);
                probe_start("csect");
                probe_str("f", qp_section_names[which]);
                probe_u32("n", colours);
                probe_hex("crc", probe_crc32(0, table, colours * sizeof(RGBQUAD)));
                probe_end();
                SelectObject(qp_mem2, qp_mem2_default);
                qp_section_lines("csec2", qp_section_names[which], compatible);
                qp_section_bytes(qp_section_names[which]);
            }
            DeleteObject(compatible);
        }
        SelectObject(qp_mem, qp_mem_default);
        DeleteObject(section);
    }
}

/* ---- Q100PDIB: CreateDCA("DISPLAY") ------------------------------------------------------ */

static void qp_display_lines(const char *name, HDC dc, DWORD error)
{
    RECT box;
    POINT origin;
    int clip;

    probe_start("disp");
    probe_str("f", name);
    probe_set("h", dc);
    qp_error(error);
    probe_u32("t", dc != NULL ? GetObjectType(dc) : 0);
    probe_end();
    if (dc == NULL) {
        return;
    }
    probe_start("disp2");
    probe_str("f", name);
    probe_s32("bpp", GetDeviceCaps(dc, BITSPIXEL));
    probe_s32("pl", GetDeviceCaps(dc, PLANES));
    probe_s32("hres", GetDeviceCaps(dc, HORZRES));
    probe_s32("vres", GetDeviceCaps(dc, VERTRES));
    probe_s32("tech", GetDeviceCaps(dc, TECHNOLOGY));
    probe_hex("rc", (DWORD) GetDeviceCaps(dc, RASTERCAPS));
    probe_end();
    box.left = box.top = box.right = box.bottom = -1;
    origin.x = origin.y = -1;
    clip = GetClipBox(dc, &box);
    GetDCOrgEx(dc, &origin);
    probe_start("disp3");
    probe_str("f", name);
    probe_s32("clip", clip);
    probe_rect("box", &box);
    probe_point("org", origin.x, origin.y);
    probe_s32("mm", GetMapMode(dc));
    probe_u32("bmt", GetCurrentObject(dc, OBJ_BITMAP) != NULL
                         ? GetObjectType(GetCurrentObject(dc, OBJ_BITMAP))
                         : 0);
    probe_end();
}

static void qp_display_phase(void)
{
    HDC display;
    HDC other;
    HDC info;
    HDC window_dc;
    RECT rect;
    COLORREF set;
    COLORREF through;
    DWORD error;

    qp_phase("display");
    qp_win = qp_window(32, 16);
    qp_window_line("w", qp_win);
    qp_arm();
    display = CreateDCA("DISPLAY", NULL, NULL, NULL);
    error = GetLastError();
    qp_display_lines("upper", display, error);
    qp_arm();
    other = CreateDCA("display", NULL, NULL, NULL);
    error = GetLastError();
    qp_display_lines("lower", other, error);
    probe_start("dispeq");
    probe_u32("same", display != NULL && display == other);
    probe_end();
    if (other != NULL) {
        probe_start("dispdel");
        probe_str("f", "lower");
        probe_s32("r", DeleteDC(other));
        probe_end();
    }
    qp_arm();
    other = CreateDCA("DISPLAY", "DISPLAY", NULL, NULL);
    error = GetLastError();
    qp_display_lines("twice", other, error);
    if (other != NULL) {
        DeleteDC(other);
    }
    qp_arm();
    other = CreateDCA(NULL, "DISPLAY", NULL, NULL);
    error = GetLastError();
    qp_display_lines("device", other, error);
    if (other != NULL) {
        DeleteDC(other);
    }
    qp_arm();
    other = CreateDCA("NOSUCHDV", NULL, NULL, NULL);
    error = GetLastError();
    qp_display_lines("nosuch", other, error);
    if (other != NULL) {
        DeleteDC(other);
    }
    qp_arm();
    info = CreateICA("DISPLAY", NULL, NULL, NULL);
    error = GetLastError();
    qp_display_lines("ic", info, error);
    if (info != NULL) {
        qp_arm();
        set = SetPixel(info, QP_WIN_X + 1, QP_WIN_Y + 1, RGB(255, 0, 0));
        error = GetLastError();
        window_dc = GetDC(qp_win);
        through = GetPixel(window_dc, 1, 1);
        ReleaseDC(qp_win, window_dc);
        probe_start("dispic");
        qp_colour("set", set);
        qp_error(error);
        qp_colour("screen", through);
        probe_end();
        DeleteDC(info);
    }
    if (display != NULL) {
        HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));

        set = SetPixel(display, QP_WIN_X + 2, QP_WIN_Y + 2, RGB(255, 0, 0));
        through = GetPixel(display, QP_WIN_X + 2, QP_WIN_Y + 2);
        window_dc = GetDC(qp_win);
        probe_start("disppx");
        qp_colour("set", set);
        qp_colour("get", through);
        qp_colour("win", GetPixel(window_dc, 2, 2));
        probe_end();
        rect.left = QP_WIN_X + 4;
        rect.top = QP_WIN_Y + 4;
        rect.right = QP_WIN_X + 12;
        rect.bottom = QP_WIN_Y + 8;
        probe_start("dispfill");
        probe_s32("r", FillRect(display, &rect, blue));
        qp_colour("win", GetPixel(window_dc, 6, 6));
        qp_colour("out", GetPixel(window_dc, 14, 6));
        probe_end();
        ReleaseDC(qp_win, window_dc);
        DeleteObject(blue);
        probe_start("dispdel");
        probe_str("f", "upper");
        probe_s32("r", DeleteDC(display));
        probe_end();
    }
    InvalidateRect(qp_win, NULL, TRUE);
    UpdateWindow(qp_win);
    DestroyWindow(qp_win);
    qp_win = NULL;
    qp_pump();
}

/* ---- RLE pictures, whole and cut ----------------------------------------------------------- */

/* 8x4, bottom row first: a run of 1s; a literal 2 3 4 5 and a run of four 6s; two 7s, a delta
 * three right, three 8s; four 9s; the end. Each row ends with 00 00 but the last. */
static const BYTE qp_rle8[] = {
    0x08, 0x01, 0x00, 0x00,                                     /* row 0 */
    0x00, 0x04, 0x02, 0x03, 0x04, 0x05, 0x04, 0x06, 0x00, 0x00, /* row 1 */
    0x02, 0x07, 0x00, 0x02, 0x03, 0x00, 0x03, 0x08, 0x00, 0x00, /* row 2 */
    0x04, 0x09, 0x00, 0x01,                                     /* row 3, the end */
};

/* 8x2: a run of alternating 1 and 2; a literal 3 4 5 6 7 0 and a run of 8, 9; the end. */
static const BYTE qp_rle4[] = {
    0x08, 0x12, 0x00, 0x00, 0x00, 0x06, 0x34, 0x56, 0x70, 0x00, 0x02, 0x89, 0x00, 0x01,
};

static void qp_rle_header(int four, DWORD size)
{
    DWORD index;

    probe_zero(&qp_info, sizeof(qp_info));
    qp_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qp_info.header.biWidth = 8;
    qp_info.header.biHeight = four ? 2 : 4;
    qp_info.header.biPlanes = 1;
    qp_info.header.biBitCount = (WORD) (four ? 4 : 8);
    qp_info.header.biCompression = four ? BI_RLE4 : BI_RLE8;
    qp_info.header.biSizeImage = size;
    qp_info.header.biClrUsed = 16;
    for (index = 0; index < 16; index++) {
        qp_info.colours[index].rgbRed = GetRValue(qp_table16[index]);
        qp_info.colours[index].rgbGreen = GetGValue(qp_table16[index]);
        qp_info.colours[index].rgbBlue = GetBValue(qp_table16[index]);
    }
}

#define QP_RLE_TODEV 0
#define QP_RLE_STRETCH 1
#define QP_RLE_SETDIB 2
#define QP_RLE_CREATE 3

static const char *const qp_rle_calls[4] = {"todev", "stretch", "setdib", "create"};

/* @p stream of @p size bytes drawn by @p call into an 8x4 canvas, then its letters. */
static void qp_rle_draw(const char *name, int call, int four, const BYTE *stream, DWORD size)
{
    HBITMAP canvas = qp_canvas(8, 4);
    HBITMAP made = NULL;
    long height = four ? 2 : 4;
    int answer = 0;
    DWORD error;
    int lines;

    qp_rle_header(four, size);
    qp_arm();
    switch (call) {
    case QP_RLE_TODEV:
        answer = SetDIBitsToDevice(qp_mem, 0, 0, 8, (DWORD) height, 0, 0, 0, (UINT) height,
                                   stream, (BITMAPINFO *) &qp_info, DIB_RGB_COLORS);
        break;
    case QP_RLE_STRETCH:
        answer = StretchDIBits(qp_mem, 0, 0, 8, height, 0, 0, 8, height, stream,
                               (BITMAPINFO *) &qp_info, DIB_RGB_COLORS, SRCCOPY);
        break;
    case QP_RLE_SETDIB:
        SelectObject(qp_mem, qp_mem_default);
        answer = SetDIBits(qp_screen, canvas, 0, (UINT) height, stream, (BITMAPINFO *) &qp_info,
                           DIB_RGB_COLORS);
        SelectObject(qp_mem, canvas);
        break;
    default:
        made = CreateDIBitmap(qp_screen, &qp_info.header, CBM_INIT, stream,
                              (BITMAPINFO *) &qp_info, DIB_RGB_COLORS);
        answer = made != NULL;
        if (made != NULL) {
            HDC source = CreateCompatibleDC(qp_screen);

            SelectObject(source, made);
            BitBlt(qp_mem, 0, 0, 8, height, source, 0, 0, SRCCOPY);
            DeleteDC(source);
            DeleteObject(made);
        }
        break;
    }
    error = GetLastError();
    SelectObject(qp_mem, qp_mem_default);
    lines = qp_grab(canvas, 8, 4);
    probe_start("rle");
    probe_str("f", name);
    probe_str("call", qp_rle_calls[call]);
    probe_u32("size", size);
    probe_s32("r", answer);
    qp_error(error);
    probe_end();
    qp_letters(name, lines, 8, 4);
    DeleteObject(canvas);
}

static void qp_rle_phase(void)
{
    int call;

    qp_phase("rle");
    for (call = QP_RLE_TODEV; call <= QP_RLE_CREATE; call++) {
        qp_rle_draw("rle8", call, 0, qp_rle8, sizeof(qp_rle8));
        qp_rle_draw("rle4", call, 1, qp_rle4, sizeof(qp_rle4));
    }
}

/* ---- Q100PBAD: what 16-bit GDI should refuse, in children --------------------------------- */

#define QP_BAD_PAL_NULL 0
#define QP_BAD_PAL_16K 1
#define QP_BAD_PAL_64K 2
#define QP_BAD_RESIZE_DEFAULT 3
#define QP_BAD_SET_DEFAULT 4
#define QP_BAD_NEAR_BRUSH 5
#define QP_BAD_HEADER_NULL 6
#define QP_BAD_HEADER_NOACCESS 7
#define QP_BAD_INFO_NOACCESS 8
#define QP_BAD_RLE_WHOLE 9
#define QP_BAD_RLE_NO_END 10
#define QP_BAD_RLE_RUN 11
#define QP_BAD_RLE_LITERAL 12
#define QP_BAD_RLE_DELTA 13
#define QP_BAD_RLE_RUN_STRETCH 14
#define QP_BAD_RLE_RUN_SETDIB 15
#define QP_BAD_RLE_RUN_CREATE 16
#define QP_BAD_RLE4_RUN 17
#define QP_BAD_RLE_WIDE 18
#define QP_BAD_RLE_PAST 19

/* Palettes first (the default one changed and put back), a brush given as a palette, headers
 * GDI32 cannot read; then RLE streams, the ones that may read or write out of bounds last. */
static const QpBad qp_bads[] = {
    {"palnull", QP_BAD_PAL_NULL},       {"pal16k", QP_BAD_PAL_16K},
    {"pal64k", QP_BAD_PAL_64K},         {"rszdef", QP_BAD_RESIZE_DEFAULT},
    {"setdef", QP_BAD_SET_DEFAULT},     {"nearbr", QP_BAD_NEAR_BRUSH},
    {"cdibnull", QP_BAD_HEADER_NULL},
    {"cdibna", QP_BAD_HEADER_NOACCESS}, {"cdibina", QP_BAD_INFO_NOACCESS},
    {"rleok", QP_BAD_RLE_WHOLE},        {"rlenoend", QP_BAD_RLE_NO_END},
    {"rlerun", QP_BAD_RLE_RUN},         {"rlelit", QP_BAD_RLE_LITERAL},
    {"rledel", QP_BAD_RLE_DELTA},       {"rlesdib", QP_BAD_RLE_RUN_STRETCH},
    {"rleset", QP_BAD_RLE_RUN_SETDIB},  {"rlecdib", QP_BAD_RLE_RUN_CREATE},
    {"rle4run", QP_BAD_RLE4_RUN},       {"rlewide", QP_BAD_RLE_WIDE},
    {"rlepast", QP_BAD_RLE_PAST},
};

/* The RLE8 stream cut: inside row 1's run of 6s (its count kept, its colour lost), inside row
 * 1's literal (two of four bytes), inside row 2's delta (one of two). */
#define QP_CUT_RUN 11
#define QP_CUT_LITERAL 8
#define QP_CUT_DELTA 19

static BYTE qp_stream[64];

static BYTE *qp_no_access(void)
{
    return (BYTE *) VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_NOACCESS);
}

/* The palette lines a palette case writes. */
static void qp_bad_palette(const char *name, HPALETTE palette, DWORD error, DWORD extra)
{
    probe_start("bad");
    probe_str("f", name);
    probe_set("h", palette);
    qp_error(error);
    probe_u32("obj", qp_count_of(palette));
    probe_u32("x", extra);
    probe_end();
}

static void qp_bad_kid(DWORD which)
{
    HPALETTE stock = (HPALETTE) GetStockObject(DEFAULT_PALETTE);
    PALETTEENTRY saved[20];
    const QpBad *bad;
    HPALETTE palette;
    HBITMAP bitmap;
    HBRUSH brush;
    BYTE *page;
    DWORD error;
    DWORD index;
    UINT answer;

    if (which >= sizeof(qp_bads) / sizeof(qp_bads[0])) {
        ExitProcess(QP_KID_CODE | 0xFFFF);
    }
    bad = &qp_bads[which];
    qp_screen = GetDC(NULL);
    qp_mem = CreateCompatibleDC(qp_screen);
    qp_mem_default = (HBITMAP) GetCurrentObject(qp_mem, OBJ_BITMAP);
    page = qp_no_access();
    for (index = 0; index < QP_ENTRIES; index++) {
        qp_set_entry(&qp_log.entries[index], (int) (index & 255), 0x40, 0x80, 0);
    }
    qp_arm();
    switch (bad->what) {
    case QP_BAD_PAL_NULL:
        palette = CreatePalette(NULL);
        qp_bad_palette(bad->name, palette, GetLastError(), 0);
        break;
    case QP_BAD_PAL_16K:
    case QP_BAD_PAL_64K:
        palette = qp_make(bad->what == QP_BAD_PAL_16K ? 16384 : 65535, 0x300);
        error = GetLastError();
        qp_bad_palette(bad->name, palette, error,
                       palette != NULL ? GetPaletteEntries(palette, 0, 0, NULL) : 0);
        break;
    case QP_BAD_RESIZE_DEFAULT:
        GetPaletteEntries(stock, 0, 20, saved);
        answer = (UINT) ResizePalette(stock, 30);
        error = GetLastError();
        qp_bad_palette(bad->name, stock, error, answer);
        ResizePalette(stock, 20);
        SetPaletteEntries(stock, 0, 20, saved);
        break;
    case QP_BAD_SET_DEFAULT:
        GetPaletteEntries(stock, 0, 20, saved);
        answer = SetPaletteEntries(stock, 0, 1, &qp_log.entries[7]);
        error = GetLastError();
        probe_zero(qp_read, sizeof(qp_read[0]) * 2);
        GetPaletteEntries(stock, 0, 1, qp_read);
        qp_bad_palette(bad->name, stock, error, answer);
        qp_entry_lines(bad->name, qp_read, 1);
        SetPaletteEntries(stock, 0, 20, saved);
        break;
    case QP_BAD_NEAR_BRUSH:
        brush = CreateSolidBrush(RGB(1, 2, 3));
        answer = GetNearestPaletteIndex((HPALETTE) brush, RGB(0, 0, 0));
        error = GetLastError();
        probe_start("bad");
        probe_str("f", bad->name);
        probe_hex("r", answer);
        qp_error(error);
        probe_end();
        DeleteObject(brush);
        break;
    case QP_BAD_HEADER_NULL:
    case QP_BAD_HEADER_NOACCESS:
    case QP_BAD_INFO_NOACCESS:
        qp_header(QP_HD_8);
        if (bad->what == QP_BAD_HEADER_NULL) {
            bitmap = CreateDIBitmap(qp_screen, NULL, 0, NULL, NULL, 0);
        } else if (bad->what == QP_BAD_HEADER_NOACCESS) {
            bitmap = CreateDIBitmap(qp_screen, (const BITMAPINFOHEADER *) page, 0, NULL, NULL, 0);
        } else {
            bitmap = CreateDIBitmap(qp_screen, &qp_info.header, CBM_INIT, qp_bits,
                                    (const BITMAPINFO *) page, DIB_RGB_COLORS);
        }
        error = GetLastError();
        probe_start("bad");
        probe_str("f", bad->name);
        probe_set("h", bitmap);
        qp_error(error);
        probe_set("page", page);
        probe_end();
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        break;
    case QP_BAD_RLE4_RUN:
        for (index = 0; index < sizeof(qp_rle4); index++) {
            qp_stream[index] = qp_rle4[index];
        }
        qp_rle_draw(bad->name, QP_RLE_TODEV, 1, qp_stream, 11);
        break;
    case QP_BAD_RLE_PAST:
        /* The stream without its end mark, ending where a page nobody can read begins, and
         * its size saying there is more. */
        page = (BYTE *) VirtualAlloc(NULL, 8192, MEM_RESERVE, PAGE_NOACCESS);
        if (page != NULL && VirtualAlloc(page, 4096, MEM_COMMIT, PAGE_READWRITE) != NULL) {
            BYTE *at = page + 4096 - (sizeof(qp_rle8) - 2);

            for (index = 0; index + 2 < sizeof(qp_rle8); index++) {
                at[index] = qp_rle8[index];
            }
            qp_rle_draw(bad->name, QP_RLE_TODEV, 0, at, sizeof(qp_rle8) + 64);
        } else {
            probe_start("bad");
            probe_str("f", bad->name);
            probe_str("pages", "null");
            probe_end();
        }
        break;
    default:
        for (index = 0; index < sizeof(qp_rle8); index++) {
            qp_stream[index] = qp_rle8[index];
        }
        if (bad->what == QP_BAD_RLE_WIDE) {
            qp_stream[0] = 0x40;
        }
        if (bad->what == QP_BAD_RLE_WHOLE || bad->what == QP_BAD_RLE_WIDE) {
            qp_rle_draw(bad->name, QP_RLE_TODEV, 0, qp_stream, sizeof(qp_rle8));
        } else if (bad->what == QP_BAD_RLE_NO_END) {
            qp_rle_draw(bad->name, QP_RLE_TODEV, 0, qp_stream, sizeof(qp_rle8) - 2);
        } else if (bad->what == QP_BAD_RLE_LITERAL) {
            qp_rle_draw(bad->name, QP_RLE_TODEV, 0, qp_stream, QP_CUT_LITERAL);
        } else if (bad->what == QP_BAD_RLE_DELTA) {
            qp_rle_draw(bad->name, QP_RLE_TODEV, 0, qp_stream, QP_CUT_DELTA);
        } else if (bad->what == QP_BAD_RLE_RUN_STRETCH) {
            qp_rle_draw(bad->name, QP_RLE_STRETCH, 0, qp_stream, QP_CUT_RUN);
        } else if (bad->what == QP_BAD_RLE_RUN_SETDIB) {
            qp_rle_draw(bad->name, QP_RLE_SETDIB, 0, qp_stream, QP_CUT_RUN);
        } else if (bad->what == QP_BAD_RLE_RUN_CREATE) {
            qp_rle_draw(bad->name, QP_RLE_CREATE, 0, qp_stream, QP_CUT_RUN);
        } else {
            qp_rle_draw(bad->name, QP_RLE_TODEV, 0, qp_stream, QP_CUT_RUN);
        }
        break;
    }
    ExitProcess(QP_KID_CODE | which);
}

static void qp_bad_phase(void)
{
    DWORD index;

    qp_phase("bad");
    for (index = 0; index < sizeof(qp_bads) / sizeof(qp_bads[0]); index++) {
        PROCESS_INFORMATION process;
        char arguments[40];
        DWORD length;
        DWORD waited;
        DWORD code = 0;

        if (qp_late("bad")) {
            return;
        }
        lstrcpyA(arguments, QP_WORD_BAD " " QP_WORD_KID " ");
        length = (DWORD) lstrlenA(arguments);
        probe_format_hex(arguments, length, index);
        probe_start("kid");
        probe_str("f", qp_bads[index].name);
        probe_end();
        if (!probe_spawn_self(arguments, &process)) {
            probe_start("kidend");
            probe_str("f", qp_bads[index].name);
            probe_str("spawn", "failed");
            probe_end();
            continue;
        }
        waited = WaitForSingleObject(process.hProcess, QP_KID_WAIT_MS);
        if (waited != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, QP_KID_WAIT_MS);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        probe_start("kidend");
        probe_str("f", qp_bads[index].name);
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
    /* CreateDCA of a driver that is not there must not ask for a disk. */
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(QP_WORD_DIB)) {
        qp_id = QP_ID_DIB;
        mode = 1;
    } else if (probe_has_argument(QP_WORD_BAD)) {
        qp_id = QP_ID_BAD;
        mode = 2;
    } else {
        qp_id = QP_ID_PAL;
        mode = 0;
    }
    probe_begin(qp_id);
    if (mode == 2 && probe_has_argument(QP_WORD_KID)) {
        qp_bad_kid(probe_argument_hex(QP_WORD_KID));
    }
    probe_in_init(qp_id);
    qp_started = GetTickCount();
    qp_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    qp_screen = GetDC(NULL);
    qp_mem = CreateCompatibleDC(qp_screen);
    qp_mem2 = CreateCompatibleDC(qp_screen);
    qp_mem_default = (HBITMAP) GetCurrentObject(qp_mem, OBJ_BITMAP);
    qp_mem2_default = (HBITMAP) GetCurrentObject(qp_mem2, OBJ_BITMAP);

    switch (mode) {
    case 1:
        qp_cdib_phase();
        qp_csec_phase();
        qp_display_phase();
        qp_rle_phase();
        break;
    case 2:
        qp_bad_phase();
        break;
    default:
        qp_make_phase();
        qp_range_phase();
        qp_near_phase();
        qp_index_phase();
        qp_half_phase();
        break;
    }

    DeleteDC(qp_mem);
    DeleteDC(qp_mem2);
    ReleaseDC(NULL, qp_screen);
    qp_pump();
    probe_env("end");
    probe_finish();
}
