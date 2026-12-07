/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The clipboard's formats other than text (ADR-249), between two processes,
 * built twice from this source (ROLE).
 *
 * The first puts a format of its own, a DIB and a palette there; a metafile
 * and a format with no data are refused. It reads its own bytes back through
 * another handle, and the DIB as the bitmap made from it. Then it ends, and
 * the data stays.
 *
 * The second finds every format, reads each into its own memory and objects,
 * then empties the clipboard and puts a bitmap, which is offered as a DIB
 * too, and empties it again. Then it puts 40 formats at once, then 2 MB, a
 * 640x480 DIB and 1 MB at once, then 100 KB of text, each held whole as
 * Windows 95 held them (run 12's Q100CLIP many, big, bigtext). One bit per
 * rule that held, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    unsigned long biSize;
    long biWidth;
    long biHeight;
    unsigned short biPlanes;
    unsigned short biBitCount;
    unsigned long biCompression;
    unsigned long biSizeImage;
    long biXPelsPerMeter;
    long biYPelsPerMeter;
    unsigned long biClrUsed;
    unsigned long biClrImportant;
} BITMAPINFOHEADER;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

typedef struct
{
    unsigned short palVersion;
    unsigned short palNumEntries;
    unsigned char entries[3][4];
} LOGPALETTE3;

#define CF_TEXT 1U
#define CF_BITMAP 2U
#define CF_METAFILEPICT 3U
#define CF_DIB 8U
#define CF_PALETTE 9U
#define GMEM_MOVEABLE 0x0002U
#define GMEM_DDESHARE 0x2000U

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) int __stdcall EmptyClipboard(void);
__declspec(dllimport) void *__stdcall SetClipboardData(unsigned int uFormat, void *hMem);
__declspec(dllimport) void *__stdcall GetClipboardData(unsigned int uFormat);
__declspec(dllimport) unsigned int __stdcall EnumClipboardFormats(unsigned int format);
__declspec(dllimport) int __stdcall CountClipboardFormats(void);
__declspec(dllimport) int __stdcall IsClipboardFormatAvailable(unsigned int format);
__declspec(dllimport) unsigned int __stdcall RegisterClipboardFormatA(const char *lpszFormat);
__declspec(dllimport) int __stdcall GetClipboardFormatNameA(unsigned int format,
                                                            char *lpszFormatName,
                                                            int cchMaxCount);

__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int x, int y,
                                                       unsigned long color);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall GetObjectA(void *h, int c, void *pv);
__declspec(dllimport) void *__stdcall CreatePalette(const void *plpal);
__declspec(dllimport) unsigned int __stdcall GetPaletteEntries(void *hpal, unsigned int iStart,
                                                               unsigned int cEntries,
                                                               void *pPalEntries);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);

static const char private_name[] = "Forever95 Bytes";
static const char private_bytes[] = "hello";

/* A 2x2 24-bit DIB, bottom up: red, green below; blue, white above. */
static const unsigned char dib_pixels[16] = {
    0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0, 0, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0, 0,
};

static const LOGPALETTE3 palette_given = {
    0x300,
    3,
    {{0x10, 0x20, 0x30, 0}, {0x40, 0x50, 0x60, 0}, {0x70, 0x80, 0x90, 0}},
};

static unsigned long checks;


static int same(const void *left, const void *right, unsigned long length)
{
    const unsigned char *a = left;
    const unsigned char *b = right;

    for (unsigned long index = 0; index < length; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }

    return 1;
}

/* Whether the format is named so, in full and cut to five bytes; CF_DIB has no name. */
static int named(unsigned int format)
{
    char name[32];
    char cut[6];

    return GetClipboardFormatNameA(format, name, sizeof(name)) == sizeof(private_name) - 1 &&
           same(name, private_name, sizeof(private_name)) &&
           GetClipboardFormatNameA(format, cut, sizeof(cut)) == 5 && same(cut, "Forev", 6) &&
           GetClipboardFormatNameA(CF_DIB, name, sizeof(name)) == 0;
}

#if ROLE == 1

static void *block_of(const void *bytes, unsigned long length)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, length);
    unsigned char *into = block != 0 ? GlobalLock(block) : 0;

    if (into == 0) {
        return 0;
    }
    for (unsigned long index = 0; index < length; index++) {
        into[index] = ((const unsigned char *) bytes)[index];
    }
    (void) GlobalUnlock(block);

    return block;
}

static void *dib_block(void)
{
    unsigned char packed[sizeof(BITMAPINFOHEADER) + sizeof(dib_pixels)];
    BITMAPINFOHEADER header = {sizeof(BITMAPINFOHEADER), 2, 2, 1, 24, 0, 0, 0, 0, 0, 0};

    for (unsigned long index = 0; index < sizeof(header); index++) {
        packed[index] = ((const unsigned char *) &header)[index];
    }
    for (unsigned long index = 0; index < sizeof(dib_pixels); index++) {
        packed[sizeof(header) + index] = dib_pixels[index];
    }

    return block_of(packed, sizeof(packed));
}

#endif

