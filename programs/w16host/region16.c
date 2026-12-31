/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's regions of other shapes than a box, what they hold, and drawing with
 * them, in W16HOST's own Win32 calls. Two things are 16-bit GDI's alone
 * (run.w16_regions). It closes no polygon of several: with one open there is
 * no region, and PolyPolygon draws the outlines and fills nothing. And
 * GetClipRgn answers the DC's own region, where GDI32's copies it.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define POINT16_BYTES 4U
/* A segment's worth of POINT16s. */
#define POINTS_MOST 0x4000U

/* What a call names as many polygons: the points of all in a row, and how many each has. */
typedef struct Polygons
{
    int *counts;
    POINT *points;
    int count;
    bool closed;
} Polygons;

/* The region GetClipRgn answered for a DC. */
typedef struct ClipOf
{
    HDC dc;
    HGDIOBJ region;
    struct ClipOf *next;
} ClipOf;

static int16_t word_at(const uint8_t *at)
{
    return (int16_t) ((uint32_t) at[0] | (uint32_t) at[1] << 8);
}

static int int_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (int16_t) w16_arg16(host, regs, at);
}

static HGDIOBJ object_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, at);
}

static cpu_next_t answer(GuestRegs *regs, uint32_t value)
{
    w16_set_ax(regs, (uint16_t) value);

    return CpuGoOn;
}

static const uint8_t *words_at(W16Host *host, uint32_t far, uint32_t bytes)
{
    return cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, false);
}

static void widen(const uint8_t *words, POINT *points, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        points[i].x = word_at(words + POINT16_BYTES * i);
        points[i].y = word_at(words + POINT16_BYTES * i + 2U);
    }
}

static void polygons_free(Polygons *polygons)
{
    if (polygons->points != NULL) {
        (void) HeapFree(GetProcessHeap(), 0, polygons->points);
    }
    polygons->points = NULL;
}

/* What @p out gets is the caller's to free. False for none, for one of a single point, and for
 * bad pointers. */
static bool polygons_at(W16Host *host, uint32_t points_far, uint32_t counts_far, int count,
                        Polygons *out)
{
    const uint8_t *counts = count > 0 ? words_at(host, counts_far, (uint32_t) count * 2U) : NULL;
    uint32_t total = 0;

    out->points = NULL;
    if (counts == NULL) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        int one = word_at(counts + 2 * i);

        if (one < 2 || total + (uint32_t) one > POINTS_MOST) {
            return false;
        }
        total += (uint32_t) one;
    }

    const uint8_t *words = words_at(host, points_far, total * POINT16_BYTES);
    uint32_t bytes = total * (uint32_t) sizeof(POINT) + (uint32_t) count * (uint32_t) sizeof(int);

    out->points = words != NULL ? HeapAlloc(GetProcessHeap(), 0, bytes) : NULL;
    if (out->points == NULL) {
        return false;
    }
    widen(words, out->points, total);
    out->counts = (int *) (out->points + total);
    out->count = count;
    out->closed = true;

    const POINT *first = out->points;

    for (int i = 0; i < count; i++) {
        out->counts[i] = word_at(counts + 2 * i);

        const POINT *last = first + out->counts[i] - 1;

        out->closed = out->closed && first->x == last->x && first->y == last->y;
        first = last + 1;
    }

    return true;
}

/* CreatePolygonRgn(lpPoints, nCount, fnPolyFillMode). */
cpu_next_t g16_CreatePolygonRgn(W16Host *host, GuestRegs *regs)
{
    int count = int_at(host, regs, 2);
    const uint8_t *words =
        count > 0 ? words_at(host, w16_arg32(host, regs, 4), (uint32_t) count * POINT16_BYTES)
                  : NULL;
    POINT *points =
        words != NULL ? HeapAlloc(GetProcessHeap(), 0, (uint32_t) count * (uint32_t) sizeof(POINT))
                      : NULL;
    HGDIOBJ made = NULL;

    if (points != NULL) {
        widen(words, points, (uint32_t) count);
        made = CreatePolygonRgn(points, count, int_at(host, regs, 0));
        (void) HeapFree(GetProcessHeap(), 0, points);
    }

    return answer(regs, (uint32_t) (uintptr_t) made);
}

/* CreatePolyPolygonRgn(lpPoints, lpPolyCounts, nCount, fnPolyFillMode). */
cpu_next_t g16_CreatePolyPolygonRgn(W16Host *host, GuestRegs *regs)
{
    Polygons polygons;
    HGDIOBJ made = NULL;

    if (polygons_at(host, w16_arg32(host, regs, 8), w16_arg32(host, regs, 4), int_at(host, regs, 2),
                    &polygons) &&
        polygons.closed) {
        made = CreatePolyPolygonRgn(polygons.points, polygons.counts, polygons.count,
                                    int_at(host, regs, 0));
    }
    polygons_free(&polygons);

    return answer(regs, (uint32_t) (uintptr_t) made);
}

