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
 * Bitmaps and memory DCs: what GDI32 makes of them, read back pixel by pixel.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 40,40 300x200) is only drawn into and
 * read back by the "screen" phase; nothing here needs input, so the phases run
 * one after another as soon as m is up, and no message is traced.
 *
 *   - caps: the screen's and a memory DC's capabilities, the memory DC's own
 *     bitmap;
 *   - create: CreateCompatibleBitmap and CreateBitmap at every depth and some
 *     odd sizes, as GetObjectA describes them; Get/SetBitmapBits on a mono one;
 *   - dibsec: CreateDIBSection at 1, 4, 8, 16, 24 and 32 bits, bottom-up and
 *     top-down: the DIBSECTION, where the first bytes of the bits land, the
 *     colour table calls;
 *   - rop: every raster operation programs and image lists use, on a strip of
 *     the eight black and white combinations of pattern, source and
 *     destination (idx is the truth table read back, which a ternary raster
 *     operation's own index byte predicts), then once with three colours;
 *   - mono: monochrome source onto colour, colour onto monochrome, monochrome
 *     pattern brushes and hatch brushes, and the DC colours each one uses;
 *   - stretch: StretchBlt growing, shrinking in each stretch mode, mirrored;
 *   - patblt: PatBlt's raster operations, and a pattern brush's origin;
 *   - getdib, setdib: GetDIBits at 1, 4, 8 and 24 bits, SetDIBits,
 *     SetDIBitsToDevice and StretchDIBits, top-down DIBs, DIB_PAL_COLORS;
 *   - load: this probe's own bitmaps from its resources, and every OBM_
 *     bitmap of the system (sizes and a CRC only: they are Windows 95's
 *     pictures, not ours to print);
 *   - screen: a window's pixels blitted out and back, and onto themselves;
 *   - palette: the halftone and default palettes on a screen with no palette;
 *   - limits: a bitmap selected twice, deleting what is selected.
 * Pixels are PROBEPX's letters: the 16 VGA colours as before, any other
 * colour a letter defined on a "pxk" line.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q34_ID "Q34BMP"
#define Q34_TABLE 256
#define Q34_BITS 4096
#define Q34_STRIP 8

typedef struct Q34Info
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[Q34_TABLE];
} Q34Info;

typedef struct Q34PalInfo
{
    BITMAPINFOHEADER header;
    WORD indexes[16];
} Q34PalInfo;

typedef struct Q34Make
{
    const char *name;
    int kind;
    long width;
    long height;
    UINT planes;
    UINT bits;
} Q34Make;

typedef struct Q34Rop
{
    const char *name;
    DWORD rop;
} Q34Rop;

typedef struct Q34Obm
{
    const char *name;
    WORD id;
} Q34Obm;

enum
{
    Q34_FROM_SCREEN,
    Q34_FROM_MEMORY,
    Q34_PLAIN
};

static const COLORREF q34_vga[16] = {
    RGB(0, 0, 0),       RGB(128, 0, 0),   RGB(0, 128, 0),   RGB(128, 128, 0),
    RGB(0, 0, 128),     RGB(128, 0, 128), RGB(0, 128, 128), RGB(192, 192, 192),
    RGB(128, 128, 128), RGB(255, 0, 0),   RGB(0, 255, 0),   RGB(255, 255, 0),
    RGB(0, 0, 255),     RGB(255, 0, 255), RGB(0, 255, 255), RGB(255, 255, 255),
};

static const Q34Make q34_makes[] = {
    {"cc_scr", Q34_FROM_SCREEN, 13, 7, 0, 0},  {"cc_mem", Q34_FROM_MEMORY, 13, 7, 0, 0},
    {"cc_zero", Q34_FROM_SCREEN, 0, 0, 0, 0},  {"cc_neg", Q34_FROM_SCREEN, -3, 5, 0, 0},
    {"cc_wide", Q34_FROM_SCREEN, 1024, 1, 0, 0}, {"cb_1", Q34_PLAIN, 13, 7, 1, 1},
    {"cb_4", Q34_PLAIN, 13, 7, 1, 4},          {"cb_8", Q34_PLAIN, 13, 7, 1, 8},
    {"cb_16", Q34_PLAIN, 13, 7, 1, 16},        {"cb_24", Q34_PLAIN, 13, 7, 1, 24},
    {"cb_32", Q34_PLAIN, 13, 7, 1, 32},        {"cb_4pl", Q34_PLAIN, 13, 7, 4, 1},
    {"cb_zero", Q34_PLAIN, 0, 0, 1, 1},
};

static const Q34Rop q34_rop_list[] = {
    {"srccopy", 0x00CC0020},   {"srcpaint", 0x00EE0086},  {"srcand", 0x008800C6},
    {"srcinv", 0x00660046},    {"srcerase", 0x00440328},  {"nsrccopy", 0x00330008},
    {"nsrcer", 0x001100A6},    {"mergcopy", 0x00C000CA},  {"mergpnt", 0x00BB0226},
    {"patcopy", 0x00F00021},   {"patpaint", 0x00FB0A09},  {"patinv", 0x005A0049},
    {"dstinv", 0x00550009},    {"black", 0x00000042},     {"white", 0x00FF0062},
    {"psdpxax", 0x00B8074A},   {"dspdxax", 0x00E20746},   {"spdsxax", 0x00AC0744},
    {"cc_lowx", 0x00CC0000},   {"nop", 0x00AA0029},
};

static const Q34Obm q34_obms[] = {
    {"close", 32754},  {"uparrow", 32753}, {"dnarrow", 32752}, {"rgarrow", 32751},
    {"lfarrow", 32750}, {"reduce", 32749}, {"zoom", 32748},    {"restore", 32747},
    {"reduced", 32746}, {"zoomd", 32745},  {"restored", 32744}, {"uparrowd", 32743},
    {"dnarrowd", 32742}, {"rgarrowd", 32741}, {"lfarrowd", 32740}, {"mnarrow", 32739},
    {"combo", 32738},  {"uparrowi", 32737}, {"dnarrowi", 32736}, {"rgarrowi", 32735},
    {"lfarrowi", 32734}, {"size", 32766},  {"btsize", 32761},  {"check", 32760},
    {"checkbox", 32759}, {"btncorn", 32758}, {"oldclose", 32767}, {"none", 32700},
};

