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
 * Which pixels of a DIB turn white when SetDIBitsToDevice or StretchDIBits
 * draws it into a monochrome destination. Paint's monochrome save draws its
 * picture so; a DIB has no DC of its own, and this system turns white what
 * equals the destination DC's background colour, as a blit turns white what
 * equals its source DC's. Nothing measured it.
 *
 * Three destinations, 16 by 8: a 1-bit DIB section whose table is black then
 * white, one whose table is white then black, and a monochrome bitmap. Six
 * sources, 8 by 1: 1-bit DIBs whose tables are black and white, white and
 * black, red and blue, black and grey (each bit pattern 01010101), a 24-bit
 * DIB of eight colours and a 4-bit one of eight VGA colours. Each source is
 * drawn by each call into rows 0 to 4 of a destination filled with ones, the
 * destination DC's background and text colours changed before each row:
 *   0 white on black text (the default), 1 black on white, 2 red on black,
 *   3 grey 808080 on black, 4 blue on white (the red-and-blue table's 1, the
 *   colour DIB's sixth pixel).
 * A "mono" line holds each row's answer and its first byte as written (the
 * leftmost pixel in the top bit); the second byte, which no call reaches,
 * stays FF. The same pixels blitted from a 24-bit memory DC whose background
 * is the row's colour, the rule a blit follows, are the "blt" lines.
 * Needs no input; opens no window.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define QM_ID "Q100MONO"
#define QM_ROWS 5

typedef struct QmInfo
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[16];
} QmInfo;

static const COLORREF qm_backs[QM_ROWS] = {RGB(255, 255, 255), RGB(0, 0, 0), RGB(255, 0, 0),
                                           RGB(128, 128, 128), RGB(0, 0, 255)};
static const COLORREF qm_texts[QM_ROWS] = {RGB(0, 0, 0), RGB(255, 255, 255), RGB(0, 0, 0),
                                           RGB(0, 0, 0), RGB(255, 255, 255)};

static const COLORREF qm_vga[16] = {
    RGB(0, 0, 0),       RGB(128, 0, 0),   RGB(0, 128, 0),   RGB(128, 128, 0),
    RGB(0, 0, 128),     RGB(128, 0, 128), RGB(0, 128, 128), RGB(192, 192, 192),
    RGB(128, 128, 128), RGB(255, 0, 0),   RGB(0, 255, 0),   RGB(255, 255, 0),
    RGB(0, 0, 255),     RGB(255, 0, 255), RGB(0, 255, 255), RGB(255, 255, 255),
};

/* The colour DIB's eight pixels. */
static const COLORREF qm_colours[8] = {RGB(0, 0, 0),       RGB(255, 255, 255), RGB(255, 0, 0),
                                       RGB(128, 128, 128), RGB(192, 192, 192), RGB(0, 0, 255),
                                       RGB(127, 127, 127), RGB(64, 64, 64)};

/* The 4-bit DIB's eight indexes: black, white, red, grey, silver, blue, lime, yellow. */
static const BYTE qm_nibbles[4] = {0x0F, 0x98, 0x7C, 0xAB};

static const char *const qm_dest_names[3] = {"sbw", "swb", "ddb"};
static const char *const qm_source_names[6] = {"bw", "wb", "rb", "kg", "c24", "c4"};
static const char *const qm_call_names[2] = {"todev", "stretch"};

static HDC qm_screen;
static HDC qm_mem;
static HDC qm_source_dc;
static HBITMAP qm_mem_default;
static HBITMAP qm_source_default;
static QmInfo qm_dest_info;
static QmInfo qm_source_info;
static BYTE qm_source_bits[32];
static BYTE qm_ddb_bits[16];

static void qm_hex2(char *out, DWORD value)
{
    static const char digits[] = "0123456789ABCDEF";

    out[0] = digits[(value >> 4) & 0xF];
    out[1] = digits[value & 0xF];
    out[2] = '\0';
}

static void qm_entry(RGBQUAD *entry, COLORREF colour)
{
    entry->rgbRed = GetRValue(colour);
    entry->rgbGreen = GetGValue(colour);
    entry->rgbBlue = GetBValue(colour);
    entry->rgbReserved = 0;
}

