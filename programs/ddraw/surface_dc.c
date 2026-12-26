/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DC a surface hands out: a memory DC with a DIB section of the
 * surface's size and format beside it. The rows that differ are copied into
 * the section when the DC is taken and back when it is given back, so the
 * surface's memory never moves (Q124DC) and any surface has one, a buffer
 * shared with the display server too. The section stays with the surface, as
 * programs take a DC for each line of text; GDI reads in only what was
 * written there since its last call. The same way in reverse gives a primary
 * what the screen shows.
 */

#include "directdraw.h"

#define BI_BITFIELDS 3UL

__declspec(dllimport) HGDIOBJ WINAPI CreateDIBSection(HDC hdc, const BITMAPINFO *pbmi, UINT usage,
                                                      void **ppvBits, HANDLE hSection,
                                                      DWORD offset);
__declspec(dllimport) UINT WINAPI SetDIBColorTable(HDC hdc, UINT iStart, UINT cEntries,
                                                   const RGBQUAD *prgbq);

struct SurfaceDc
{
    HDC dc;
    HGDIOBJ section;
    HGDIOBJ before;
    BYTE *bits;
    DWORD stride;
    /* Bytes that name colours, whose table the section has; what it was last given. */
    BOOL indexed;
    BOOL coloured;
    DWORD colours[DDRAW_PALETTE_COLOURS];
    int saved;
};

typedef struct SectionInfo
{
    BITMAPINFOHEADER header;
    /* Three masks, or the colour table. */
    DWORD words[DDRAW_PALETTE_COLOURS];
} SectionInfo;

void directdraw_dc_free(SurfaceDc *made)
{
    if (made->section != NULL) {
        SelectObject(made->dc, made->before);
        DeleteObject(made->section);
    }
    if (made->dc != NULL) {
        DeleteDC(made->dc);
    }
    HeapFree(directdraw_heap, 0, made);
}

SurfaceDc *directdraw_dc_make(ddraw_format_t format, const DdrawLayout *layout)
{
    static SectionInfo info;
    DDPIXELFORMAT pixels;
    SurfaceDc *made;
    void *bits = NULL;

    made = (SurfaceDc *) HeapAlloc(directdraw_heap, HEAP_ZERO_MEMORY, sizeof(*made));
    if (made == NULL) {
        return NULL;
    }
    directdraw_pixel_format(format, &pixels);
    EnterCriticalSection(&directdraw_lock);
    directdraw_zero(&info, sizeof(info));
    info.header.biSize = sizeof(info.header);
    info.header.biWidth = (LONG) layout->width;
    info.header.biHeight = -(LONG) layout->height;
    info.header.biPlanes = 1;
    info.header.biBitCount = (WORD) pixels.dwRGBBitCount;
    info.header.biCompression = BI_RGB;
    if (pixels.dwRGBBitCount == 16) {
        info.header.biCompression = BI_BITFIELDS;
        info.words[0] = pixels.dwRBitMask;
        info.words[1] = pixels.dwGBitMask;
        info.words[2] = pixels.dwBBitMask;
    }
    made->dc = CreateCompatibleDC(NULL);
    if (made->dc != NULL) {
        made->section =
            CreateDIBSection(made->dc, (const BITMAPINFO *) &info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    LeaveCriticalSection(&directdraw_lock);
    if (made->section == NULL || bits == NULL) {
        if (made->section != NULL) {
            DeleteObject(made->section);
            made->section = NULL;
        }
        directdraw_dc_free(made);
        return NULL;
    }
    made->before = SelectObject(made->dc, made->section);
    made->bits = (BYTE *) bits;
    made->stride = (layout->width * layout->bytes_per_pixel + 3U) & ~3U;
    made->indexed = format == DdrawFormatPalette8;
    return made;
}

/* The section's table, set only where it is new: GDI reads the whole section again after it. */
static void give_colours(SurfaceDc *made, const DWORD *colours)
{
    static RGBQUAD table[DDRAW_PALETTE_COLOURS];
    BOOL same = made->coloured;

    for (DWORD index = 0; index < DDRAW_PALETTE_COLOURS; index++) {
        same = same && made->colours[index] == colours[index];
        made->colours[index] = colours[index];
    }
    if (same) {
        return;
    }
    EnterCriticalSection(&directdraw_lock);
    for (DWORD index = 0; index < DDRAW_PALETTE_COLOURS; index++) {
        table[index].rgbRed = (BYTE) (colours[index] >> 16);
        table[index].rgbGreen = (BYTE) (colours[index] >> 8);
        table[index].rgbBlue = (BYTE) colours[index];
        table[index].rgbReserved = 0;
    }
    SetDIBColorTable(made->dc, 0, DDRAW_PALETTE_COLOURS, table);
    LeaveCriticalSection(&directdraw_lock);
    made->coloured = TRUE;
}

HDC directdraw_dc_open(SurfaceDc *made, const BYTE *pixels, const DdrawLayout *layout,
                       const DWORD *colours)
{
    if (made->indexed) {
        give_colours(made, colours);
    }
    ddraw_rows_changed(made->bits, made->stride, pixels, layout->pitch,
                       layout->width * layout->bytes_per_pixel, layout->height);
    /* Each DC handed out is as a new one: what a program set in the last one is gone. */
    made->saved = SaveDC(made->dc);
    return made->dc;
}

void directdraw_dc_close(SurfaceDc *made, BYTE *pixels, const DdrawLayout *layout)
{
    RestoreDC(made->dc, made->saved);
    if (pixels == NULL) {
        return;
    }
    if (made->indexed) {
        ddraw_rows_drawn(pixels, layout->pitch, made->bits, made->stride, layout->width,
                         layout->height, (const uint32_t *) made->colours);
    } else {
        ddraw_rows_changed(pixels, layout->pitch, made->bits, made->stride,
                           layout->width * layout->bytes_per_pixel, layout->height);
    }
}

void directdraw_dc_from_screen(BYTE *pixels, ddraw_format_t format, const DdrawLayout *layout)
{
    SurfaceDc *made = directdraw_dc_make(format, layout);
    HDC screen = GetDC(NULL);

    if (made != NULL && screen != NULL) {
        made->saved = SaveDC(made->dc);
        BitBlt(made->dc, 0, 0, (int) layout->width, (int) layout->height, screen, 0, 0, SRCCOPY);
        directdraw_dc_close(made, pixels, layout);
    }
    if (screen != NULL) {
        ReleaseDC(NULL, screen);
    }
    if (made != NULL) {
        directdraw_dc_free(made);
    }
}