static HINSTANCE q34_instance;
static HWND q34_m;
static HDC q34_screen;
static HDC q34_mem;
static HDC q34_mem2;
static HBITMAP q34_mem_default;
static Q34Info q34_info;
static Q34PalInfo q34_pal_info;
static BYTE q34_bits[Q34_BITS];
static RGBQUAD q34_table[Q34_TABLE];

/* ---- helpers --------------------------------------------------------------- */

static HBITMAP q34_new(long width, long height)
{
    return CreateCompatibleBitmap(q34_screen, width, height);
}

static void q34_select(HBITMAP bitmap)
{
    SelectObject(q34_mem, bitmap);
}

static void q34_unselect(void)
{
    SelectObject(q34_mem, q34_mem_default);
}

static void q34_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void q34_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;

    q34_rect(&rect, left, top, right, bottom);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

/* Pixels of a bitmap, read with GetPixel through the memory DC. */
static void q34_strip(const char *name, HBITMAP bitmap, long width, long height)
{
    q34_select(bitmap);
    probe_px_dc(name, q34_mem, 0, 0, width, height);
    q34_unselect();
}

static void q34_bitmap_line(const char *name, HBITMAP bitmap)
{
    BITMAP info;
    int got = 0;

    probe_zero(&info, sizeof(info));
    if (bitmap != NULL) {
        got = GetObjectA(bitmap, sizeof(info), &info);
    }
    probe_start("bmp");
    probe_str("f", name);
    probe_set("h", bitmap);
    probe_s32("got", got);
    probe_s32("type", info.bmType);
    probe_point("size", info.bmWidth, info.bmHeight);
    probe_s32("wb", info.bmWidthBytes);
    probe_u32("pl", info.bmPlanes);
    probe_u32("bpp", info.bmBitsPixel);
    probe_set("bits", info.bmBits);
    probe_end();
}

static void q34_header(long width, long height, WORD bits, DWORD colours)
{
    probe_zero(&q34_info, sizeof(q34_info));
    q34_info.header.biSize = sizeof(BITMAPINFOHEADER);
    q34_info.header.biWidth = width;
    q34_info.header.biHeight = height;
    q34_info.header.biPlanes = 1;
    q34_info.header.biBitCount = bits;
    q34_info.header.biCompression = BI_RGB;
    q34_info.header.biClrUsed = colours;
}

/* A CRC of a bitmap's pixels as 24-bit rows, bottom row first, padding left out. */
static void q34_sum(const char *tag, const char *name, HBITMAP bitmap)
{
    BITMAP info;
    DWORD crc = 0;
    long lines = 0;
    long y;

    probe_zero(&info, sizeof(info));
    if (bitmap == NULL || !GetObjectA(bitmap, sizeof(info), &info) ||
        info.bmWidth * 3 > Q34_BITS) {
        probe_start(tag);
        probe_str("f", name);
        probe_set("h", bitmap);
        probe_end();
        return;
    }
    for (y = 0; y < info.bmHeight; y++) {
        q34_header(info.bmWidth, info.bmHeight, 24, 0);
        lines += GetDIBits(q34_screen, bitmap, (UINT) y, 1, q34_bits, (BITMAPINFO *) &q34_info,
                           DIB_RGB_COLORS);
        crc = probe_crc32(crc, q34_bits, (DWORD) info.bmWidth * 3);
    }
    probe_start(tag);
    probe_str("f", name);
    probe_set("h", bitmap);
    probe_point("size", info.bmWidth, info.bmHeight);
    probe_u32("bpp", info.bmBitsPixel);
    probe_s32("lines", lines);
    probe_hex("crc", crc);
    probe_end();
}

/* A 4x4 picture of 16 different colours, so that every pixel says where it went. */
static HBITMAP q34_sixteen(void)
{
    HBITMAP bitmap = q34_new(4, 4);
    long x;
    long y;

    q34_select(bitmap);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 4; x++) {
            SetPixel(q34_mem, x, y, q34_vga[(y * 4 + x + 1) % 16]);
        }
    }
    q34_unselect();
    return bitmap;
}

/* ---- caps ------------------------------------------------------------------ */

static void q34_caps_line(const char *name, HDC dc)
{
    long bits = GetDeviceCaps(dc, BITSPIXEL);
    long planes = GetDeviceCaps(dc, PLANES);
    long colours = GetDeviceCaps(dc, NUMCOLORS);
    DWORD raster = (DWORD) GetDeviceCaps(dc, RASTERCAPS);
    long palette = GetDeviceCaps(dc, SIZEPALETTE);
    long resolution = GetDeviceCaps(dc, COLORRES);
    long technology = GetDeviceCaps(dc, TECHNOLOGY);
    DWORD type = GetObjectType(dc);

    probe_start("caps");
    probe_str("f", name);
    probe_u32("type", type);
    probe_s32("bpp", bits);
    probe_s32("pl", planes);
    probe_s32("ncol", colours);
    probe_hex("raster", raster);
    probe_s32("pal", palette);
    probe_s32("cres", resolution);
    probe_s32("tech", technology);
    probe_end();
}

static void q34_caps(void)
{
    HDC own = CreateCompatibleDC(NULL);
    HBITMAP own_default = (HBITMAP) GetCurrentObject(own, OBJ_BITMAP);

    probe_phase("caps");
    q34_caps_line("screen", q34_screen);
    q34_caps_line("mem", q34_mem);
    q34_caps_line("memnull", own);
    q34_bitmap_line("default", q34_mem_default);
    probe_start("default");
    probe_str("same", own_default == q34_mem_default ? "yes" : "no");
    probe_u32("type", GetObjectType(q34_mem_default));
    probe_end();
    DeleteDC(own);
}

