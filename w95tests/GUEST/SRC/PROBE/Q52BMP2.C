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
 * Bitmaps again: what Q34BMP left open. Like Q34BMP it needs no input; the
 * phases run one after another once window m (a WS_OVERLAPPEDWINDOW at 40,40
 * 300x200) is up, and no message is traced.
 *
 *   - mono: colours swept across the black and white boundary, through
 *     GetDIBits into 1-bit DIBs with four different tables, GetNearestColor
 *     on a monochrome DC, and drawing into a monochrome bitmap; each family is
 *     one string of table indexes (bits=...), so the rule can be pinned;
 *   - near: which entry of a 16- and a 256-colour table GetDIBits picks for
 *     colours none of them holds;
 *   - hatch: every hatch style as eight rows of bits;
 *   - ddb: bitmaps of 4, 8 and 16 bits per pixel, selected, drawn into, and
 *     their bits read and written;
 *   - fields: DIB sections with BI_BITFIELDS, and GetDIBits at 32 bits as
 *     raw bytes;
 *   - setdib: SetDIBits with DIBs of other widths, other start lines and top
 *     down, to find why Q34BMP's was refused; StretchDIBits of part of a DIB;
 *     SetDIBitsToDevice by lines;
 *   - neg: BitBlt with negative extents;
 *   - planes: a bitmap of four planes;
 *   - header: GetDIBits filling in only the header, or only the table;
 *   - section: a DIB section over a file mapping (when the system has one);
 *   - origin: a pattern brush selected again without UnrealizeObject, and the
 *     origin a window DC counts brush patterns from;
 *   - objsize: GetObjectA into buffers too short;
 *   - misc: GetCurrentObject of a window DC, the system palette, how big a
 *     bitmap may be;
 *   - shapes: hatch and pattern brushes inside Rectangle, Ellipse, RoundRect
 *     and Polygon;
 *   - small: a zero-length line and ellipses of 1 to 6 pixels, drawn on the
 *     screen and in memory (Q14GDI's l_zero and e_3 differed between screens).
 * Pixels are PROBEPX's letters, or rows of bits where a picture is two
 * colours. Calls this system may lack are taken by name, so the probe runs
 * where they do not exist and says so.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q52_ID "Q52BMP2"
#define Q52_BITS 4096

typedef struct Q52Info
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[256];
} Q52Info;

typedef struct Q52Fields
{
    BITMAPINFOHEADER header;
    DWORD masks[3];
} Q52Fields;

typedef struct Q52Family
{
    const char *name;
    int red;
    int green;
    int blue;
    int from;
    int step;
} Q52Family;

typedef HANDLE(WINAPI *Q52CreateFileMapping)(HANDLE file, void *security, DWORD protect,
                                             DWORD high, DWORD low, LPCSTR name);
typedef void *(WINAPI *Q52MapViewOfFile)(HANDLE mapping, DWORD access, DWORD high, DWORD low,
                                         DWORD bytes);
typedef BOOL(WINAPI *Q52UnmapViewOfFile)(void *view);
typedef BOOL(WINAPI *Q52RoundRect)(HDC dc, int left, int top, int right, int bottom, int width,
                                   int height);
typedef BOOL(WINAPI *Q52Polygon)(HDC dc, const POINT *points, int count);

/* Each family: which channels follow the swept value, its first value and step. */
static const Q52Family q52_families[] = {
    {"grey", 1, 1, 1, 116, 1},  {"green", 0, 1, 0, 140, 5},   {"yellow", 1, 1, 0, 120, 4},
    {"cyan", 0, 1, 1, 140, 4},  {"magenta", 1, 0, 1, 140, 5}, {"red", 1, 0, 0, 140, 5},
    {"blue", 0, 0, 1, 140, 5},  {"g_r255", 2, 1, 0, 0, 10},   {"g_b255", 0, 1, 2, 0, 10},
};

/* Colours no table here holds, for the nearest-entry questions. */
static const COLORREF q52_odd[] = {
    RGB(0x12, 0x34, 0x56), RGB(0x80, 0x80, 0x40), RGB(0xC0, 0x40, 0x40), RGB(0x40, 0xC0, 0xC0),
    RGB(0x60, 0x60, 0x60), RGB(0xA0, 0xA0, 0xA0), RGB(0xE0, 0x20, 0x80), RGB(0x30, 0x90, 0x10),
    RGB(0xFF, 0x80, 0x00), RGB(0x00, 0x80, 0xFF), RGB(0xD0, 0xD0, 0x10), RGB(0x10, 0x10, 0xD0),
};

static HINSTANCE q52_instance;
static HWND q52_m;
static HDC q52_screen;
static HDC q52_mem;
static HBITMAP q52_mem_default;
static Q52Info q52_info;
static Q52Fields q52_fields;
static BYTE q52_bits[Q52_BITS];
static char q52_text[64];
static char q52_name[8];

/* ---- helpers --------------------------------------------------------------- */

static FARPROC q52_proc_of(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);

    return handle != NULL ? GetProcAddress(handle, name) : NULL;
}

static void q52_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void q52_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;

    q52_rect(&rect, left, top, right, bottom);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void q52_header(long width, long height, WORD bits, DWORD colours)
{
    probe_zero(&q52_info, sizeof(q52_info));
    q52_info.header.biSize = sizeof(BITMAPINFOHEADER);
    q52_info.header.biWidth = width;
    q52_info.header.biHeight = height;
    q52_info.header.biPlanes = 1;
    q52_info.header.biBitCount = bits;
    q52_info.header.biCompression = BI_RGB;
    q52_info.header.biClrUsed = colours;
}

