/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The GDI32 calls RICHED32 imports that no program asked before: InvertRgn, a
 * metafile's bits out and in again, TrueType's two measures on a raster face,
 * TranslateCharsetInfo, and UpdateColors. Then the opaque rectangles, an
 * extent of -1 wide or high, that programs of MFC 3.0 ask for. It reports what
 * it found in its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned long ciCharset;
    unsigned long ciACP;
    unsigned long fsUsb[4];
    unsigned long fsCsb[2];
} CHARSETINFO;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                   int nBottomRect);
__declspec(dllimport) int __stdcall CombineRgn(void *hrgnDest, void *hrgnSrc1, void *hrgnSrc2,
                                               int fnCombineMode);
__declspec(dllimport) int __stdcall InvertRgn(void *hdc, void *hrgn);
__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) void *__stdcall CloseMetaFile(void *hdc);
__declspec(dllimport) unsigned int __stdcall GetMetaFileBitsEx(void *hmf, unsigned int nSize,
                                                               void *lpvData);
__declspec(dllimport) void *__stdcall SetMetaFileBitsEx(unsigned int nSize, const void *lpData);
__declspec(dllimport) int __stdcall PlayMetaFile(void *hdc, void *hmf);
__declspec(dllimport) int __stdcall DeleteMetaFile(void *hmf);
__declspec(dllimport) int __stdcall GetCharABCWidthsA(void *hdc, unsigned int uFirstChar,
                                                      unsigned int uLastChar, void *lpabc);
__declspec(dllimport) unsigned int __stdcall GetOutlineTextMetricsA(void *hdc, unsigned int cbData,
                                                                    void *lpOTM);
__declspec(dllimport) int __stdcall TranslateCharsetInfo(unsigned long *lpSrc, CHARSETINFO *lpCs,
                                                         unsigned long dwFlags);
__declspec(dllimport) int __stdcall UpdateColors(void *hdc);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) int __stdcall ExtTextOutA(void *hdc, int X, int Y, unsigned int fuOptions,
                                                const RECT *lprc, const char *lpString,
                                                unsigned int cbCount, const int *lpDx);

#define RGN_OR 2
#define ETO_OPAQUE 2
#define BLACKNESS 0x00000042UL
#define WHITENESS 0x00FF0062UL
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
#define TCI_SRCCHARSET 1
#define TCI_SRCCODEPAGE 2
#define TCI_SRCFONTSIG 3
#define TCI_SRCLOCALE 0x1000
#define RUSSIAN_CHARSET 204
/* A metafile of one PatBlt: its header, the record's nine words, then the end's three. */
#define ONE_PATBLT_SIZE 42

static unsigned char bits[64];
static unsigned char again[64];
static unsigned long abc[6];
static CHARSETINFO info;

/* Two rectangles of a region inverted, and back again; a handle that is no region does nothing. */
static int invert_right(void *dc)
{
    void *region = CreateRectRgn(2, 2, 6, 6);
    void *other = CreateRectRgn(8, 2, 10, 4);
    int right;

    PatBlt(dc, 0, 0, 16, 8, WHITENESS);
    CombineRgn(region, region, other, RGN_OR);
    right = InvertRgn(dc, region) && GetPixel(dc, 3, 3) == BLACK && GetPixel(dc, 9, 3) == BLACK &&
            GetPixel(dc, 7, 3) == WHITE && GetPixel(dc, 9, 5) == WHITE &&
            GetPixel(dc, 6, 6) == WHITE;
    right = right && InvertRgn(dc, region) && GetPixel(dc, 3, 3) == WHITE &&
            GetPixel(dc, 9, 3) == WHITE && !InvertRgn(dc, (void *) 0x1234);
    DeleteObject(other);
    DeleteObject(region);

    return right;
}

static int same_bytes(const unsigned char *a, const unsigned char *b, int count)
{
    int index;

    for (index = 0; index < count; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }

    return 1;
}

/* A metafile's bytes out, a metafile made of them, its bytes the same and its picture drawn. */
static int bits_right(void *dc)
{
    void *recorder = CreateMetaFileA(0);
    void *picture;
    void *copy;
    int right;

    PatBlt(recorder, 1, 1, 4, 4, BLACKNESS);
    picture = CloseMetaFile(recorder);
    right = picture != 0 && GetMetaFileBitsEx(picture, 0, 0) == ONE_PATBLT_SIZE &&
            GetMetaFileBitsEx(picture, ONE_PATBLT_SIZE - 1, bits) == 0 &&
            GetMetaFileBitsEx(picture, sizeof(bits), bits) == ONE_PATBLT_SIZE && bits[0] == 1 &&
            bits[2] == 9 && bits[6] == ONE_PATBLT_SIZE / 2;
    copy = SetMetaFileBitsEx(ONE_PATBLT_SIZE, bits);
    right = right && copy != 0 && GetMetaFileBitsEx(copy, sizeof(again), again) == ONE_PATBLT_SIZE &&
            same_bytes(bits, again, ONE_PATBLT_SIZE);
    PatBlt(dc, 0, 0, 16, 8, WHITENESS);
    right = right && PlayMetaFile(dc, copy) && GetPixel(dc, 2, 2) == BLACK &&
            GetPixel(dc, 6, 6) == WHITE;
    right = right && SetMetaFileBitsEx(4, bits) == 0 &&
            SetMetaFileBitsEx(ONE_PATBLT_SIZE - 2, bits) == 0;
    bits[2] = 8;
    right = right && SetMetaFileBitsEx(ONE_PATBLT_SIZE, bits) == 0;
    DeleteMetaFile(copy);
    DeleteMetaFile(picture);

    return right;
}