/* ---- create ---------------------------------------------------------------- */

static void q34_create(void)
{
    static const BYTE mono[8] = {0xF0, 0x0F, 0xAA, 0x55, 0x81, 0x7E, 0x00, 0xFF};
    static const BYTE other[4] = {0x0F, 0xF0, 0x55, 0xAA};
    DWORD index;
    HBITMAP bitmap;
    BITMAP shape;
    long got;
    long set;

    probe_phase("create");
    for (index = 0; index < sizeof(q34_makes) / sizeof(q34_makes[0]); index++) {
        const Q34Make *make = &q34_makes[index];

        if (make->kind == Q34_FROM_SCREEN) {
            bitmap = CreateCompatibleBitmap(q34_screen, make->width, make->height);
        } else if (make->kind == Q34_FROM_MEMORY) {
            bitmap = CreateCompatibleBitmap(q34_mem, make->width, make->height);
        } else {
            bitmap = CreateBitmap(make->width, make->height, make->planes, make->bits, NULL);
        }
        q34_bitmap_line(make->name, bitmap);
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
    }

    /* A mono bitmap's rows are words; its bits round trip, and SetPixel's 1 is white. */
    bitmap = CreateBitmap(16, 4, 1, 1, mono);
    q34_bitmap_line("mono", bitmap);
    probe_zero(q34_bits, 16);
    got = GetBitmapBits(bitmap, 16, q34_bits);
    probe_start("bits");
    probe_s32("got", got);
    probe_hex("b0", ((DWORD) q34_bits[0] << 24) | ((DWORD) q34_bits[1] << 16) |
                        ((DWORD) q34_bits[2] << 8) | q34_bits[3]);
    probe_hex("b4", ((DWORD) q34_bits[4] << 24) | ((DWORD) q34_bits[5] << 16) |
                        ((DWORD) q34_bits[6] << 8) | q34_bits[7]);
    probe_end();
    q34_strip("mono", bitmap, 16, 4);
    set = SetBitmapBits(bitmap, 4, other);
    probe_start("setbits");
    probe_s32("r", set);
    probe_end();
    q34_strip("mono2", bitmap, 16, 4);
    DeleteObject(bitmap);

    probe_zero(&shape, sizeof(shape));
    shape.bmWidth = 8;
    shape.bmHeight = 2;
    shape.bmWidthBytes = 2;
    shape.bmPlanes = 1;
    shape.bmBitsPixel = 1;
    shape.bmBits = (LPVOID) mono;
    bitmap = CreateBitmapIndirect(&shape);
    q34_bitmap_line("indirect", bitmap);
    q34_strip("indirect", bitmap, 8, 2);
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
}

/* ---- dibsec ---------------------------------------------------------------- */

static void q34_dibsec_one(WORD bits, long height)
{
    DIBSECTION section;
    void *pixels = NULL;
    HBITMAP bitmap;
    int got;
    char name[8];
    DWORD index;
    UINT table_count = 0;
    UINT table_set = 0;
    COLORREF first;
    COLORREF last;
    COLORREF after;

    name[0] = 'd';
    name[1] = (char) ('0' + bits / 10);
    name[2] = (char) ('0' + bits % 10);
    name[3] = height < 0 ? 't' : 'b';
    name[4] = '\0';
    q34_header(8, height, bits, bits <= 8 ? (DWORD) 1 << bits : 0);
    for (index = 0; index < Q34_TABLE && index < ((DWORD) 1 << (bits <= 8 ? bits : 0)); index++) {
        q34_info.colours[index].rgbRed = (BYTE) (index * 16 + 1);
        q34_info.colours[index].rgbGreen = (BYTE) (255 - index);
        q34_info.colours[index].rgbBlue = (BYTE) (index * 3);
    }
    bitmap = CreateDIBSection(q34_screen, (BITMAPINFO *) &q34_info, DIB_RGB_COLORS, &pixels, NULL,
                              0);
    probe_zero(&section, sizeof(section));
    got = bitmap != NULL ? GetObjectA(bitmap, sizeof(section), &section) : 0;
    probe_start("dibsec");
    probe_str("f", name);
    probe_set("h", bitmap);
    probe_set("bits", pixels);
    probe_s32("got", got);
    probe_point("size", section.dsBm.bmWidth, section.dsBm.bmHeight);
    probe_s32("wb", section.dsBm.bmWidthBytes);
    probe_u32("bpp", section.dsBm.bmBitsPixel);
    probe_s32("bh", section.dsBmih.biHeight);
    probe_u32("img", section.dsBmih.biSizeImage);
    probe_u32("used", section.dsBmih.biClrUsed);
    probe_end();
    if (bitmap == NULL || pixels == NULL) {
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        return;
    }
    if (got == (int) sizeof(section) && (bits == 16 || bits == 32)) {
        probe_start("fields");
        probe_str("f", name);
        probe_hex("r", section.dsBitfields[0]);
        probe_hex("g", section.dsBitfields[1]);
        probe_hex("b", section.dsBitfields[2]);
        probe_end();
    }
    /* The first bytes of the bits: index 1, or a known colour, at the buffer's start. */
    if (bits == 1) {
        ((BYTE *) pixels)[0] = 0x80;
    } else if (bits == 4) {
        ((BYTE *) pixels)[0] = 0x10;
    } else if (bits == 8) {
        ((BYTE *) pixels)[0] = 0x01;
    } else if (bits == 16) {
        ((BYTE *) pixels)[0] = 0x00;
        ((BYTE *) pixels)[1] = 0x7C;
    } else {
        ((BYTE *) pixels)[0] = 0x11;
        ((BYTE *) pixels)[1] = 0x22;
        ((BYTE *) pixels)[2] = 0x33;
    }
    GdiFlush();
    q34_select(bitmap);
    first = GetPixel(q34_mem, 0, 0);
    last = GetPixel(q34_mem, 0, 7);
    if (bits <= 8) {
        RGBQUAD entry;

        probe_zero(q34_table, sizeof(q34_table));
        table_count = GetDIBColorTable(q34_mem, 0, Q34_TABLE, q34_table);
        entry.rgbRed = 0x12;
        entry.rgbGreen = 0x34;
        entry.rgbBlue = 0x56;
        entry.rgbReserved = 0;
        table_set = SetDIBColorTable(q34_mem, 1, 1, &entry);
    }
    after = GetPixel(q34_mem, 0, height < 0 ? 0 : 7);
    q34_unselect();
    probe_start("dibpx");
    probe_str("f", name);
    probe_hex("top", (DWORD) first);
    probe_hex("bottom", (DWORD) last);
    probe_u32("tget", table_count);
    probe_u32("tset", table_set);
    probe_hex("after", (DWORD) after);
    probe_end();
    DeleteObject(bitmap);
}