static void q52_entry(DWORD index, COLORREF colour)
{
    q52_info.colours[index].rgbRed = GetRValue(colour);
    q52_info.colours[index].rgbGreen = GetGValue(colour);
    q52_info.colours[index].rgbBlue = GetBValue(colour);
    q52_info.colours[index].rgbReserved = 0;
}

static void q52_hex_bytes(const char *tag, const char *name, const BYTE *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD index;
    DWORD length = 0;

    for (index = 0; index < count && length + 2 < sizeof(q52_text); index++) {
        q52_text[length++] = digits[bytes[index] >> 4];
        q52_text[length++] = digits[bytes[index] & 15];
    }
    q52_text[length] = '\0';
    probe_start(tag);
    probe_str("f", name);
    probe_u32("n", count);
    probe_str("b", q52_text);
    probe_end();
}

/* The 24-character value a family's 13 to 24 results fit in. */
static void q52_bits_line(const char *tag, const char *name, const char *bits)
{
    probe_start(tag);
    probe_str("f", name);
    probe_str("bits", bits);
    probe_end();
}

static COLORREF q52_family_colour(const Q52Family *family, int value)
{
    int channel[3];
    int which[3];
    DWORD index;

    which[0] = family->red;
    which[1] = family->green;
    which[2] = family->blue;
    for (index = 0; index < 3; index++) {
        channel[index] = which[index] == 1 ? value : (which[index] == 2 ? 255 : 0);
        if (channel[index] > 255) {
            channel[index] = 255;
        }
    }
    return RGB(channel[0], channel[1], channel[2]);
}

#define Q52_SWEEP 24

/* ---- mono ------------------------------------------------------------------ */

static void q52_mono_table(const char *name, COLORREF zero, COLORREF one, HBITMAP colours,
                           const Q52Family *family)
{
    char bits[Q52_SWEEP + 1];
    DWORD index;
    int lines;

    q52_header(Q52_SWEEP, 1, 1, 2);
    q52_entry(0, zero);
    q52_entry(1, one);
    probe_zero(q52_bits, 8);
    lines = GetDIBits(q52_screen, colours, 0, 1, q52_bits, (BITMAPINFO *) &q52_info,
                      DIB_RGB_COLORS);
    for (index = 0; index < Q52_SWEEP; index++) {
        bits[index] = (char) ('0' + ((q52_bits[index / 8] >> (7 - index % 8)) & 1));
    }
    bits[Q52_SWEEP] = '\0';
    probe_start("mono");
    probe_str("t", name);
    probe_str("f", family->name);
    probe_s32("lines", lines);
    probe_str("bits", bits);
    probe_end();
}

static void q52_mono(void)
{
    HBITMAP colours = CreateCompatibleBitmap(q52_screen, Q52_SWEEP, 1);
    HBITMAP mono = CreateBitmap(Q52_SWEEP, 1, 1, 1, NULL);
    DWORD family;

    probe_start("phase");
    probe_str("p", "mono");
    probe_end();
    for (family = 0; family < sizeof(q52_families) / sizeof(q52_families[0]); family++) {
        const Q52Family *f = &q52_families[family];
        char nearest[Q52_SWEEP + 1];
        char drawn[Q52_SWEEP + 1];
        DWORD index;

        probe_start("sweep");
        probe_str("f", f->name);
        probe_s32("from", f->from);
        probe_s32("step", f->step);
        probe_end();
        SelectObject(q52_mem, colours);
        for (index = 0; index < Q52_SWEEP; index++) {
            SetPixel(q52_mem, (int) index, 0, q52_family_colour(f, f->from + (int) index * f->step));
        }
        SelectObject(q52_mem, q52_mem_default);
        q52_mono_table("bw", RGB(0, 0, 0), RGB(255, 255, 255), colours, f);
        q52_mono_table("wb", RGB(255, 255, 255), RGB(0, 0, 0), colours, f);
        q52_mono_table("gw", RGB(128, 128, 128), RGB(255, 255, 255), colours, f);
        q52_mono_table("rg", RGB(255, 0, 0), RGB(0, 255, 0), colours, f);

        SelectObject(q52_mem, mono);
        for (index = 0; index < Q52_SWEEP; index++) {
            COLORREF colour = q52_family_colour(f, f->from + (int) index * f->step);
            COLORREF answer = GetNearestColor(q52_mem, colour);

            nearest[index] = answer == RGB(0, 0, 0) ? '0' : (answer == RGB(255, 255, 255) ? '1' : '?');
            q52_fill(q52_mem, (long) index, 0, (long) index + 1, 1, colour);
            answer = GetPixel(q52_mem, (int) index, 0);
            drawn[index] = answer == RGB(0, 0, 0) ? '0' : (answer == RGB(255, 255, 255) ? '1' : '?');
        }
        SelectObject(q52_mem, q52_mem_default);
        nearest[Q52_SWEEP] = '\0';
        drawn[Q52_SWEEP] = '\0';
        q52_bits_line("near1", f->name, nearest);
        q52_bits_line("fill1", f->name, drawn);
    }
    DeleteObject(colours);
    DeleteObject(mono);
}