/* Source @p which into qm_source_info and qm_source_bits. */
static void qm_source(int which)
{
    static const COLORREF pairs[4][2] = {
        {RGB(0, 0, 0), RGB(255, 255, 255)},
        {RGB(255, 255, 255), RGB(0, 0, 0)},
        {RGB(255, 0, 0), RGB(0, 0, 255)},
        {RGB(0, 0, 0), RGB(128, 128, 128)},
    };
    DWORD index;

    probe_zero(&qm_source_info, sizeof(qm_source_info));
    probe_zero(qm_source_bits, sizeof(qm_source_bits));
    qm_source_info.header.biSize = sizeof(BITMAPINFOHEADER);
    qm_source_info.header.biWidth = 8;
    qm_source_info.header.biHeight = 1;
    qm_source_info.header.biPlanes = 1;
    qm_source_info.header.biCompression = BI_RGB;
    if (which < 4) {
        qm_source_info.header.biBitCount = 1;
        qm_entry(&qm_source_info.colours[0], pairs[which][0]);
        qm_entry(&qm_source_info.colours[1], pairs[which][1]);
        qm_source_bits[0] = 0x55;
    } else if (which == 4) {
        qm_source_info.header.biBitCount = 24;
        for (index = 0; index < 8; index++) {
            qm_source_bits[index * 3] = GetBValue(qm_colours[index]);
            qm_source_bits[index * 3 + 1] = GetGValue(qm_colours[index]);
            qm_source_bits[index * 3 + 2] = GetRValue(qm_colours[index]);
        }
    } else {
        qm_source_info.header.biBitCount = 4;
        for (index = 0; index < 16; index++) {
            qm_entry(&qm_source_info.colours[index], qm_vga[index]);
        }
        for (index = 0; index < 4; index++) {
            qm_source_bits[index] = qm_nibbles[index];
        }
    }
}

/* Destination @p which, filled with ones, selected into qm_mem; its bits come back in @p bits. */
static HBITMAP qm_dest(int which, BYTE **bits)
{
    HBITMAP bitmap;
    DWORD index;

    *bits = NULL;
    if (which == 2) {
        for (index = 0; index < sizeof(qm_ddb_bits); index++) {
            qm_ddb_bits[index] = 0xFF;
        }
        bitmap = CreateBitmap(16, 8, 1, 1, qm_ddb_bits);
    } else {
        probe_zero(&qm_dest_info, sizeof(qm_dest_info));
        qm_dest_info.header.biSize = sizeof(BITMAPINFOHEADER);
        qm_dest_info.header.biWidth = 16;
        qm_dest_info.header.biHeight = -8;
        qm_dest_info.header.biPlanes = 1;
        qm_dest_info.header.biBitCount = 1;
        qm_dest_info.header.biCompression = BI_RGB;
        qm_entry(&qm_dest_info.colours[0], which == 0 ? RGB(0, 0, 0) : RGB(255, 255, 255));
        qm_entry(&qm_dest_info.colours[1], which == 0 ? RGB(255, 255, 255) : RGB(0, 0, 0));
        bitmap = CreateDIBSection(qm_screen, (BITMAPINFO *) &qm_dest_info, DIB_RGB_COLORS,
                                  (VOID **) bits, NULL, 0);
        if (bitmap != NULL && *bits != NULL) {
            for (index = 0; index < 32; index++) {
                (*bits)[index] = 0xFF;
            }
        }
    }
    if (bitmap != NULL) {
        SelectObject(qm_mem, bitmap);
    }
    return bitmap;
}

/* Row @p row's two bytes, from the section's bits or the bitmap's. */
static void qm_row_bytes(int which, HBITMAP bitmap, const BYTE *bits, int row, BYTE *out)
{
    GdiFlush();
    if (which == 2) {
        probe_zero(qm_ddb_bits, sizeof(qm_ddb_bits));
        SelectObject(qm_mem, qm_mem_default);
        GetBitmapBits(bitmap, sizeof(qm_ddb_bits), qm_ddb_bits);
        SelectObject(qm_mem, bitmap);
        out[0] = qm_ddb_bits[row * 2];
        out[1] = qm_ddb_bits[row * 2 + 1];
    } else if (bits != NULL) {
        out[0] = bits[row * 4];
        out[1] = bits[row * 4 + 1];
    } else {
        out[0] = out[1] = 0;
    }
}