/* PolyPolygon(hdc, lpPoints, lpPolyCounts, nCount). */
cpu_next_t g16_PolyPolygon(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 10);
    Polygons polygons;
    BOOL drawn = FALSE;

    if (polygons_at(host, w16_arg32(host, regs, 6), w16_arg32(host, regs, 2), int_at(host, regs, 0),
                    &polygons)) {
        if (polygons.closed) {
            drawn = PolyPolygon(dc, polygons.points, polygons.counts, polygons.count);
        } else {
            const POINT *first = polygons.points;

            drawn = TRUE;
            for (int i = 0; i < polygons.count; i++) {
                drawn = Polyline(dc, first, polygons.counts[i]) && drawn;
                first += polygons.counts[i];
            }
        }
    }
    polygons_free(&polygons);

    return answer(regs, drawn ? 1U : 0U);
}

/* CreateRoundRectRgn(nLeftRect, nTopRect, nRightRect, nBottomRect, nWidthEllipse, nHeightEllipse).
 */
cpu_next_t g16_CreateRoundRectRgn(W16Host *host, GuestRegs *regs)
{
    return answer(regs, (uint32_t) (uintptr_t) CreateRoundRectRgn(
                            int_at(host, regs, 10), int_at(host, regs, 8), int_at(host, regs, 6),
                            int_at(host, regs, 4), int_at(host, regs, 2), int_at(host, regs, 0)));
}

/* CreateEllipticRgn(nLeftRect, nTopRect, nRightRect, nBottomRect). */
cpu_next_t g16_CreateEllipticRgn(W16Host *host, GuestRegs *regs)
{
    return answer(regs, (uint32_t) (uintptr_t) CreateEllipticRgn(
                            int_at(host, regs, 6), int_at(host, regs, 4), int_at(host, regs, 2),
                            int_at(host, regs, 0)));
}

/* GetRgnBox(hrgn, lprc): the region's kind, and the box where there is a region. */
cpu_next_t g16_GetRgnBox(W16Host *host, GuestRegs *regs)
{
    RECT box;
    int kind = GetRgnBox(object_at(host, regs, 4), &box);

    if (kind != 0) {
        w16_write_rect(host, w16_arg32(host, regs, 0), &box);
    }

    return answer(regs, (uint32_t) kind);
}

/* PtInRegion(hrgn, nXPos, nYPos). */
cpu_next_t g16_PtInRegion(W16Host *host, GuestRegs *regs)
{
    return answer(regs,
                  PtInRegion(object_at(host, regs, 4), int_at(host, regs, 2), int_at(host, regs, 0))
                      ? 1U
                      : 0U);
}

/* EqualRgn(hrgnSrc1, hrgnSrc2). */
cpu_next_t g16_EqualRgn(W16Host *host, GuestRegs *regs)
{
    return answer(regs,
                  EqualRgn(object_at(host, regs, 2), object_at(host, regs, 0)) == TRUE ? 1U : 0U);
}

/* InvertRgn(hdc, hrgn). */
cpu_next_t g16_InvertRgn(W16Host *host, GuestRegs *regs)
{
    return answer(regs, InvertRgn(w16_hdc_arg(host, regs, 2), object_at(host, regs, 0)) ? 1U : 0U);
}

/* PaintRgn(hdc, hrgn): filled with the DC's own brush. */
cpu_next_t g16_PaintRgn(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 2);

    return answer(regs,
                  FillRgn(dc, object_at(host, regs, 0), GetCurrentObject(dc, OBJ_BRUSH)) ? 1U : 0U);
}

/* OffsetClipRgn(hdc, nXOffset, nYOffset): the clipping region's kind. */
cpu_next_t g16_OffsetClipRgn(W16Host *host, GuestRegs *regs)
{
    return answer(regs, (uint32_t) OffsetClipRgn(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2),
                                                 int_at(host, regs, 0)));
}

/*
 * GetClipRgn(hdc): the region the DC is clipped to, 0 for none. The region is
 * a copy that is as the DC's was when a program last asked; one that keeps the
 * handle and clips the DC otherwise sees no change in it (PROVISIONAL).
 */
cpu_next_t g16_GetClipRgn(W16Host *host, GuestRegs *regs)
{
    static ClipOf *all;
    HDC dc = w16_hdc_arg(host, regs, 0);
    ClipOf *clip = all;

    while (clip != NULL && clip->dc != dc) {
        clip = clip->next;
    }
    if (clip == NULL) {
        clip = HeapAlloc(GetProcessHeap(), 0, sizeof(*clip));
        if (clip == NULL) {
            return answer(regs, 0);
        }
        clip->dc = dc;
        clip->region = CreateRectRgn(0, 0, 0, 0);
        clip->next = all;
        all = clip;
    }

    return answer(regs,
                  GetClipRgn(dc, clip->region) == 1 ? (uint32_t) (uintptr_t) clip->region : 0U);
}