static void q52_near(void)
{
    HBITMAP colours = CreateCompatibleBitmap(q52_screen, 12, 1);
    DWORD index;
    int lines;

    probe_start("phase");
    probe_str("p", "near");
    probe_end();
    SelectObject(q52_mem, colours);
    for (index = 0; index < sizeof(q52_odd) / sizeof(q52_odd[0]); index++) {
        SetPixel(q52_mem, (int) index, 0, q52_odd[index]);
    }
    SelectObject(q52_mem, q52_mem_default);
    q52_header(12, 1, 4, 0);
    probe_zero(q52_bits, 16);
    lines = GetDIBits(q52_screen, colours, 0, 1, q52_bits, (BITMAPINFO *) &q52_info,
                      DIB_RGB_COLORS);
    probe_start("near4");
    probe_s32("lines", lines);
    probe_end();
    q52_hex_bytes("idx4", "odd", q52_bits, 6);
    q52_header(12, 1, 8, 0);
    probe_zero(q52_bits, 16);
    lines = GetDIBits(q52_screen, colours, 0, 1, q52_bits, (BITMAPINFO *) &q52_info,
                      DIB_RGB_COLORS);
    probe_start("near8");
    probe_s32("lines", lines);
    probe_end();
    q52_hex_bytes("idx8", "odd", q52_bits, 12);
    DeleteObject(colours);
}

/* ---- hatch ------------------------------------------------------------------- */

static void q52_hatch(void)
{
    HBITMAP picture = CreateCompatibleBitmap(q52_screen, 8, 8);
    int style;

    probe_start("phase");
    probe_str("p", "hatch");
    probe_end();
    SelectObject(q52_mem, picture);
    SetBkColor(q52_mem, RGB(255, 255, 255));
    SetBkMode(q52_mem, OPAQUE);
    for (style = HS_HORIZONTAL; style <= HS_DIAGCROSS; style++) {
        HBRUSH brush = CreateHatchBrush(style, RGB(0, 0, 0));
        RECT rect;
        BYTE rows[8];
        long x;
        long y;

        q52_rect(&rect, 0, 0, 8, 8);
        FillRect(q52_mem, &rect, brush);
        DeleteObject(brush);
        for (y = 0; y < 8; y++) {
            rows[y] = 0;
            for (x = 0; x < 8; x++) {
                if (GetPixel(q52_mem, (int) x, (int) y) == RGB(0, 0, 0)) {
                    rows[y] = (BYTE) (rows[y] | (0x80 >> x));
                }
            }
        }
        q52_name[0] = (char) ('0' + style);
        q52_name[1] = '\0';
        q52_hex_bytes("hatch", q52_name, rows, 8);
    }
    SelectObject(q52_mem, q52_mem_default);
    DeleteObject(picture);
}

/* ---- ddb -------------------------------------------------------------------- */

