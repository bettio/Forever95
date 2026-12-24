/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The picture out of the memory shared with the host. The host's program
 * writes there whenever it likes and tells nobody, so each look compares
 * every row with a copy, and draws from the copy only the rows that differ:
 * what is on the screen is always what the copy says, and a window that lost
 * some of it is painted from the copy too, whatever the memory holds by then.
 */
#include "dosview.h"

/* Rows left as they are between two that changed, fewer of which are drawn with them. */
#define ROWS_JOINED 8U
/* What the host may ask for: past it, its block is not to be believed. */
#define MOST_ACROSS 2048U
#define MOST_DOWN 2048U
#define MOST_TIMES 16U

#define SRCCOPY_ROP 0x00CC0020UL
#define COLORONCOLOR 3

__declspec(dllimport) int WINAPI StretchDIBits(HDC hdc, int xDest, int yDest, int DestWidth,
                                               int DestHeight, int xSrc, int ySrc, int SrcWidth,
                                               int SrcHeight, const void *lpBits,
                                               const BITMAPINFO *lpbmi, UINT iUsage, DWORD rop);

static const DosViewBlock *view;
static const BYTE *memory;

/* The host's count as this looked at it last; none yet. */
static DWORD looked;
static BOOL looked_ever;

/* The picture as the host had it then. */
static BOOL there;
static picture_kind_t kind;
static DWORD width;
static DWORD height;
static DWORD across;
static DWORD down;
static DWORD start;
static DWORD pitch;
static DWORD wrap;

/* A DIB's header and its colours, which draws any number of the copy's rows. */
static struct
{
    BITMAPINFOHEADER header;
    DWORD colours[DOS_VIEW_COLOURS];
} dib;

/* The copy: its rows, each a whole number of double words long. */
static BYTE *rows;
static DWORD stride;
/* The copy holds nothing yet, or its colours are new: all of it is to be drawn. */
static BOOL whole;

void picture_start(const DosViewBlock *block)
{
    view = block;
    memory = (const BYTE *) block + DOS_VIEW_MEMORY;
}