/* Whether a block holds these bytes first, in a block of its own. */
static int block_holds(void *block, void *given, const void *bytes, unsigned long length)
{
    const void *seen = block != 0 ? GlobalLock(block) : 0;
    int held = seen != 0 && block != given && GlobalSize(block) >= length &&
               same(seen, bytes, length);

    if (seen != 0) {
        (void) GlobalUnlock(block);
    }

    return held;
}

/* Whether a bitmap is the 2x2 DIB's picture. */
static int is_the_dib(void *bitmap)
{
    BITMAP shape;
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *old = dc != 0 && bitmap != 0 ? SelectObject(dc, bitmap) : 0;
    int matches = old != 0 && GetObjectA(bitmap, sizeof(shape), &shape) == sizeof(shape) &&
                  shape.bmWidth == 2 && shape.bmHeight == 2 &&
                  GetPixel(dc, 0, 1) == 0x0000FFUL && GetPixel(dc, 1, 1) == 0x00FF00UL &&
                  GetPixel(dc, 0, 0) == 0xFF0000UL && GetPixel(dc, 1, 0) == 0xFFFFFFUL;

    if (old != 0) {
        (void) SelectObject(dc, old);
    }
    if (dc != 0) {
        (void) DeleteDC(dc);
    }
    (void) ReleaseDC(0, screen);

    return matches;
}

#if ROLE == 1

/* The palette and its DIB are the clipboard's once put there, so neither is deleted. */
void mainCRTStartup(void)
{
    unsigned int private_format = RegisterClipboardFormatA(private_name);
    void *bytes = block_of(private_bytes, sizeof(private_bytes));
    void *dib = dib_block();
    void *palette = CreatePalette(&palette_given);
    void *refused = block_of(private_bytes, sizeof(private_bytes));

    if (OpenClipboard(0) && EmptyClipboard() && private_format >= 0xC000U &&
        SetClipboardData(private_format, bytes) == bytes && SetClipboardData(CF_DIB, dib) == dib &&
        SetClipboardData(CF_PALETTE, palette) == palette) {
        checks |= APP_CLIPF_SET;
    }
    if (SetClipboardData(CF_METAFILEPICT, refused) == 0 && SetClipboardData(CF_BITMAP, 0) == 0 &&
        !IsClipboardFormatAvailable(CF_METAFILEPICT)) {
        checks |= APP_CLIPF_REFUSED;
    }
    if (CountClipboardFormats() == 4 && EnumClipboardFormats(0) == private_format &&
        EnumClipboardFormats(private_format) == CF_DIB &&
        EnumClipboardFormats(CF_DIB) == CF_PALETTE &&
        EnumClipboardFormats(CF_PALETTE) == CF_BITMAP && EnumClipboardFormats(CF_BITMAP) == 0) {
        checks |= APP_CLIPF_ORDER;
    }
    if (block_holds(GetClipboardData(private_format), bytes, private_bytes,
                    sizeof(private_bytes))) {
        checks |= APP_CLIPF_BYTES;
    }
    if (is_the_dib(GetClipboardData(CF_BITMAP))) {
        checks |= APP_CLIPF_BITMAP;
    }
    if (named(private_format)) {
        checks |= APP_CLIPF_NAMES;
    }
    (void) CloseClipboard();

    ExitProcess(APP_CHECKS_STATUS(checks));
}

#else

/* A block of @p length bytes of @p fill on the clipboard as @p format, and whether it was taken. */
static int put_block(unsigned int format, unsigned long length, unsigned char fill)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, length);
    unsigned char *bytes = block != 0 ? GlobalLock(block) : 0;

    if (bytes == 0) {
        return 0;
    }
    for (unsigned long index = 0; index < length; index++) {
        bytes[index] = fill;
    }
    (void) GlobalUnlock(block);

    return SetClipboardData(format, block) != 0;
}

/* The clipboard's block for @p format: at least @p length bytes, and @p fill at each end. */
static int got_block(unsigned int format, unsigned long length, unsigned char fill)
{
    void *block = GetClipboardData(format);
    const unsigned char *bytes = block != 0 ? GlobalLock(block) : 0;
    int whole = bytes != 0 && GlobalSize(block) >= length && bytes[0] == fill &&
                bytes[length - 1] == fill;

    if (bytes != 0) {
        (void) GlobalUnlock(block);
    }

    return whole;
}

static int holds_many(void)
{
    char name[16] = "F95 many A";
    unsigned int first = 0;
    int put = 0;

    if (!EmptyClipboard()) {
        return 0;
    }
    for (int index = 0; index < 40; index++) {
        unsigned int format;

        name[8] = (char) ('A' + index / 26);
        name[9] = (char) ('a' + index % 26);
        format = RegisterClipboardFormatA(name);
        first = first != 0 ? first : format;
        put += format != 0 && put_block(format, 4, (unsigned char) index);
    }

    return put == 40 && CountClipboardFormats() == 40 && EnumClipboardFormats(0) == first &&
           got_block(first, 4, 0);
}