static void q34_dibsec(void)
{
    static const WORD depths[6] = {1, 4, 8, 16, 24, 32};
    DWORD index;

    probe_phase("dibsec");
    for (index = 0; index < 6; index++) {
        q34_dibsec_one(depths[index], 8);
        q34_dibsec_one(depths[index], -8);
    }
}

/* ---- rop ------------------------------------------------------------------- */

static void q34_rop(const Q34Rop *rop, HBITMAP pattern_bitmap)
{
    static const COLORREF black = RGB(0, 0, 0);
    static const COLORREF white = RGB(255, 255, 255);
    HBITMAP target = q34_new(Q34_STRIP, 1);
    HBITMAP source = q34_new(Q34_STRIP, 1);
    HBRUSH pattern = CreatePatternBrush(pattern_bitmap);
    HBRUSH solid;
    HGDIOBJ old_brush;
    DWORD index_read = 0;
    int odd = 0;
    int done;
    long x;
    COLORREF mixed;

    /* Pixel i of the strip holds pattern bit 2, source bit 1 and destination bit 0 of i. */
    q34_select(target);
    for (x = 0; x < Q34_STRIP; x++) {
        SetPixel(q34_mem, x, 0, (x & 1) ? white : black);
    }
    SelectObject(q34_mem2, source);
    for (x = 0; x < Q34_STRIP; x++) {
        SetPixel(q34_mem2, x, 0, (x & 2) ? white : black);
    }
    SetBrushOrgEx(q34_mem, 0, 0, NULL);
    old_brush = SelectObject(q34_mem, pattern);
    done = BitBlt(q34_mem, 0, 0, Q34_STRIP, 1, q34_mem2, 0, 0, rop->rop);
    for (x = 0; x < Q34_STRIP; x++) {
        COLORREF colour = GetPixel(q34_mem, x, 0);

        if (colour == white) {
            index_read |= (DWORD) 1 << x;
        } else if (colour != black) {
            odd = 1;
        }
    }
    SelectObject(q34_mem, old_brush);
    DeleteObject(pattern);

    /* The same operation once on three colours, channel by channel. */
    SetPixel(q34_mem, 0, 0, RGB(0x55, 0xAA, 0x0F));
    SetPixel(q34_mem2, 0, 0, RGB(0x33, 0xCC, 0xF0));
    solid = CreateSolidBrush(RGB(0x0F, 0x55, 0xAA));
    old_brush = SelectObject(q34_mem, solid);
    BitBlt(q34_mem, 0, 0, 1, 1, q34_mem2, 0, 0, rop->rop);
    mixed = GetPixel(q34_mem, 0, 0);
    SelectObject(q34_mem, old_brush);
    DeleteObject(solid);
    SelectObject(q34_mem2, q34_mem_default);
    q34_unselect();
    DeleteObject(target);
    DeleteObject(source);

    probe_start("rop");
    probe_str("f", rop->name);
    probe_hex("r", rop->rop);
    probe_u32("ok", (DWORD) done);
    probe_hex("idx", index_read);
    probe_u32("odd", (DWORD) odd);
    probe_hex("c", (DWORD) mixed);
    probe_end();
}

static void q34_rops(void)
{
    HBITMAP pattern_bitmap = q34_new(8, 8);
    DWORD index;
    long x;
    long y;

    probe_phase("rop");
    /* Columns 4..7 white: the pattern's bit 2 of a strip pixel's index. */
    q34_select(pattern_bitmap);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            SetPixel(q34_mem, x, y, x >= 4 ? RGB(255, 255, 255) : RGB(0, 0, 0));
        }
    }
    q34_unselect();
    for (index = 0; index < sizeof(q34_rop_list) / sizeof(q34_rop_list[0]); index++) {
        q34_rop(&q34_rop_list[index], pattern_bitmap);
    }
    DeleteObject(pattern_bitmap);
}

/* ---- mono ------------------------------------------------------------------ */