static void q52_ddb_one(WORD bits)
{
    HBITMAP bitmap = CreateBitmap(8, 2, 1, bits, NULL);
    HGDIOBJ old;
    BITMAP info;
    LONG got;
    BYTE raw[32];
    DWORD index;
    char name[4];

    name[0] = (char) ('0' + bits / 10);
    name[1] = (char) ('0' + bits % 10);
    name[2] = '\0';
    probe_zero(&info, sizeof(info));
    if (bitmap != NULL) {
        GetObjectA(bitmap, sizeof(info), &info);
    }
    old = bitmap != NULL ? SelectObject(q52_mem, bitmap) : NULL;
    probe_start("ddb");
    probe_str("f", name);
    probe_set("h", bitmap);
    probe_set("sel", old);
    probe_s32("wb", info.bmWidthBytes);
    probe_u32("bpp", info.bmBitsPixel);
    probe_end();
    if (old != NULL) {
        for (index = 0; index < 8; index++) {
            SetPixel(q52_mem, (int) index, 0, q52_odd[index]);
        }
        q52_fill(q52_mem, 0, 1, 8, 2, RGB(0x80, 0x80, 0x40));
        probe_px_dc(name, q52_mem, 0, 0, 8, 2);
        SelectObject(q52_mem, q52_mem_default);
    }
    probe_zero(raw, sizeof(raw));
    got = bitmap != NULL ? GetBitmapBits(bitmap, sizeof(raw), raw) : 0;
    q52_hex_bytes("ddbget", name, raw, got > 0 && got <= 32 ? (DWORD) got : 0);
    for (index = 0; index < sizeof(raw); index++) {
        raw[index] = (BYTE) (index * 0x11 + 3);
    }
    got = bitmap != NULL ? SetBitmapBits(bitmap, sizeof(raw), raw) : 0;
    probe_start("ddbset");
    probe_str("f", name);
    probe_s32("r", got);
    probe_end();
    if (bitmap != NULL && SelectObject(q52_mem, bitmap) != NULL) {
        probe_px_dc(name, q52_mem, 0, 0, 8, 2);
        SelectObject(q52_mem, q52_mem_default);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
}

static void q52_ddb(void)
{
    probe_start("phase");
    probe_str("p", "ddb");
    probe_end();
    q52_ddb_one(4);
    q52_ddb_one(8);
    q52_ddb_one(16);
    q52_ddb_one(24);
}

/* ---- bit fields ---------------------------------------------------------------- */

static void q52_fields_one(const char *name, WORD bits, DWORD red, DWORD green, DWORD blue)
{
    void *pixels = NULL;
    HBITMAP section;
    DIBSECTION info;
    int got = 0;

    probe_zero(&q52_fields, sizeof(q52_fields));
    q52_fields.header.biSize = sizeof(BITMAPINFOHEADER);
    q52_fields.header.biWidth = 4;
    q52_fields.header.biHeight = -1;
    q52_fields.header.biPlanes = 1;
    q52_fields.header.biBitCount = bits;
    q52_fields.header.biCompression = BI_BITFIELDS;
    q52_fields.masks[0] = red;
    q52_fields.masks[1] = green;
    q52_fields.masks[2] = blue;
    section = CreateDIBSection(q52_screen, (BITMAPINFO *) &q52_fields, DIB_RGB_COLORS, &pixels,
                               NULL, 0);
    probe_zero(&info, sizeof(info));
    if (section != NULL) {
        got = GetObjectA(section, sizeof(info), &info);
    }
    probe_start("fields");
    probe_str("f", name);
    probe_set("h", section);
    probe_s32("got", got);
    probe_u32("bpp", info.dsBm.bmBitsPixel);
    probe_hex("m0", info.dsBitfields[0]);
    probe_hex("m1", info.dsBitfields[1]);
    probe_end();
    if (section != NULL && pixels != NULL) {
        SelectObject(q52_mem, section);
        SetPixel(q52_mem, 0, 0, RGB(255, 0, 0));
        SetPixel(q52_mem, 1, 0, RGB(0, 255, 0));
        SetPixel(q52_mem, 2, 0, RGB(0, 0, 255));
        SetPixel(q52_mem, 3, 0, RGB(0x84, 0x42, 0x21));
        GdiFlush();
        q52_hex_bytes("fbytes", name, (const BYTE *) pixels, (DWORD) bits / 2);
        probe_px_dc(name, q52_mem, 0, 0, 4, 1);
        SelectObject(q52_mem, q52_mem_default);
        DeleteObject(section);
    }
}

static void q52_get32(void)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q52_screen, 2, 2);
    int lines;

    SelectObject(q52_mem, bitmap);
    SetPixel(q52_mem, 0, 0, RGB(0x11, 0x22, 0x33));
    SetPixel(q52_mem, 1, 0, RGB(0x44, 0x55, 0x66));
    SetPixel(q52_mem, 0, 1, RGB(0x77, 0x88, 0x99));
    SetPixel(q52_mem, 1, 1, RGB(0xAA, 0xBB, 0xCC));
    SelectObject(q52_mem, q52_mem_default);
    q52_header(2, 2, 32, 0);
    probe_zero(q52_bits, 32);
    lines = GetDIBits(q52_screen, bitmap, 0, 2, q52_bits, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS);
    probe_start("get32");
    probe_s32("lines", lines);
    probe_hex("comp", q52_info.header.biCompression);
    probe_u32("size", q52_info.header.biSizeImage);
    probe_end();
    q52_hex_bytes("g32", "rgb", q52_bits, 16);
    q52_header(2, -2, 32, 0);
    probe_zero(q52_bits, 32);
    lines = GetDIBits(q52_screen, bitmap, 0, 2, q52_bits, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS);
    probe_start("get32td");
    probe_s32("lines", lines);
    probe_end();
    q52_hex_bytes("g32", "td", q52_bits, 16);
    probe_zero(&q52_fields, sizeof(q52_fields));
    q52_fields.header.biSize = sizeof(BITMAPINFOHEADER);
    q52_fields.header.biWidth = 2;
    q52_fields.header.biHeight = 2;
    q52_fields.header.biPlanes = 1;
    q52_fields.header.biBitCount = 16;
    q52_fields.header.biCompression = BI_BITFIELDS;
    probe_zero(q52_bits, 32);
    lines = GetDIBits(q52_screen, bitmap, 0, 2, q52_bits, (BITMAPINFO *) &q52_fields,
                      DIB_RGB_COLORS);
    probe_start("get16f");
    probe_s32("lines", lines);
    probe_hex("comp", q52_fields.header.biCompression);
    probe_hex("m0", q52_fields.masks[0]);
    probe_hex("m1", q52_fields.masks[1]);
    probe_hex("m2", q52_fields.masks[2]);
    probe_end();
    q52_hex_bytes("g16f", "rgb", q52_bits, 8);
    DeleteObject(bitmap);
}

static void q52_fields_phase(void)
{
    probe_start("phase");
    probe_str("p", "fields");
    probe_end();
    q52_fields_one("565", 16, 0xF800, 0x07E0, 0x001F);
    q52_fields_one("555", 16, 0x7C00, 0x03E0, 0x001F);
    q52_fields_one("888", 32, 0xFF0000, 0x00FF00, 0x0000FF);
    q52_fields_one("bgr", 32, 0x0000FF, 0x00FF00, 0xFF0000);
    q52_get32();
}

/* ---- setdib ------------------------------------------------------------------ */

/* An 8x4 bitmap filled white, and its rows' CRCs after a call. */
static HBITMAP q52_target(void)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q52_screen, 8, 4);

    SelectObject(q52_mem, bitmap);
    q52_fill(q52_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    SelectObject(q52_mem, q52_mem_default);
    return bitmap;
}

static void q52_dib_pixels(long width, long height)
{
    long count = width * (height < 0 ? -height : height);
    long index;
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;

    for (index = 0; index < count; index++) {
        long x = index % width;
        long y = index / width;
        BYTE *pixel = q52_bits + (DWORD) y * stride + (DWORD) x * 3;

        pixel[0] = (BYTE) (y * 0x40);
        pixel[1] = (BYTE) (x * 0x20);
        pixel[2] = (BYTE) 0x80;
    }
}

static void q52_setdib_one(const char *name, long width, long height, UINT start, UINT lines)
{
    HBITMAP bitmap = q52_target();
    int answer;

    q52_header(width, height, 24, 0);
    q52_dib_pixels(width, height);
    answer = SetDIBits(q52_screen, bitmap, start, lines, q52_bits, (BITMAPINFO *) &q52_info,
                       DIB_RGB_COLORS);
    probe_start("setdib");
    probe_str("f", name);
    probe_point("dib", width, height);
    probe_u32("start", start);
    probe_u32("n", lines);
    probe_s32("r", answer);
    probe_end();
    SelectObject(q52_mem, bitmap);
    probe_px_dc(name, q52_mem, 0, 0, 8, 4);
    SelectObject(q52_mem, q52_mem_default);
    DeleteObject(bitmap);
}