static int measures_right(void *dc)
{
    return !GetCharABCWidthsA(dc, 'a', 'b', abc) && GetOutlineTextMetricsA(dc, 0, 0) == 0;
}

static void fill_info(void)
{
    unsigned char *at = (unsigned char *) &info;
    unsigned int index;

    for (index = 0; index < sizeof(info); index++) {
        at[index] = 0xAA;
    }
}

static int zeroed_rest(void)
{
    return info.fsUsb[0] == 0 && info.fsUsb[1] == 0 && info.fsUsb[2] == 0 && info.fsUsb[3] == 0 &&
           info.fsCsb[1] == 0;
}

/* Each way in through Windows 95's table, the rest of the signature zeroed even when refused. */
static int charsets_right(void)
{
    unsigned long signature[2] = {0x00000004UL, 0};
    int right;

    fill_info();
    right = TranslateCharsetInfo((unsigned long *) 0, &info, TCI_SRCCHARSET) &&
            info.ciCharset == 0 && info.ciACP == 1252 && info.fsCsb[0] == 1 && zeroed_rest();
    fill_info();
    right = right && TranslateCharsetInfo((unsigned long *) 1251, &info, TCI_SRCCODEPAGE) &&
            info.ciCharset == RUSSIAN_CHARSET && info.ciACP == 1251 &&
            info.fsCsb[0] == 0x00000004UL && zeroed_rest();
    fill_info();
    right = right && TranslateCharsetInfo(signature, &info, TCI_SRCFONTSIG) &&
            info.ciCharset == RUSSIAN_CHARSET && info.ciACP == 1251 && zeroed_rest();
    signature[1] = 1;
    fill_info();
    right = right && !TranslateCharsetInfo(signature, &info, TCI_SRCFONTSIG) &&
            info.ciCharset == 0xAAAAAAAAUL && zeroed_rest();
    fill_info();
    right = right && !TranslateCharsetInfo((unsigned long *) 0x409, &info, TCI_SRCLOCALE) &&
            zeroed_rest();
    fill_info();
    right = right && !TranslateCharsetInfo((unsigned long *) 99, &info, TCI_SRCCHARSET) &&
            info.ciACP == 0xAAAAAAAAUL;

    return right && !TranslateCharsetInfo((unsigned long *) 0, (CHARSETINFO *) 16, TCI_SRCCHARSET);
}

/*
 * A 3D frame of 8 by 6 at (2, 1) as a program of MFC 3.0 asks for it, its
 * right edge -1 wide at 10 and its bottom one -1 high at 7: SetBkColor and
 * ExtTextOutA(ETO_OPAQUE) over a rectangle whose right is left of its left, or
 * whose bottom is above its top. Windows 95 filled the column and the row they
 * name (run 12's WordPad toolbar buttons and status panes).
 */
static int ordered_right(void *dc)
{
    static const RECT right_edge = {10, 1, 9, 7};
    static const RECT bottom_edge = {2, 7, 10, 6};

    PatBlt(dc, 0, 0, 16, 8, WHITENESS);
    SetBkColor(dc, BLACK);

    return ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &right_edge, "", 0, 0) &&
           ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &bottom_edge, "", 0, 0) &&
           GetPixel(dc, 9, 1) == BLACK && GetPixel(dc, 9, 6) == BLACK &&
           GetPixel(dc, 2, 6) == BLACK && GetPixel(dc, 10, 3) == WHITE &&
           GetPixel(dc, 8, 3) == WHITE && GetPixel(dc, 9, 0) == WHITE &&
           GetPixel(dc, 5, 7) == WHITE && GetPixel(dc, 5, 5) == WHITE &&
           GetPixel(dc, 1, 6) == WHITE;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 16, 8);
    void *old = SelectObject(dc, bitmap);

    if (invert_right(dc)) {
        checks |= APP_GUI_WORDPAD_GDI_INVERT;
    }
    if (bits_right(dc)) {
        checks |= APP_GUI_WORDPAD_GDI_BITS;
    }
    if (measures_right(screen)) {
        checks |= APP_GUI_WORDPAD_GDI_MEASURES;
    }
    if (charsets_right()) {
        checks |= APP_GUI_WORDPAD_GDI_CHARSETS;
    }
    if (UpdateColors(screen) && !UpdateColors((void *) 0x1234)) {
        checks |= APP_GUI_WORDPAD_GDI_UPDATE;
    }
    if (ordered_right(dc)) {
        checks |= APP_GUI_WORDPAD_GDI_ORDERED;
    }

    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(0, screen);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