/* Memory for a copy of the new size; FALSE where there is none. */
static BOOL make_room(void)
{
    if (rows != 0) {
        VirtualFree(rows, 0, MEM_RELEASE);
    }
    stride = (width + 3U) & ~3UL;
    rows = VirtualAlloc(0, stride * height, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    return rows != 0;
}

/* Whether what the host says can be a picture in the memory there is. */
static BOOL believed(void)
{
    return width != 0 && width <= MOST_ACROSS && height != 0 && height <= MOST_DOWN &&
           across != 0 && across <= MOST_TIMES && down != 0 && down <= MOST_TIMES &&
           wrap != 0 && (wrap & (wrap - 1U)) == 0 && width <= wrap && wrap <= view->memory;
}

/*
 * The host steps its count after all it changed, so a look that reads the
 * count first sees that change, and one in the middle of the next sees the
 * count step again.
 */
picture_t picture_look(void)
{
    DWORD changes = view->changes;
    DWORD old_width = there ? width * across : 0;
    DWORD old_height = there ? height * down : 0;
    DWORD old_columns = there ? width : 0;
    DWORD old_rows = there ? height : 0;
    picture_kind_t old_kind = kind;

    if (looked_ever && changes == looked) {
        return there ? PictureThere : PictureNone;
    }
    DOS_VIEW_FENCE();
    looked = changes;
    looked_ever = TRUE;
    there = view->shown;
    width = view->width;
    height = view->height;
    across = view->across;
    down = view->down;
    start = view->start;
    pitch = view->pitch;
    wrap = view->wrap;
    kind = view->whole_only ? PictureWholeOnly : PictureDrawn;
    if (view->finished) {
        kind = PictureFinished;
    }
    if (!there || !believed()) {
        there = FALSE;
        return PictureNone;
    }
    dib.header.biSize = sizeof(dib.header);
    dib.header.biWidth = (LONG) width;
    dib.header.biPlanes = 1;
    dib.header.biBitCount = 8;
    dib.header.biCompression = BI_RGB;
    for (int pixel = 0; pixel < DOS_VIEW_COLOURS; pixel++) {
        if (dib.colours[pixel] != view->colours[pixel]) {
            dib.colours[pixel] = view->colours[pixel];
            whole = TRUE;
        }
    }
    if (width != old_columns || height != old_rows) {
        whole = TRUE;
        if (!make_room()) {
            there = FALSE;
            return PictureNone;
        }
    }

    return width * across != old_width || height * down != old_height || kind != old_kind
               ? PictureResized
               : PictureThere;
}

picture_kind_t picture_kind(void)
{
    return kind;
}

void picture_extent(int *width_out, int *height_out)
{
    *width_out = (int) (width * across);
    *height_out = (int) (height * down);
}

static int pixel_at(int at, DWORD pixels, DWORD times)
{
    int most = (int) (pixels * times) - 1;

    at = at < most ? at : most;

    return (at > 0 ? at : 0) / (int) times;
}

void picture_pixel(int x, int y, int *x_out, int *y_out)
{
    *x_out = pixel_at(x, width, across);
    *y_out = pixel_at(y, height, down);
}

/* @p count bytes at @p from into the copy at @p to; whether any differed. */
static BOOL take(BYTE *to, const BYTE *from, DWORD count)
{
    DWORD at = 0;
    BOOL differed = FALSE;

    for (; at + sizeof(DWORD) <= count; at += sizeof(DWORD)) {
        DWORD now = *(const volatile DWORD *) (from + at);

        if (*(DWORD *) (to + at) != now) {
            *(DWORD *) (to + at) = now;
            differed = TRUE;
        }
    }
    for (; at < count; at++) {
        BYTE now = ((const volatile BYTE *) from)[at];

        if (to[at] != now) {
            to[at] = now;
            differed = TRUE;
        }
    }

    return differed;
}

/* A row out of the memory, which starts over where it ends, into the copy; whether it changed. */
static BOOL take_row(DWORD row)
{
    DWORD at = (start + row * pitch) & (wrap - 1U);
    DWORD first = wrap - at < width ? wrap - at : width;
    BYTE *to = rows + row * stride;
    BOOL differed = take(to, memory + at, first);

    if (first < width && take(to + first, memory, width - first)) {
        differed = TRUE;
    }

    return differed;
}

static void draw_rows(HDC dc, int left, int top, DWORD row, DWORD count)
{
    /* The rows go down the screen as they go up in memory, which a negative height says. */
    dib.header.biHeight = -(LONG) count;
    StretchDIBits(dc, left, top + (int) (row * down), (int) (width * across), (int) (count * down),
                  0, 0, (int) width, (int) count, rows + row * stride, (const BITMAPINFO *) &dib,
                  DIB_RGB_COLORS, SRCCOPY_ROP);
}

void picture_lost(void)
{
    whole = TRUE;
}

void picture_paint(HDC dc, int left, int top)
{
    if (there && !whole) {
        SetStretchBltMode(dc, COLORONCOLOR);
        draw_rows(dc, left, top, 0, height);
    }
}

void picture_draw(HDC dc, int left, int top)
{
    BOOL all = whole;
    DWORD from = 0;
    /* One past the last row that changed since; none did. */
    DWORD to = 0;

    if (!there) {
        return;
    }
    whole = FALSE;
    SetStretchBltMode(dc, COLORONCOLOR);
    for (DWORD row = 0; row < height; row++) {
        if (!take_row(row) && !all) {
            continue;
        }
        if (to != 0 && row >= to + ROWS_JOINED) {
            draw_rows(dc, left, top, from, to - from);
            to = 0;
        }
        if (to == 0) {
            from = row;
        }
        to = row + 1U;
    }
    if (to != 0) {
        draw_rows(dc, left, top, from, to - from);
    }
}