static void q52_setdib(void)
{
    HBITMAP bitmap;
    int answer;

    probe_start("phase");
    probe_str("p", "setdib");
    probe_end();
    q52_setdib_one("same", 8, 4, 0, 4);
    q52_setdib_one("narrow", 4, 2, 0, 2);
    q52_setdib_one("narrow4", 4, 4, 0, 4);
    q52_setdib_one("wide", 16, 4, 0, 4);
    q52_setdib_one("lines", 8, 4, 1, 2);
    q52_setdib_one("short", 8, 2, 0, 2);
    q52_setdib_one("topdown", 8, -4, 0, 4);
    q52_setdib_one("tall", 8, 6, 0, 6);

    bitmap = q52_target();
    SelectObject(q52_mem, bitmap);
    q52_header(4, 4, 24, 0);
    q52_dib_pixels(4, 4);
    answer = StretchDIBits(q52_mem, 0, 0, 8, 4, 1, 1, 2, 2, q52_bits, (BITMAPINFO *) &q52_info,
                           DIB_RGB_COLORS, SRCCOPY);
    probe_start("sdib");
    probe_str("f", "part");
    probe_s32("r", answer);
    probe_end();
    probe_px_dc("sdib_part", q52_mem, 0, 0, 8, 4);
    answer = StretchDIBits(q52_mem, 0, 0, 8, 4, 0, 0, 4, 4, q52_bits, (BITMAPINFO *) &q52_info,
                           DIB_RGB_COLORS, SRCCOPY);
    probe_start("sdib");
    probe_str("f", "whole");
    probe_s32("r", answer);
    probe_end();
    q52_fill(q52_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    answer = SetDIBitsToDevice(q52_mem, 0, 0, 4, 4, 0, 0, 1, 2, q52_bits,
                               (BITMAPINFO *) &q52_info, DIB_RGB_COLORS);
    probe_start("todev");
    probe_str("f", "lines12");
    probe_s32("r", answer);
    probe_end();
    probe_px_dc("todev_lines", q52_mem, 0, 0, 8, 4);
    SelectObject(q52_mem, q52_mem_default);
    DeleteObject(bitmap);
}

/* ---- negative extents, planes, header-only ---------------------------------------- */

static void q52_neg(void)
{
    HBITMAP source = CreateCompatibleBitmap(q52_screen, 8, 4);
    HBITMAP target = q52_target();
    HDC source_dc = CreateCompatibleDC(q52_screen);
    long x;
    BOOL answer;

    probe_start("phase");
    probe_str("p", "neg");
    probe_end();
    SelectObject(source_dc, source);
    for (x = 0; x < 8; x++) {
        q52_fill(source_dc, x, 0, x + 1, 4, RGB(x * 0x20, 0, 0x80));
    }
    SelectObject(q52_mem, target);
    answer = BitBlt(q52_mem, 6, 0, -4, 4, source_dc, 2, 0, SRCCOPY);
    probe_start("neg");
    probe_str("f", "w");
    probe_s32("r", answer);
    probe_end();
    probe_px_dc("neg_w", q52_mem, 0, 0, 8, 4);
    q52_fill(q52_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    answer = BitBlt(q52_mem, 0, 3, 8, -2, source_dc, 0, 2, SRCCOPY);
    probe_start("neg");
    probe_str("f", "h");
    probe_s32("r", answer);
    probe_end();
    probe_px_dc("neg_h", q52_mem, 0, 0, 8, 4);
    SelectObject(q52_mem, q52_mem_default);
    DeleteDC(source_dc);
    DeleteObject(source);
    DeleteObject(target);
}

static void q52_planes(void)
{
    static const BYTE bits[8] = {0xF0, 0x00, 0x0F, 0x00, 0xCC, 0x00, 0x33, 0x00};
    HBITMAP bitmap = CreateBitmap(8, 1, 4, 1, bits);
    BITMAP info;
    BYTE raw[16];
    LONG got;

    probe_start("phase");
    probe_str("p", "planes");
    probe_end();
    probe_zero(&info, sizeof(info));
    if (bitmap != NULL) {
        GetObjectA(bitmap, sizeof(info), &info);
    }
    probe_start("planes");
    probe_set("h", bitmap);
    probe_u32("pl", info.bmPlanes);
    probe_u32("bpp", info.bmBitsPixel);
    probe_s32("wb", info.bmWidthBytes);
    probe_end();
    probe_zero(raw, sizeof(raw));
    got = bitmap != NULL ? GetBitmapBits(bitmap, sizeof(raw), raw) : 0;
    q52_hex_bytes("plbits", "get", raw, got > 0 && got <= 16 ? (DWORD) got : 0);
    if (bitmap != NULL) {
        HGDIOBJ old = SelectObject(q52_mem, bitmap);

        probe_start("plsel");
        probe_set("old", old);
        probe_end();
        if (old != NULL) {
            probe_px_dc("planes", q52_mem, 0, 0, 8, 1);
            SelectObject(q52_mem, q52_mem_default);
        }
        DeleteObject(bitmap);
    }
}

static void q52_header_only(void)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q52_screen, 5, 3);
    int lines;
    DWORD crc;

    probe_start("phase");
    probe_str("p", "header");
    probe_end();
    q52_header(0, 0, 0, 0);
    lines = GetDIBits(q52_screen, bitmap, 0, 3, NULL, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS);
    probe_start("hdr0");
    probe_s32("r", lines);
    probe_point("size", q52_info.header.biWidth, q52_info.header.biHeight);
    probe_u32("bpp", q52_info.header.biBitCount);
    probe_hex("comp", q52_info.header.biCompression);
    probe_u32("img", q52_info.header.biSizeImage);
    probe_u32("used", q52_info.header.biClrUsed);
    probe_end();
    q52_header(5, 3, 8, 0);
    lines = GetDIBits(q52_screen, bitmap, 0, 3, NULL, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS);
    crc = probe_crc32(0, q52_info.colours, sizeof(q52_info.colours));
    probe_start("hdr8");
    probe_s32("r", lines);
    probe_u32("img", q52_info.header.biSizeImage);
    probe_u32("used", q52_info.header.biClrUsed);
    probe_hex("tcrc", crc);
    probe_end();
    q52_header(5, 3, 24, 0);
    lines = GetDIBits(q52_screen, bitmap, 0, 3, NULL, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS);
    probe_start("hdr24");
    probe_s32("r", lines);
    probe_u32("img", q52_info.header.biSizeImage);
    probe_end();
    DeleteObject(bitmap);
}