/* One destination, one source, one call (2 for the blit from qm_source_dc). */
static void qm_case(int dest, int source, int call)
{
    static const char *const keys[QM_ROWS] = {"b0", "b1", "b2", "b3", "b4"};
    char answers[QM_ROWS + 1];
    char texts[QM_ROWS][3];
    char rest[3];
    BYTE bytes[2];
    BYTE *bits;
    HBITMAP bitmap = qm_dest(dest, &bits);
    int row;

    if (bitmap == NULL) {
        probe_start(call == 2 ? "blt" : "mono");
        probe_str("d", qm_dest_names[dest]);
        probe_str("dest", "null");
        probe_end();
        return;
    }
    for (row = 0; row < QM_ROWS; row++) {
        int answer;

        SetBkColor(qm_mem, qm_backs[row]);
        SetTextColor(qm_mem, qm_texts[row]);
        if (call == 0) {
            answer = SetDIBitsToDevice(qm_mem, 0, row, 8, 1, 0, 0, 0, 1, qm_source_bits,
                                       (BITMAPINFO *) &qm_source_info, DIB_RGB_COLORS);
        } else if (call == 1) {
            answer = StretchDIBits(qm_mem, 0, row, 8, 1, 0, 0, 8, 1, qm_source_bits,
                                   (BITMAPINFO *) &qm_source_info, DIB_RGB_COLORS, SRCCOPY);
        } else {
            SetBkColor(qm_source_dc, qm_backs[row]);
            SetTextColor(qm_source_dc, qm_texts[row]);
            answer = BitBlt(qm_mem, 0, row, 8, 1, qm_source_dc, 0, 0, SRCCOPY);
        }
        answers[row] = (char) (answer >= 0 && answer <= 9 ? '0' + answer : '?');
    }
    answers[QM_ROWS] = '\0';
    for (row = 0; row < QM_ROWS; row++) {
        qm_row_bytes(dest, bitmap, bits, row, bytes);
        qm_hex2(texts[row], bytes[0]);
        if (row == 0) {
            qm_hex2(rest, bytes[1]);
        }
    }
    probe_start(call == 2 ? "blt" : "mono");
    probe_str("d", qm_dest_names[dest]);
    probe_str("s", qm_source_names[source]);
    probe_str("c", call == 2 ? "blt" : qm_call_names[call]);
    probe_str("r", answers);
    for (row = 0; row < QM_ROWS; row++) {
        probe_str(keys[row], texts[row]);
    }
    probe_str("x", rest);
    probe_end();
    SelectObject(qm_mem, qm_mem_default);
    DeleteObject(bitmap);
}

/* Each destination's table and the colour GetPixel reads for a 0 and a 1. */
static void qm_tables(void)
{
    int dest;

    for (dest = 0; dest < 3; dest++) {
        BYTE *bits;
        HBITMAP bitmap = qm_dest(dest, &bits);
        COLORREF one;
        COLORREF zero;

        if (bitmap == NULL) {
            continue;
        }
        if (bits != NULL) {
            bits[0] = 0x80;
        } else {
            qm_ddb_bits[0] = 0x80;
            SelectObject(qm_mem, qm_mem_default);
            SetBitmapBits(bitmap, sizeof(qm_ddb_bits), qm_ddb_bits);
            SelectObject(qm_mem, bitmap);
        }
        GdiFlush();
        one = GetPixel(qm_mem, 0, 0);
        zero = GetPixel(qm_mem, 1, 0);
        probe_start("dest");
        probe_str("d", qm_dest_names[dest]);
        probe_hex("px1", one);
        probe_hex("px0", zero);
        probe_end();
        SelectObject(qm_mem, qm_mem_default);
        DeleteObject(bitmap);
    }
}

void w95t_entry(void)
{
    HBITMAP colours;
    int dest;
    int source;
    int call;

    probe_no_fault_box();
    probe_begin(QM_ID);
    probe_in_init(QM_ID);
    probe_env("start");
    qm_screen = GetDC(NULL);
    qm_mem = CreateCompatibleDC(qm_screen);
    qm_source_dc = CreateCompatibleDC(qm_screen);
    qm_mem_default = (HBITMAP) GetCurrentObject(qm_mem, OBJ_BITMAP);
    qm_source_default = (HBITMAP) GetCurrentObject(qm_source_dc, OBJ_BITMAP);
    colours = CreateCompatibleBitmap(qm_screen, 8, 1);
    SelectObject(qm_source_dc, colours);

    qm_tables();
    for (source = 0; source < 6; source++) {
        qm_source(source);
        SetDIBitsToDevice(qm_source_dc, 0, 0, 8, 1, 0, 0, 0, 1, qm_source_bits,
                          (BITMAPINFO *) &qm_source_info, DIB_RGB_COLORS);
        for (dest = 0; dest < 3; dest++) {
            for (call = 0; call < 3; call++) {
                qm_case(dest, source, call);
            }
        }
    }

    SelectObject(qm_source_dc, qm_source_default);
    DeleteObject(colours);
    DeleteDC(qm_source_dc);
    DeleteDC(qm_mem);
    ReleaseDC(NULL, qm_screen);
    probe_env("end");
    probe_finish();
}