static int holds_big(void)
{
    unsigned int two = RegisterClipboardFormatA("F95 two MB");
    unsigned int one = RegisterClipboardFormatA("F95 one MB");

    return EmptyClipboard() && put_block(two, 2097152UL, 0x22) &&
           put_block(CF_DIB, 40UL + 640UL * 480UL * 3UL, 0x40) && put_block(one, 1048576UL, 0x11) &&
           got_block(two, 2097152UL, 0x22) && got_block(one, 1048576UL, 0x11) &&
           CountClipboardFormats() >= 3;
}

static int holds_long_text(void)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 102400UL);
    char *text = block != 0 ? GlobalLock(block) : 0;
    unsigned long length = 0;

    if (text == 0 || !EmptyClipboard()) {
        return 0;
    }
    for (unsigned long index = 0; index < 102399UL; index++) {
        text[index] = (char) ('a' + index % 26);
    }
    text[102399] = 0;
    (void) GlobalUnlock(block);
    if (SetClipboardData(CF_TEXT, block) == 0) {
        return 0;
    }
    block = GetClipboardData(CF_TEXT);
    text = block != 0 ? GlobalLock(block) : 0;
    while (text != 0 && length < 200000UL && text[length] != 0) {
        length++;
    }
    if (text != 0) {
        (void) GlobalUnlock(block);
    }

    return length == 102399UL;
}

void mainCRTStartup(void)
{
    unsigned int private_format = RegisterClipboardFormatA(private_name);
    unsigned char entries[3][4];
    void *palette;
    void *dib;

    if (OpenClipboard(0) && IsClipboardFormatAvailable(private_format) &&
        IsClipboardFormatAvailable(CF_DIB) && IsClipboardFormatAvailable(CF_BITMAP) &&
        IsClipboardFormatAvailable(CF_PALETTE)) {
        checks |= APP_CLIPS_KEPT;
    }
    if (block_holds(GetClipboardData(private_format), 0, private_bytes, sizeof(private_bytes))) {
        checks |= APP_CLIPS_BYTES;
    }
    palette = GetClipboardData(CF_PALETTE);
    if (palette != 0 && GetPaletteEntries(palette, 0, 3, entries) == 3 &&
        same(entries, palette_given.entries, sizeof(entries))) {
        checks |= APP_CLIPS_PALETTE;
    }
    if (is_the_dib(GetClipboardData(CF_BITMAP))) {
        checks |= APP_CLIPS_BITMAP;
    }
    dib = GetClipboardData(CF_DIB);
    if (dib != 0) {
        const unsigned char *packed = GlobalLock(dib);
        const BITMAPINFOHEADER *header = (const BITMAPINFOHEADER *) packed;

        if (packed != 0 && header->biWidth == 2 && header->biHeight == 2 &&
            header->biBitCount == 24 &&
            same(packed + sizeof(BITMAPINFOHEADER), dib_pixels, sizeof(dib_pixels))) {
            checks |= APP_CLIPS_DIB;
        }
        (void) GlobalUnlock(dib);
    }

    /* A bitmap put there is offered as a DIB too, after it. */
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 3, 1);
    void *old = SelectObject(dc, bitmap);

    (void) SetPixel(dc, 0, 0, 0x0000FFUL);
    (void) SetPixel(dc, 1, 0, 0x00FF00UL);
    (void) SetPixel(dc, 2, 0, 0xFF0000UL);
    (void) SelectObject(dc, old);
    (void) DeleteDC(dc);
    (void) ReleaseDC(0, screen);
    if (EmptyClipboard() && SetClipboardData(CF_BITMAP, bitmap) == bitmap &&
        CountClipboardFormats() == 2 && EnumClipboardFormats(0) == CF_BITMAP &&
        EnumClipboardFormats(CF_BITMAP) == CF_DIB) {
        static const unsigned char row[12] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00,
                                              0xFF, 0x00, 0x00, 0,    0,    0};
        void *made = GetClipboardData(CF_DIB);
        const unsigned char *packed = made != 0 ? GlobalLock(made) : 0;
        const BITMAPINFOHEADER *header = (const BITMAPINFOHEADER *) packed;

        if (packed != 0 && header->biSize == sizeof(BITMAPINFOHEADER) && header->biWidth == 3 &&
            header->biHeight == 1 && header->biPlanes == 1 && header->biBitCount == 24 &&
            same(packed + sizeof(BITMAPINFOHEADER), row, sizeof(row))) {
            checks |= APP_CLIPS_FROM_BITMAP;
        }
        if (packed != 0) {
            (void) GlobalUnlock(made);
        }
    }
    if (EmptyClipboard() && CountClipboardFormats() == 0 && GetClipboardData(CF_DIB) == 0) {
        checks |= APP_CLIPS_EMPTIED;
    }
    if (named(private_format)) {
        checks |= APP_CLIPS_NAMES;
    }
    if (holds_many()) {
        checks |= APP_CLIPS_MANY;
    }
    if (holds_big()) {
        checks |= APP_CLIPS_BIG;
    }
    if (holds_long_text()) {
        checks |= APP_CLIPS_LONG_TEXT;
    }
    (void) EmptyClipboard();
    (void) CloseClipboard();

    ExitProcess(APP_CHECKS_STATUS(checks));
}

#endif