static void q34_mono(void)
{
    static const BYTE half[2] = {0x0F, 0x00};
    static const WORD stripes[8] = {0x0F0F, 0xF0F0, 0x0F0F, 0xF0F0, 0x3333, 0xCCCC, 0xFFFF, 0x0000};
    HBITMAP mono = CreateBitmap(8, 1, 1, 1, half);
    HBITMAP colour = q34_new(8, 1);
    HBITMAP mono_target = CreateBitmap(8, 1, 1, 1, NULL);
    HBITMAP pattern_bits = CreateBitmap(8, 8, 1, 1, stripes);
    HBITMAP square = q34_new(8, 8);
    HBRUSH brush;
    HGDIOBJ old;

    probe_phase("mono");
    /* Mono onto colour: the destination DC's text and background colours. */
    SelectObject(q34_mem2, mono);
    SetTextColor(q34_mem2, RGB(0, 255, 0));
    SetBkColor(q34_mem2, RGB(255, 255, 0));
    q34_select(colour);
    SetTextColor(q34_mem, RGB(255, 0, 0));
    SetBkColor(q34_mem, RGB(0, 0, 255));
    BitBlt(q34_mem, 0, 0, 8, 1, q34_mem2, 0, 0, SRCCOPY);
    q34_unselect();
    SelectObject(q34_mem2, q34_mem_default);
    q34_strip("m2c", colour, 8, 1);

    /* Colour onto mono: the source DC's background colour becomes white. */
    q34_select(colour);
    SetPixel(q34_mem, 0, 0, RGB(10, 20, 30));
    SetPixel(q34_mem, 1, 0, RGB(200, 100, 50));
    SetPixel(q34_mem, 2, 0, RGB(10, 20, 31));
    SetPixel(q34_mem, 3, 0, RGB(10, 20, 30));
    SetPixel(q34_mem, 4, 0, RGB(255, 255, 255));
    SetPixel(q34_mem, 5, 0, RGB(0, 0, 0));
    SetPixel(q34_mem, 6, 0, RGB(11, 20, 30));
    SetPixel(q34_mem, 7, 0, RGB(10, 20, 30));
    SetBkColor(q34_mem, RGB(10, 20, 30));
    SetTextColor(q34_mem, RGB(200, 100, 50));
    SelectObject(q34_mem2, mono_target);
    BitBlt(q34_mem2, 0, 0, 8, 1, q34_mem, 0, 0, SRCCOPY);
    SelectObject(q34_mem2, q34_mem_default);
    q34_unselect();
    q34_strip("c2m", mono_target, 8, 1);

    /* A mono pattern brush: which DC colours its 0 and 1 bits take. */
    brush = CreatePatternBrush(pattern_bits);
    q34_select(square);
    SetTextColor(q34_mem, RGB(255, 0, 0));
    SetBkColor(q34_mem, RGB(0, 0, 255));
    old = SelectObject(q34_mem, brush);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    SelectObject(q34_mem, old);
    q34_unselect();
    DeleteObject(brush);
    q34_strip("mpat", square, 8, 8);

    /* A hatch brush, opaque and transparent. */
    brush = CreateHatchBrush(HS_DIAGCROSS, RGB(255, 0, 0));
    q34_select(square);
    q34_fill(q34_mem, 0, 0, 8, 8, RGB(255, 255, 255));
    SetBkColor(q34_mem, RGB(0, 0, 255));
    SetBkMode(q34_mem, OPAQUE);
    old = SelectObject(q34_mem, brush);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    q34_unselect();
    q34_strip("hatch_o", square, 8, 8);
    q34_select(square);
    q34_fill(q34_mem, 0, 0, 8, 8, RGB(255, 255, 255));
    SetBkMode(q34_mem, TRANSPARENT);
    SelectObject(q34_mem, brush);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    SelectObject(q34_mem, old);
    SetBkMode(q34_mem, OPAQUE);
    q34_unselect();
    DeleteObject(brush);
    q34_strip("hatch_t", square, 8, 8);
    SetTextColor(q34_mem, RGB(0, 0, 0));
    SetBkColor(q34_mem, RGB(255, 255, 255));

    DeleteObject(mono);
    DeleteObject(colour);
    DeleteObject(mono_target);
    DeleteObject(pattern_bits);
    DeleteObject(square);
}

/* ---- stretch --------------------------------------------------------------- */

static void q34_stretch_one(const char *name, HBITMAP source, long width, long height,
                            long dest_x, long dest_y, long dest_width, long dest_height,
                            int mode)
{
    HBITMAP target = q34_new(8, 8);
    int previous;
    int done;

    q34_select(target);
    q34_fill(q34_mem, 0, 0, 8, 8, RGB(255, 255, 255));
    SelectObject(q34_mem2, source);
    previous = SetStretchBltMode(q34_mem, mode);
    done = StretchBlt(q34_mem, dest_x, dest_y, dest_width, dest_height, q34_mem2, 0, 0, width,
                      height, SRCCOPY);
    probe_start("stretch");
    probe_str("f", name);
    probe_s32("prev", previous);
    probe_s32("mode", GetStretchBltMode(q34_mem));
    probe_s32("ok", done);
    probe_end();
    SetStretchBltMode(q34_mem, previous);
    SelectObject(q34_mem2, q34_mem_default);
    q34_unselect();
    q34_strip(name, target, 8, 8);
    DeleteObject(target);
}

static void q34_stretch(void)
{
    static const WORD checks[8] = {0x5555, 0xAAAA, 0x5555, 0xAAAA,
                                   0x5555, 0xAAAA, 0x5555, 0xAAAA};
    HBITMAP sixteen = q34_sixteen();
    HBITMAP checker = CreateBitmap(8, 8, 1, 1, checks);
    HBITMAP colour_checker = q34_new(8, 8);
    long x;
    long y;

    probe_phase("stretch");
    q34_stretch_one("grow", sixteen, 4, 4, 0, 0, 8, 8, COLORONCOLOR);
    q34_stretch_one("mirror", sixteen, 4, 4, 3, 0, -4, 4, COLORONCOLOR);
    q34_stretch_one("flip", sixteen, 4, 4, 0, 3, 4, -4, COLORONCOLOR);
    q34_stretch_one("shr_cc", sixteen, 4, 4, 0, 0, 2, 2, COLORONCOLOR);
    q34_stretch_one("shr_bow", sixteen, 4, 4, 0, 0, 2, 2, BLACKONWHITE);
    q34_stretch_one("shr_wob", sixteen, 4, 4, 0, 0, 2, 2, WHITEONBLACK);
    q34_stretch_one("shr_ht", sixteen, 4, 4, 0, 0, 2, 2, HALFTONE);
    q34_stretch_one("mck_bow", checker, 8, 8, 0, 0, 4, 4, BLACKONWHITE);
    q34_stretch_one("mck_wob", checker, 8, 8, 0, 0, 4, 4, WHITEONBLACK);
    q34_stretch_one("mck_cc", checker, 8, 8, 0, 0, 4, 4, COLORONCOLOR);
    q34_select(colour_checker);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            SetPixel(q34_mem, x, y, ((x + y) & 1) ? RGB(255, 0, 0) : RGB(0, 0, 255));
        }
    }
    q34_unselect();
    q34_stretch_one("cck_bow", colour_checker, 8, 8, 0, 0, 4, 4, BLACKONWHITE);
    q34_stretch_one("cck_wob", colour_checker, 8, 8, 0, 0, 4, 4, WHITEONBLACK);
    q34_stretch_one("cck_ht", colour_checker, 8, 8, 0, 0, 4, 4, HALFTONE);
    DeleteObject(sixteen);
    DeleteObject(checker);
    DeleteObject(colour_checker);
}