/* ---- a section over a file mapping ---------------------------------------------- */

static void q52_section(void)
{
    Q52CreateFileMapping create_mapping =
        (Q52CreateFileMapping) q52_proc_of("KERNEL32.DLL", "CreateFileMappingA");
    Q52MapViewOfFile map_view = (Q52MapViewOfFile) q52_proc_of("KERNEL32.DLL", "MapViewOfFile");
    Q52UnmapViewOfFile unmap_view =
        (Q52UnmapViewOfFile) q52_proc_of("KERNEL32.DLL", "UnmapViewOfFile");
    HANDLE mapping;
    DWORD offset;

    probe_start("phase");
    probe_str("p", "section");
    probe_end();
    if (create_mapping == NULL || map_view == NULL || unmap_view == NULL) {
        probe_start("section");
        probe_str("f", "no_mapping");
        probe_end();
        return;
    }
    mapping = create_mapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 8192, NULL);
    for (offset = 0; offset <= 16; offset += 16) {
        void *pixels = NULL;
        BYTE *view;
        HBITMAP section;

        q52_header(4, 2, 24, 0);
        section = CreateDIBSection(q52_screen, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS, &pixels,
                                   mapping, offset);
        view = mapping != NULL ? (BYTE *) map_view(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
        probe_start("section");
        probe_u32("off", offset);
        probe_set("map", mapping);
        probe_set("h", section);
        probe_set("view", view);
        if (view != NULL && pixels != NULL) {
            probe_s32("delta", (long) ((BYTE *) pixels - view));
        }
        probe_end();
        if (section != NULL && view != NULL) {
            SelectObject(q52_mem, section);
            SetPixel(q52_mem, 0, 1, RGB(0x12, 0x34, 0x56));
            GdiFlush();
            q52_hex_bytes("secview", "at_off", view + offset, 6);
            SelectObject(q52_mem, q52_mem_default);
        }
        if (view != NULL) {
            unmap_view(view);
        }
        if (section != NULL) {
            DeleteObject(section);
        }
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
}

/* ---- brush origins -------------------------------------------------------------- */

/* Where the first dot of a pattern with one dot at 0,0 lands in a 16x16 block. */
static void q52_dot(const char *name, HDC dc, long left, long top)
{
    long x;
    long y;
    long found_x = -1;
    long found_y = -1;

    for (y = 0; y < 8 && found_x < 0; y++) {
        for (x = 0; x < 8; x++) {
            if (GetPixel(dc, (int) (left + x), (int) (top + y)) == RGB(0, 0, 0)) {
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

static void q52_origin(void)
{
    static const WORD pattern_rows[8] = {0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    HBITMAP pattern = CreateBitmap(8, 8, 1, 1, pattern_rows);
    HBRUSH brush = CreatePatternBrush(pattern);
    HBITMAP block = CreateCompatibleBitmap(q52_screen, 16, 16);
    HDC window_dc;
    POINT old;
    RECT client;

    probe_start("phase");
    probe_str("p", "origin");
    probe_end();
    SelectObject(q52_mem, block);
    SetTextColor(q52_mem, RGB(0, 0, 0));
    SetBkColor(q52_mem, RGB(255, 255, 255));
    SelectObject(q52_mem, brush);
    PatBlt(q52_mem, 0, 0, 16, 16, PATCOPY);
    q52_dot("first", q52_mem, 0, 0);
    SetBrushOrgEx(q52_mem, 3, 5, &old);
    SelectObject(q52_mem, GetStockObject(WHITE_BRUSH));
    SelectObject(q52_mem, brush);
    PatBlt(q52_mem, 0, 0, 16, 16, PATCOPY);
    q52_dot("reselect", q52_mem, 0, 0);
    SelectObject(q52_mem, GetStockObject(WHITE_BRUSH));
    UnrealizeObject(brush);
    SelectObject(q52_mem, brush);
    PatBlt(q52_mem, 0, 0, 16, 16, PATCOPY);
    q52_dot("unrealized", q52_mem, 0, 0);
    SetBrushOrgEx(q52_mem, 0, 0, &old);
    SelectObject(q52_mem, GetStockObject(WHITE_BRUSH));
    SelectObject(q52_mem, q52_mem_default);

    UnrealizeObject(brush);
    window_dc = GetDC(q52_m);
    SetTextColor(window_dc, RGB(0, 0, 0));
    SetBkColor(window_dc, RGB(255, 255, 255));
    SelectObject(window_dc, brush);
    PatBlt(window_dc, 0, 0, 16, 16, PATCOPY);
    q52_dot("window", window_dc, 0, 0);
    SelectObject(window_dc, GetStockObject(WHITE_BRUSH));
    ReleaseDC(q52_m, window_dc);
    client.left = client.top = 0;
    client.right = client.bottom = 0;
    ClientToScreen(q52_m, (POINT *) &client);
    probe_start("client");
    probe_point("at", client.left, client.top);
    probe_end();
    DeleteObject(brush);
    DeleteObject(pattern);
    DeleteObject(block);
}

/* ---- GetObjectA's short buffers, and the rest ----------------------------------------- */

static void q52_object_one(const char *name, HGDIOBJ object, int size)
{
    BYTE buffer[96];
    int got;
    int changed = 0;
    int index;

    for (index = 0; index < (int) sizeof(buffer); index++) {
        buffer[index] = 0xEE;
    }
    got = GetObjectA(object, size, size > 0 ? buffer : NULL);
    for (index = 0; index < (int) sizeof(buffer); index++) {
        if (buffer[index] != 0xEE) {
            changed = index + 1;
        }
    }
    probe_start("obj");
    probe_str("f", name);
    probe_s32("cb", size);
    probe_s32("r", got);
    probe_s32("upto", changed);
    probe_end();
}

static void q52_objsize(void)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q52_screen, 4, 4);
    void *pixels = NULL;
    HBITMAP section;
    HPALETTE palette = (HPALETTE) GetStockObject(DEFAULT_PALETTE);

    probe_start("phase");
    probe_str("p", "objsize");
    probe_end();
    q52_header(4, 4, 24, 0);
    section = CreateDIBSection(q52_screen, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS, &pixels,
                               NULL, 0);
    q52_object_one("bmp", bitmap, 0);
    q52_object_one("bmp", bitmap, 4);
    q52_object_one("bmp", bitmap, 12);
    q52_object_one("bmp", bitmap, sizeof(BITMAP));
    q52_object_one("bmp", bitmap, 40);
    q52_object_one("sec", section, 0);
    q52_object_one("sec", section, sizeof(BITMAP));
    q52_object_one("sec", section, sizeof(DIBSECTION));
    q52_object_one("sec", section, 60);
    q52_object_one("pal", palette, 0);
    q52_object_one("pal", palette, 1);
    q52_object_one("pal", palette, 2);
    q52_object_one("pal", palette, 4);
    DeleteObject(bitmap);
    if (section != NULL) {
        DeleteObject(section);
    }
}

static void q52_misc(void)
{
    HDC window_dc = GetDC(q52_m);
    HGDIOBJ current = GetCurrentObject(window_dc, OBJ_BITMAP);
    PALETTEENTRY entries[256];
    UINT got;
    static const long sizes[4][2] = {{1024, 1024}, {2048, 1024}, {2048, 2048}, {1600, 1200}};
    DWORD index;

    probe_start("phase");
    probe_str("p", "misc");
    probe_end();
    probe_start("wdcbmp");
    probe_set("h", current);
    probe_u32("type", current != NULL ? GetObjectType(current) : 0);
    probe_end();
    ReleaseDC(q52_m, window_dc);
    probe_zero(entries, sizeof(entries));
    got = GetSystemPaletteEntries(q52_screen, 0, 256, entries);
    probe_start("syspal");
    probe_u32("r", got);
    probe_hex("e0", *(const DWORD *) &entries[0]);
    probe_hex("e9", *(const DWORD *) &entries[9]);
    probe_hex("e10", *(const DWORD *) &entries[10]);
    probe_hex("e246", *(const DWORD *) &entries[246]);
    probe_end();
    got = GetSystemPaletteEntries(q52_screen, 0, 0, NULL);
    probe_start("syspal");
    probe_str("f", "count");
    probe_u32("r", got);
    probe_end();
    for (index = 0; index < 4; index++) {
        HBITMAP bitmap = CreateCompatibleBitmap(q52_screen, sizes[index][0], sizes[index][1]);
        void *pixels = NULL;
        HBITMAP section;

        q52_header(sizes[index][0], sizes[index][1], 24, 0);
        section = CreateDIBSection(q52_screen, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS, &pixels,
                                   NULL, 0);
        probe_start("big");
        probe_point("size", sizes[index][0], sizes[index][1]);
        probe_set("ddb", bitmap);
        probe_set("dib", section);
        probe_end();
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        if (section != NULL) {
            DeleteObject(section);
        }
    }
}

/* ---- brushes inside shapes ------------------------------------------------------------ */

static void q52_shape(const char *name, int shape, HBRUSH brush)
{
    Q52RoundRect round_rect = (Q52RoundRect) q52_proc_of("GDI32.DLL", "RoundRect");
    Q52Polygon polygon = (Q52Polygon) q52_proc_of("GDI32.DLL", "Polygon");
    HBITMAP picture = CreateCompatibleBitmap(q52_screen, 16, 16);
    POINT points[3];
    BOOL answer = FALSE;

    SelectObject(q52_mem, picture);
    q52_fill(q52_mem, 0, 0, 16, 16, RGB(0, 128, 128));
    SetTextColor(q52_mem, RGB(0, 0, 0));
    SetBkColor(q52_mem, RGB(255, 255, 0));
    SetBkMode(q52_mem, OPAQUE);
    SelectObject(q52_mem, brush);
    SelectObject(q52_mem, GetStockObject(BLACK_PEN));
    if (shape == 0) {
        answer = Rectangle(q52_mem, 1, 1, 15, 15);
    } else if (shape == 1) {
        answer = Ellipse(q52_mem, 1, 1, 15, 15);
    } else if (shape == 2 && round_rect != NULL) {
        answer = round_rect(q52_mem, 1, 1, 15, 15, 6, 6);
    } else if (shape == 3 && polygon != NULL) {
        points[0].x = 1;
        points[0].y = 14;
        points[1].x = 8;
        points[1].y = 1;
        points[2].x = 14;
        points[2].y = 14;
        answer = polygon(q52_mem, points, 3);
    }
    probe_start("shape");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_end();
    probe_px_dc(name, q52_mem, 0, 0, 16, 16);
    SelectObject(q52_mem, GetStockObject(WHITE_BRUSH));
    SelectObject(q52_mem, q52_mem_default);
    DeleteObject(picture);
}

static void q52_shapes(void)
{
    static const WORD pattern_rows[8] = {0x55, 0xAA, 0x55, 0xAA, 0x0F, 0x0F, 0xF0, 0xF0};
    HBITMAP pattern = CreateBitmap(8, 8, 1, 1, pattern_rows);
    HBRUSH hatch = CreateHatchBrush(HS_CROSS, RGB(255, 0, 0));
    HBRUSH patterned = CreatePatternBrush(pattern);

    probe_start("phase");
    probe_str("p", "shapes");
    probe_end();
    q52_shape("rect_h", 0, hatch);
    q52_shape("ell_h", 1, hatch);
    q52_shape("rrect_h", 2, hatch);
    q52_shape("poly_h", 3, hatch);
    q52_shape("rect_p", 0, patterned);
    q52_shape("ell_p", 1, patterned);
    DeleteObject(hatch);
    DeleteObject(patterned);
    DeleteObject(pattern);
}

/* ---- a zero-length line and small ellipses, on the screen and in memory ---------------- */

static void q52_small_dc(const char *where, HDC dc, long left, long top)
{
    long width;
    long extra;
    BOOL lit;

    q52_fill(dc, left, top, left + 64, top + 16, RGB(255, 255, 255));
    SelectObject(dc, GetStockObject(BLACK_PEN));
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    MoveToEx(dc, (int) (left + 2), (int) (top + 2), NULL);
    LineTo(dc, (int) (left + 2), (int) (top + 2));
    lit = GetPixel(dc, (int) (left + 2), (int) (top + 2)) == RGB(0, 0, 0);
    probe_start("zero");
    probe_str("dc", where);
    probe_u32("lit", (DWORD) lit);
    probe_end();
    for (width = 1; width <= 6; width++) {
        for (extra = 0; extra <= 1; extra++) {
            long height = width + extra;
            BYTE rows[8];
            long x;
            long y;

            q52_fill(dc, left, top, left + 16, top + 16, RGB(255, 255, 255));
            Ellipse(dc, (int) (left + 4), (int) (top + 4), (int) (left + 4 + width),
                    (int) (top + 4 + height));
            for (y = 0; y < 8; y++) {
                rows[y] = 0;
                for (x = 0; x < 8; x++) {
                    if (GetPixel(dc, (int) (left + 3 + x), (int) (top + 3 + y)) == RGB(0, 0, 0)) {
                        rows[y] = (BYTE) (rows[y] | (0x80 >> x));
                    }
                }
            }
            q52_name[0] = where[0];
            q52_name[1] = (char) ('0' + width);
            q52_name[2] = 'x';
            q52_name[3] = (char) ('0' + height);
            q52_name[4] = '\0';
            q52_hex_bytes("ell", q52_name, rows, 8);
        }
    }
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
}

static void q52_small(void)
{
    HBITMAP picture = CreateCompatibleBitmap(q52_screen, 64, 16);
    void *pixels = NULL;
    HBITMAP section;
    HDC window_dc;

    probe_start("phase");
    probe_str("p", "small");
    probe_end();
    SelectObject(q52_mem, picture);
    q52_small_dc("mem", q52_mem, 0, 0);
    SelectObject(q52_mem, q52_mem_default);
    q52_header(64, 16, 24, 0);
    section = CreateDIBSection(q52_screen, (BITMAPINFO *) &q52_info, DIB_RGB_COLORS, &pixels,
                               NULL, 0);
    if (section != NULL) {
        SelectObject(q52_mem, section);
        q52_small_dc("dib", q52_mem, 0, 0);
        SelectObject(q52_mem, q52_mem_default);
        DeleteObject(section);
    }
    window_dc = GetDC(q52_m);
    q52_small_dc("screen", window_dc, 100, 40);
    ReleaseDC(q52_m, window_dc);
    DeleteObject(picture);
}

/* ---- program ---------------------------------------------------------------------- */

static LRESULT CALLBACK q52_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q52_ID);
    probe_in_init(Q52_ID);
    q52_instance = GetModuleHandleA(NULL);
    probe_env("start");

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q52_proc;
    wc.hInstance = q52_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q52";
    RegisterClassA(&wc);
    q52_m = CreateWindowExA(0, "W95T_Q52", "Q52", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, q52_instance, NULL);
    probe_name_window(q52_m, "m");
    ShowWindow(q52_m, SW_SHOW);
    UpdateWindow(q52_m);
    probe_in_park();
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }

    q52_screen = GetDC(NULL);
    q52_mem = CreateCompatibleDC(q52_screen);
    q52_mem_default = (HBITMAP) GetCurrentObject(q52_mem, OBJ_BITMAP);

    q52_mono();
    q52_near();
    q52_hatch();
    q52_ddb();
    q52_fields_phase();
    q52_setdib();
    q52_neg();
    q52_planes();
    q52_header_only();
    q52_section();
    q52_origin();
    q52_objsize();
    q52_misc();
    q52_shapes();
    q52_small();

    DeleteDC(q52_mem);
    ReleaseDC(NULL, q52_screen);
    probe_env("end");
    DestroyWindow(q52_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    probe_check(!IsWindow(q52_m), "closed");
    probe_finish();
}