/* ---- patblt ---------------------------------------------------------------- */

static void q34_patblt(void)
{
    HBITMAP square = q34_new(8, 8);
    HBITMAP pattern_bitmap = q34_new(8, 8);
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    HBRUSH pattern;
    HGDIOBJ old;
    POINT origin;
    long x;
    long y;

    probe_phase("patblt");
    q34_select(square);
    old = SelectObject(q34_mem, red);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    SelectObject(q34_mem, blue);
    PatBlt(q34_mem, 0, 0, 4, 8, PATINVERT);
    PatBlt(q34_mem, 0, 4, 8, 2, DSTINVERT);
    PatBlt(q34_mem, 6, 0, 2, 2, BLACKNESS);
    PatBlt(q34_mem, 6, 6, 2, 2, WHITENESS);
    PatBlt(q34_mem, 2, 6, -2, -2, PATCOPY);
    SelectObject(q34_mem, old);
    q34_unselect();
    q34_strip("ops", square, 8, 8);

    /* A pattern brush laid from the DC's brush origin, read before and after a move. */
    q34_select(pattern_bitmap);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            SetPixel(q34_mem, x, y, q34_vga[(x + y * 3) % 16]);
        }
    }
    q34_unselect();
    pattern = CreatePatternBrush(pattern_bitmap);
    q34_select(square);
    SetBrushOrgEx(q34_mem, 0, 0, NULL);
    old = SelectObject(q34_mem, pattern);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    q34_unselect();
    q34_strip("org00", square, 8, 8);
    q34_select(square);
    SetBrushOrgEx(q34_mem, 3, 5, &origin);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    q34_unselect();
    q34_strip("org35", square, 8, 8);
    q34_select(square);
    SelectObject(q34_mem, old);
    UnrealizeObject(pattern);
    SelectObject(q34_mem, pattern);
    PatBlt(q34_mem, 0, 0, 8, 8, PATCOPY);
    GetBrushOrgEx(q34_mem, &origin);
    SelectObject(q34_mem, old);
    SetBrushOrgEx(q34_mem, 0, 0, NULL);
    q34_unselect();
    q34_strip("org35u", square, 8, 8);
    probe_start("brushorg");
    probe_point("org", origin.x, origin.y);
    probe_end();

    DeleteObject(pattern);
    DeleteObject(red);
    DeleteObject(blue);
    DeleteObject(square);
    DeleteObject(pattern_bitmap);
}

/* ---- getdib, setdib ---------------------------------------------------------- */

static void q34_getdib_one(HBITMAP bitmap, WORD bits)
{
    char name[6];
    int lines;
    DWORD crc;
    DWORD table_crc;
    DWORD stride = ((DWORD) (8 * bits + 31) / 32) * 4;

    name[0] = 'g';
    name[1] = (char) ('0' + bits / 10);
    name[2] = (char) ('0' + bits % 10);
    name[3] = '\0';
    q34_header(8, 4, bits, 0);
    probe_zero(q34_bits, sizeof(q34_bits));
    lines = GetDIBits(q34_screen, bitmap, 0, 4, q34_bits, (BITMAPINFO *) &q34_info,
                      DIB_RGB_COLORS);
    crc = probe_crc32(0, q34_bits, stride * 4);
    table_crc = probe_crc32(0, q34_info.colours,
                            bits <= 8 ? ((DWORD) 1 << bits) * sizeof(RGBQUAD) : 0);
    probe_start("getdib");
    probe_str("f", name);
    probe_s32("lines", lines);
    probe_u32("img", q34_info.header.biSizeImage);
    probe_u32("used", q34_info.header.biClrUsed);
    probe_hex("crc", crc);
    probe_hex("tcrc", table_crc);
    probe_end();
    if (bits <= 8) {
        probe_start("getdibt");
        probe_str("f", name);
        probe_hex("c0", *(DWORD *) &q34_info.colours[0]);
        probe_hex("c1", *(DWORD *) &q34_info.colours[1]);
        probe_hex("row0", ((DWORD) q34_bits[0] << 24) | ((DWORD) q34_bits[1] << 16) |
                              ((DWORD) q34_bits[2] << 8) | q34_bits[3]);
        probe_end();
    }
}

static void q34_getdib(void)
{
    HBITMAP bitmap = q34_new(8, 4);
    int lines;
    long x;
    long y;

    probe_phase("getdib");
    q34_select(bitmap);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            SetPixel(q34_mem, x, y, q34_vga[(x + y * 8) % 16]);
        }
    }
    q34_unselect();
    q34_getdib_one(bitmap, 1);
    q34_getdib_one(bitmap, 4);
    q34_getdib_one(bitmap, 8);
    q34_getdib_one(bitmap, 24);
    q34_getdib_one(bitmap, 32);

    /* biBitCount 0: the header alone, filled in from the bitmap. */
    q34_header(0, 0, 0, 0);
    lines = GetDIBits(q34_screen, bitmap, 0, 0, NULL, (BITMAPINFO *) &q34_info, DIB_RGB_COLORS);
    probe_start("getdibh");
    probe_s32("r", lines);
    probe_point("size", q34_info.header.biWidth, q34_info.header.biHeight);
    probe_u32("bpp", q34_info.header.biBitCount);
    probe_u32("comp", q34_info.header.biCompression);
    probe_u32("img", q34_info.header.biSizeImage);
    probe_end();

    /* A selected bitmap. */
    q34_select(bitmap);
    q34_header(8, 4, 24, 0);
    lines = GetDIBits(q34_screen, bitmap, 0, 4, q34_bits, (BITMAPINFO *) &q34_info,
                      DIB_RGB_COLORS);
    q34_unselect();
    probe_start("getdibsel");
    probe_s32("r", lines);
    probe_end();
    DeleteObject(bitmap);
}

/* A 4x2 four-bit DIB of indexes 1..8 with the VGA colours as its table. */
static void q34_dib4(long height)
{
    DWORD index;

    q34_header(4, height, 4, 16);
    for (index = 0; index < 16; index++) {
        q34_info.colours[index].rgbRed = GetRValue(q34_vga[index]);
        q34_info.colours[index].rgbGreen = GetGValue(q34_vga[index]);
        q34_info.colours[index].rgbBlue = GetBValue(q34_vga[index]);
    }
    probe_zero(q34_bits, 8);
    q34_bits[0] = 0x12;
    q34_bits[1] = 0x34;
    q34_bits[4] = 0x56;
    q34_bits[5] = 0x78;
}

static void q34_setdib(void)
{
    HBITMAP target = q34_new(8, 4);
    int r;
    DWORD index;

    probe_phase("setdib");
    q34_select(target);
    q34_fill(q34_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    q34_unselect();
    q34_dib4(2);
    r = SetDIBits(q34_screen, target, 0, 2, q34_bits, (BITMAPINFO *) &q34_info, DIB_RGB_COLORS);
    probe_start("setdib");
    probe_str("f", "bottomup");
    probe_s32("r", r);
    probe_end();
    q34_strip("set4", target, 8, 4);

    q34_dib4(-2);
    r = SetDIBits(q34_screen, target, 0, 2, q34_bits, (BITMAPINFO *) &q34_info, DIB_RGB_COLORS);
    probe_start("setdib");
    probe_str("f", "topdown");
    probe_s32("r", r);
    probe_end();
    q34_strip("set4td", target, 8, 4);

    q34_select(target);
    q34_fill(q34_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    q34_dib4(2);
    r = SetDIBitsToDevice(q34_mem, 2, 1, 4, 2, 0, 0, 0, 2, q34_bits, (BITMAPINFO *) &q34_info,
                          DIB_RGB_COLORS);
    q34_unselect();
    probe_start("todev");
    probe_s32("r", r);
    probe_end();
    q34_strip("todev", target, 8, 4);

    q34_select(target);
    q34_fill(q34_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    r = StretchDIBits(q34_mem, 0, 0, 8, 4, 0, 0, 4, 2, q34_bits, (BITMAPINFO *) &q34_info,
                      DIB_RGB_COLORS, SRCCOPY);
    q34_unselect();
    probe_start("sdib");
    probe_s32("r", r);
    probe_end();
    q34_strip("sdib", target, 8, 4);

    q34_select(target);
    q34_fill(q34_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    r = StretchDIBits(q34_mem, 7, 0, -8, 4, 0, 0, 4, 2, q34_bits, (BITMAPINFO *) &q34_info,
                      DIB_RGB_COLORS, SRCINVERT);
    q34_unselect();
    probe_start("sdibmx");
    probe_s32("r", r);
    probe_end();
    q34_strip("sdibmx", target, 8, 4);

    /* DIB_PAL_COLORS: the table holds indexes into the DC's palette (the default one). */
    probe_zero(&q34_pal_info, sizeof(q34_pal_info));
    q34_pal_info.header.biSize = sizeof(BITMAPINFOHEADER);
    q34_pal_info.header.biWidth = 4;
    q34_pal_info.header.biHeight = 2;
    q34_pal_info.header.biPlanes = 1;
    q34_pal_info.header.biBitCount = 4;
    q34_pal_info.header.biCompression = BI_RGB;
    q34_pal_info.header.biClrUsed = 16;
    for (index = 0; index < 16; index++) {
        q34_pal_info.indexes[index] = (WORD) index;
    }
    q34_select(target);
    q34_fill(q34_mem, 0, 0, 8, 4, RGB(255, 255, 255));
    r = SetDIBitsToDevice(q34_mem, 0, 0, 4, 2, 0, 0, 0, 2, q34_bits,
                          (BITMAPINFO *) &q34_pal_info, DIB_PAL_COLORS);
    q34_unselect();
    probe_start("palcol");
    probe_s32("r", r);
    probe_end();
    q34_strip("palcol", target, 8, 4);
    DeleteObject(target);
}

/* ---- load ------------------------------------------------------------------ */

static void q34_load(void)
{
    static const char *const own[4] = {"Q34B1", "Q34B4", "Q34B8", "Q34B24"};
    DWORD index;

    probe_phase("load");
    for (index = 0; index < 4; index++) {
        HBITMAP bitmap = LoadBitmapA(q34_instance, own[index]);

        q34_bitmap_line(own[index], bitmap);
        if (bitmap != NULL) {
            q34_strip(own[index], bitmap, 16, 8);
            DeleteObject(bitmap);
        }
    }
    for (index = 0; index < sizeof(q34_obms) / sizeof(q34_obms[0]); index++) {
        HBITMAP bitmap = LoadBitmapA(NULL, MAKEINTRESOURCE(q34_obms[index].id));

        q34_sum("obm", q34_obms[index].name, bitmap);
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
    }
}

/* ---- screen ---------------------------------------------------------------- */

static void q34_screen_phase(void)
{
    HDC dc = GetDC(q34_m);
    HBITMAP copy = q34_new(64, 8);
    COLORREF read;
    long x;

    probe_phase("screen");
    for (x = 0; x < 8; x++) {
        q34_fill(dc, x * 8, 0, x * 8 + 8, 8, q34_vga[x + 8]);
    }
    q34_fill(dc, 0, 8, 80, 32, RGB(255, 255, 255));
    q34_select(copy);
    BitBlt(q34_mem, 0, 0, 64, 8, dc, 0, 0, SRCCOPY);
    BitBlt(dc, 8, 16, 64, 8, q34_mem, 0, 0, SRCCOPY);
    q34_unselect();
    BitBlt(dc, 4, 24, 64, 8, dc, 0, 0, SRCCOPY);
    BitBlt(dc, 2, 0, 64, 8, dc, 0, 0, SRCCOPY);
    read = GetPixel(q34_screen, 0, 0);
    ReleaseDC(q34_m, dc);
    probe_px_client("client", q34_m, 0, 0, 80, 32);
    probe_start("screenpx");
    probe_u32("read", read != CLR_INVALID);
    probe_end();
    DeleteObject(copy);
}

/* ---- palette --------------------------------------------------------------- */

static void q34_palette(void)
{
    static PALETTEENTRY entries[Q34_TABLE];
    HPALETTE halftone = CreateHalftonePalette(q34_screen);
    HPALETTE stock = (HPALETTE) GetStockObject(DEFAULT_PALETTE);
    HPALETTE old;
    UINT count = 0;
    UINT stock_count = 0;
    UINT system_count;
    UINT realized;
    WORD stock_entries = 0;
    DWORD crc = 0;

    probe_phase("palette");
    if (halftone != NULL) {
        count = GetPaletteEntries(halftone, 0, Q34_TABLE, entries);
        crc = probe_crc32(0, entries, count * sizeof(PALETTEENTRY));
    }
    stock_count = GetPaletteEntries(stock, 0, Q34_TABLE, entries);
    GetObjectA(stock, sizeof(stock_entries), &stock_entries);
    system_count = GetSystemPaletteEntries(q34_screen, 0, Q34_TABLE, entries);
    old = SelectPalette(q34_mem, halftone != NULL ? halftone : stock, FALSE);
    realized = RealizePalette(q34_mem);
    probe_start("palette");
    probe_set("half", halftone);
    probe_u32("n", count);
    probe_hex("crc", crc);
    probe_u32("stock", stock_count);
    probe_u32("obj", stock_entries);
    probe_u32("sys", system_count);
    probe_str("oldstock", old == stock ? "yes" : "no");
    probe_u32("real", realized);
    probe_end();
    SelectPalette(q34_mem, old, FALSE);
    probe_start("nearest");
    probe_hex("scr", (DWORD) GetNearestColor(q34_screen, RGB(1, 2, 3)));
    probe_hex("scr2", (DWORD) GetNearestColor(q34_screen, RGB(250, 128, 7)));
    probe_hex("mono", (DWORD) GetNearestColor(q34_mem, RGB(100, 100, 100)));
    probe_hex("mono2", (DWORD) GetNearestColor(q34_mem, RGB(160, 160, 160)));
    probe_end();
    if (halftone != NULL) {
        DeleteObject(halftone);
    }
}

/* ---- limits ---------------------------------------------------------------- */

static void q34_limits(void)
{
    HBITMAP bitmap = q34_new(4, 4);
    HGDIOBJ second;
    BOOL deleted;
    DWORD type_after;
    DWORD type_final;
    BOOL deleted_again;
    BOOL stock;

    probe_phase("limits");
    q34_select(bitmap);
    second = SelectObject(q34_mem2, bitmap);
    deleted = DeleteObject(bitmap);
    type_after = GetObjectType(bitmap);
    q34_unselect();
    if (second != NULL) {
        SelectObject(q34_mem2, q34_mem_default);
    }
    deleted_again = DeleteObject(bitmap);
    type_final = GetObjectType(bitmap);
    stock = DeleteObject(GetStockObject(BLACK_BRUSH));
    probe_start("limits");
    probe_set("second", second);
    probe_u32("del", (DWORD) deleted);
    probe_u32("type", type_after);
    probe_u32("del2", (DWORD) deleted_again);
    probe_u32("type2", type_final);
    probe_u32("stock", (DWORD) stock);
    probe_end();
}

/* ---- the program ----------------------------------------------------------- */

static LRESULT CALLBACK q34_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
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

    probe_begin(Q34_ID);
    probe_in_init(Q34_ID);
    q34_instance = GetModuleHandleA(NULL);
    probe_env("start");

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q34_proc;
    wc.hInstance = q34_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q34";
    RegisterClassA(&wc);
    q34_m = CreateWindowExA(0, "W95T_Q34", "Q34", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, q34_instance, NULL);
    probe_name_window(q34_m, "m");
    ShowWindow(q34_m, SW_SHOW);
    UpdateWindow(q34_m);
    probe_in_park();
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }

    q34_screen = GetDC(NULL);
    q34_mem = CreateCompatibleDC(q34_screen);
    q34_mem2 = CreateCompatibleDC(q34_screen);
    q34_mem_default = (HBITMAP) GetCurrentObject(q34_mem, OBJ_BITMAP);

    q34_caps();
    q34_create();
    q34_dibsec();
    q34_rops();
    q34_mono();
    q34_stretch();
    q34_patblt();
    q34_getdib();
    q34_setdib();
    q34_load();
    q34_screen_phase();
    q34_palette();
    q34_limits();

    DeleteDC(q34_mem);
    DeleteDC(q34_mem2);
    ReleaseDC(NULL, q34_screen);
    probe_env("end");
    DestroyWindow(q34_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    probe_check(!IsWindow(q34_m), "closed");
    probe_finish();
}
