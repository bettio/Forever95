/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's drawing and text (ADR-283), in W16HOST's own Win32 calls. Win16's
 * points come back packed in a DWORD, x in the low word: MoveTo's old
 * position, GetCurrentPosition, GetTextExtent's size. TEXTMETRIC is 31
 * bytes, packed to bytes as Win16's structures are; ExtTextOut's widths
 * are words, widened for the characters GDI32 draws.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define SIZE16_BYTES 4U
#define LETTERS 256U
/* SetTextCharacterExtra's answer for no DC. */
#define NO_EXTRA ((int) 0x80000000U)

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static int16_t word_at(const uint8_t *at)
{
    return (int16_t) ((uint32_t) at[0] | (uint32_t) at[1] << 8);
}

static int int_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (int16_t) w16_arg16(host, regs, at);
}

/* A point or a size as Win16 answers one: x (or cx) in AX, y (or cy) in DX. */
static uint32_t packed(LONG x, LONG y)
{
    return ((uint32_t) x & DOS_OFFSET_MASK) | (uint32_t) y << 16;
}

/* @p count bytes of 16-bit memory at @p far, in place; NULL for none or a bad pointer. */
static const char *text_at(W16Host *host, uint32_t far, int count)
{
    if (count <= 0) {
        return "";
    }

    return cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, (uint32_t) count,
                       false);
}

/* Room for what one call makes wide: it grows with the longest, and stays for the next call. */
static void *room_for(uint32_t bytes)
{
    static void *room;
    static uint32_t size;

    if (bytes > size) {
        void *larger = HeapAlloc(GetProcessHeap(), 0, bytes);

        if (larger == NULL) {
            return NULL;
        }
        if (room != NULL) {
            (void) HeapFree(GetProcessHeap(), 0, room);
        }
        room = larger;
        size = bytes;
    }

    return room;
}

/* @p count words at @p far as Win32's INTs, until the next call; NULL for none or a bad pointer. */
static const int *ints_at(W16Host *host, uint32_t far, int count)
{
    const uint8_t *words = count > 0
                               ? cpu_host_at(host->vm, (uint16_t) (far >> 16),
                                             far & DOS_OFFSET_MASK, (uint32_t) count * 2U, false)
                               : NULL;
    int *ints = words != NULL ? room_for((uint32_t) count * (uint32_t) sizeof(*ints)) : NULL;

    for (int index = 0; ints != NULL && index < count; index++) {
        ints[index] = word_at(words + index * 2);
    }

    return ints;
}

/* MoveTo(hdc, x, y): the position before, packed. */
cpu_next_t g16_MoveTo(W16Host *host, GuestRegs *regs)
{
    POINT old = {0, 0};

    w16_set_dx_ax(regs, MoveToEx(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2),
                                 int_at(host, regs, 0), &old)
                            ? packed(old.x, old.y)
                            : 0U);

    return CpuGoOn;
}

cpu_next_t g16_GetCurrentPosition(W16Host *host, GuestRegs *regs)
{
    POINT at = {0, 0};

    w16_set_dx_ax(regs,
                  GetCurrentPositionEx(w16_hdc_arg(host, regs, 0), &at) ? packed(at.x, at.y) : 0U);

    return CpuGoOn;
}

/* GetDCOrg(hdc): the DC's origin on the screen, x in the low word. */
cpu_next_t g16_GetDCOrg(W16Host *host, GuestRegs *regs)
{
    POINT at = {0, 0};

    w16_set_dx_ax(regs, GetDCOrgEx(w16_hdc_arg(host, regs, 0), &at) ? packed(at.x, at.y) : 0U);

    return CpuGoOn;
}

/* SetBrushOrg(hdc, nXOrg, nYOrg): the brush origin before it, x in the low word. */
cpu_next_t g16_SetBrushOrg(W16Host *host, GuestRegs *regs)
{
    POINT old = {0, 0};

    w16_set_dx_ax(regs, SetBrushOrgEx(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2),
                                      int_at(host, regs, 0), &old)
                            ? packed(old.x, old.y)
                            : 0U);

    return CpuGoOn;
}

/* GetBrushOrg(hdc), x in the low word, and GetBrushOrgEx(hdc, lpPoint). */
cpu_next_t g16_GetBrushOrg(W16Host *host, GuestRegs *regs)
{
    POINT origin = {0, 0};

    (void) GetBrushOrgEx(w16_hdc_arg(host, regs, 0), &origin);
    w16_set_dx_ax(regs, packed(origin.x, origin.y));

    return CpuGoOn;
}

cpu_next_t g16_GetBrushOrgEx(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    POINT origin;
    bool got = GetBrushOrgEx(w16_hdc_arg(host, regs, 4), &origin);
    uint32_t point = got ? packed(origin.x, origin.y) : 0;

    w16_set_ax(regs, got && cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                      &point, sizeof(point))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* SetTextJustification(hdc, nBreakExtra, nBreakCount). */
cpu_next_t g16_SetTextJustification(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, SetTextJustification(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2),
                                          int_at(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* What a 16-bit program is told of a character extra: how much, not which way (run.w16_spacing). */
static uint16_t told_extra(int extra)
{
    return extra == NO_EXTRA ? 0U : (uint16_t) (extra < 0 ? -extra : extra);
}

/* SetTextCharacterExtra(hdc, nCharExtra): the one before. */
cpu_next_t g16_SetTextCharacterExtra(W16Host *host, GuestRegs *regs)
{
    int before = SetTextCharacterExtra(w16_hdc_arg(host, regs, 2), int_at(host, regs, 0));

    w16_set_ax(regs, told_extra(before));

    return CpuGoOn;
}

/* GetTextCharacterExtra(hdc): GDI32's setter tells it, and gives it back. */
cpu_next_t g16_GetTextCharacterExtra(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 0);
    int extra = SetTextCharacterExtra(dc, 0);

    (void) SetTextCharacterExtra(dc, extra);
    w16_set_ax(regs, told_extra(extra));

    return CpuGoOn;
}

/*
 * GetCharABCWidths(hdc, uFirstChar, uLastChar, lpabc) and
 * GetOutlineTextMetrics(hdc, cbData, lpotm): 0, as for every face that is no
 * outline one, and here none is. STAND-IN until GDI32 has some.
 */
cpu_next_t g16_GetCharABCWidths(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

cpu_next_t g16_GetOutlineTextMetrics(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, 0);

    return CpuGoOn;
}

static void WINAPI line_point(int x, int y, LPARAM data)
{
    const W16Callback *callback = (const W16Callback *) data;
    const uint16_t words[4] = {(uint16_t) x, (uint16_t) y, (uint16_t) (callback->data >> 16),
                               (uint16_t) callback->data};

    (void) w16_call_back(callback, words, 4);
}

/*
 * LineDDA(nXStart, nYStart, nXEnd, nYEnd, lpLineFunc, lpData): GDI32's walk,
 * the points LineTo lights, each handed to the 16-bit procedure as it comes.
 */
cpu_next_t g16_LineDDA(W16Host *host, GuestRegs *regs)
{
    W16Callback callback =
        w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0));

    if (callback.proc != 0) {
        (void) LineDDA(int_at(host, regs, 14), int_at(host, regs, 12), int_at(host, regs, 10),
                       int_at(host, regs, 8), line_point, (LPARAM) &callback);
    }

    return CpuGoOn;
}

cpu_next_t g16_LineTo(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(
        regs,
        LineTo(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2), int_at(host, regs, 0)) ? 1U : 0U);

    return CpuGoOn;
}

/* BitBlt(hdcDest, x, y, cx, cy, hdcSrc, xSrc, ySrc, dwRop). */
cpu_next_t g16_BitBlt(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               BitBlt(w16_hdc_arg(host, regs, 18), int_at(host, regs, 16), int_at(host, regs, 14),
                      int_at(host, regs, 12), int_at(host, regs, 10), w16_hdc_arg(host, regs, 8),
                      int_at(host, regs, 6), int_at(host, regs, 4), w16_arg32(host, regs, 0))
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

cpu_next_t g16_GetPixel(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(
        regs, GetPixel(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2), int_at(host, regs, 0)));

    return CpuGoOn;
}

/* SetPixel(hdc, x, y, crColor): the colour set. */
cpu_next_t g16_SetPixel(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, SetPixel(w16_hdc_arg(host, regs, 8), int_at(host, regs, 6),
                                 int_at(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* TextOut(hdc, x, y, lpString, cbString). */
cpu_next_t g16_TextOut(W16Host *host, GuestRegs *regs)
{
    int count = int_at(host, regs, 0);
    const char *text = text_at(host, w16_arg32(host, regs, 2), count);

    w16_set_ax(regs, text != NULL && TextOutA(w16_hdc_arg(host, regs, 10), int_at(host, regs, 8),
                                              int_at(host, regs, 6), text, count > 0 ? count : 0)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* ExtTextOut(hdc, x, y, fuOptions, lprc, lpString, cbString, lpDx): the rectangle a RECT16, the
 * widths words. */
cpu_next_t g16_ExtTextOut(W16Host *host, GuestRegs *regs)
{
    uint32_t rect_far = w16_arg32(host, regs, 10);
    uint32_t widths_far = w16_arg32(host, regs, 0);
    int count = (int) w16_arg16(host, regs, 4);
    const char *text = text_at(host, w16_arg32(host, regs, 6), count);
    bool spaced = widths_far != 0 && count > 0;
    const int *widths = spaced ? ints_at(host, widths_far, count) : NULL;
    RECT rect;
    bool drawn = text != NULL && (!spaced || widths != NULL) &&
                 (rect_far == 0 || w16_read_rect(host, rect_far, &rect)) &&
                 ExtTextOutA(w16_hdc_arg(host, regs, 20), int_at(host, regs, 18),
                             int_at(host, regs, 16), w16_arg16(host, regs, 14),
                             rect_far != 0 ? &rect : NULL, text, (UINT) count, widths);

    w16_set_ax(regs, drawn ? 1U : 0U);

    return CpuGoOn;
}

/* GetTextExtent(hdc, lpString, cbString): the size, packed. */
cpu_next_t g16_GetTextExtent(W16Host *host, GuestRegs *regs)
{
    int count = int_at(host, regs, 0);
    const char *text = text_at(host, w16_arg32(host, regs, 2), count);
    SIZE size = {0, 0};

    w16_set_dx_ax(regs, text != NULL && GetTextExtentPointA(w16_hdc_arg(host, regs, 6), text,
                                                            count > 0 ? count : 0, &size)
                            ? packed(size.cx, size.cy)
                            : 0U);

    return CpuGoOn;
}

/* GetTextExtentPoint(hdc, lpString, cbString, lpSize): a SIZE16. */
cpu_next_t g16_GetTextExtentPoint(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    int count = int_at(host, regs, 4);
    const char *text = text_at(host, w16_arg32(host, regs, 6), count);
    SIZE size = {0, 0};
    uint8_t size16[SIZE16_BYTES];
    BOOL done = text != NULL && GetTextExtentPointA(w16_hdc_arg(host, regs, 10), text,
                                                    count > 0 ? count : 0, &size);

    if (done) {
        put16(size16 + 0, (uint32_t) size.cx);
        put16(size16 + 2, (uint32_t) size.cy);
        done = cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size16,
                         sizeof(size16));
    }
    w16_set_ax(regs, done ? 1U : 0U);

    return CpuGoOn;
}

/* TEXTMETRIC16: words, then bytes, then the last words. */
void w16_metrics_to16(const TEXTMETRICA *metrics, uint8_t *out)
{
    put16(out + 0, (uint32_t) metrics->tmHeight);
    put16(out + 2, (uint32_t) metrics->tmAscent);
    put16(out + 4, (uint32_t) metrics->tmDescent);
    put16(out + 6, (uint32_t) metrics->tmInternalLeading);
    put16(out + 8, (uint32_t) metrics->tmExternalLeading);
    put16(out + 10, (uint32_t) metrics->tmAveCharWidth);
    put16(out + 12, (uint32_t) metrics->tmMaxCharWidth);
    put16(out + 14, (uint32_t) metrics->tmWeight);
    out[16] = metrics->tmItalic;
    out[17] = metrics->tmUnderlined;
    out[18] = metrics->tmStruckOut;
    out[19] = metrics->tmFirstChar;
    out[20] = metrics->tmLastChar;
    out[21] = metrics->tmDefaultChar;
    out[22] = metrics->tmBreakChar;
    out[23] = metrics->tmPitchAndFamily;
    out[24] = metrics->tmCharSet;
    put16(out + 25, (uint32_t) metrics->tmOverhang);
    put16(out + 27, (uint32_t) metrics->tmDigitizedAspectX);
    put16(out + 29, (uint32_t) metrics->tmDigitizedAspectY);
}

/* GetTextMetrics(hdc, lptm). */
cpu_next_t g16_GetTextMetrics(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t tm16[W16_TEXTMETRIC_BYTES];
    TEXTMETRICA tm;
    BOOL done = GetTextMetricsA(w16_hdc_arg(host, regs, 4), &tm);

    if (done) {
        w16_metrics_to16(&tm, tm16);
        done =
            cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, tm16, sizeof(tm16));
    }
    w16_set_ax(regs, done ? 1U : 0U);

    return CpuGoOn;
}

/* GetTextFace(hdc, nCount, lpFaceName): the face's length, its name cut to nCount. */
cpu_next_t g16_GetTextFace(W16Host *host, GuestRegs *regs)
{
    int size = int_at(host, regs, 4);
    uint32_t far = w16_arg32(host, regs, 0);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    w16_set_ax(regs,
               out != NULL ? (uint16_t) GetTextFaceA(w16_hdc_arg(host, regs, 6), size, out) : 0U);

    return CpuGoOn;
}

/* PatBlt(hdc, x, y, cx, cy, dwRop). */
cpu_next_t g16_PatBlt(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               PatBlt(w16_hdc_arg(host, regs, 12), int_at(host, regs, 10), int_at(host, regs, 8),
                      int_at(host, regs, 6), int_at(host, regs, 4), w16_arg32(host, regs, 0))
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

/* StretchBlt(hdcDest, x, y, cx, cy, hdcSrc, xSrc, ySrc, cxSrc, cySrc, dwRop). */
cpu_next_t g16_StretchBlt(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(
        regs, StretchBlt(w16_hdc_arg(host, regs, 22), int_at(host, regs, 20),
                         int_at(host, regs, 18), int_at(host, regs, 16), int_at(host, regs, 14),
                         w16_hdc_arg(host, regs, 12), int_at(host, regs, 10), int_at(host, regs, 8),
                         int_at(host, regs, 6), int_at(host, regs, 4), w16_arg32(host, regs, 0))
                  ? 1U
                  : 0U);

    return CpuGoOn;
}

/* Rectangle and Ellipse (hdc, nLeftRect, nTopRect, nRightRect, nBottomRect). */
static cpu_next_t shape(W16Host *host, GuestRegs *regs, bool ellipse)
{
    HDC dc = w16_hdc_arg(host, regs, 8);
    int left = int_at(host, regs, 6);
    int top = int_at(host, regs, 4);
    int right = int_at(host, regs, 2);
    int bottom = int_at(host, regs, 0);

    w16_set_ax(regs, (ellipse ? Ellipse(dc, left, top, right, bottom)
                              : Rectangle(dc, left, top, right, bottom))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

cpu_next_t g16_Rectangle(W16Host *host, GuestRegs *regs)
{
    return shape(host, regs, false);
}

cpu_next_t g16_Ellipse(W16Host *host, GuestRegs *regs)
{
    return shape(host, regs, true);
}

/* Arc and Pie(hdc, nLeft, nTop, nRight, nBottom, nXStart, nYStart, nXEnd, nYEnd). */
typedef BOOL(WINAPI *RadialShape)(HDC hdc, int left, int top, int right, int bottom, int x_start,
                                  int y_start, int x_end, int y_end);

static cpu_next_t radial(W16Host *host, GuestRegs *regs, RadialShape draw)
{
    w16_set_ax(regs,
               draw(w16_hdc_arg(host, regs, 16), int_at(host, regs, 14), int_at(host, regs, 12),
                    int_at(host, regs, 10), int_at(host, regs, 8), int_at(host, regs, 6),
                    int_at(host, regs, 4), int_at(host, regs, 2), int_at(host, regs, 0))
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

cpu_next_t g16_Arc(W16Host *host, GuestRegs *regs)
{
    return radial(host, regs, Arc);
}

cpu_next_t g16_Pie(W16Host *host, GuestRegs *regs)
{
    return radial(host, regs, Pie);
}

/* RoundRect(hdc, nLeftRect, nTopRect, nRightRect, nBottomRect, nWidth, nHeight). */
cpu_next_t g16_RoundRect(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, RoundRect(w16_hdc_arg(host, regs, 12), int_at(host, regs, 10),
                               int_at(host, regs, 8), int_at(host, regs, 6), int_at(host, regs, 4),
                               int_at(host, regs, 2), int_at(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* Polygon and Polyline (hdc, lpPoints, nCount): POINT16s widened. */
static cpu_next_t points(W16Host *host, GuestRegs *regs, bool polygon)
{
    int count = int_at(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    const uint8_t *words = count > 0
                               ? cpu_host_at(host->vm, (uint16_t) (far >> 16),
                                             far & DOS_OFFSET_MASK, (uint32_t) count * 4U, false)
                               : NULL;
    POINT *widened =
        words != NULL ? room_for((uint32_t) count * (uint32_t) sizeof(*widened)) : NULL;
    HDC dc = w16_hdc_arg(host, regs, 6);

    if (widened == NULL) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    for (int i = 0; i < count; i++) {
        widened[i].x = word_at(words + 4 * i);
        widened[i].y = word_at(words + 4 * i + 2);
    }
    w16_set_ax(regs,
               (polygon ? Polygon(dc, widened, count) : Polyline(dc, widened, count)) ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t g16_Polygon(W16Host *host, GuestRegs *regs)
{
    return points(host, regs, true);
}

cpu_next_t g16_Polyline(W16Host *host, GuestRegs *regs)
{
    return points(host, regs, false);
}

/* SetROP2, SetStretchBltMode and SetTextAlign (hdc, value): the value before. */
cpu_next_t g16_SetROP2(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) SetROP2(w16_hdc_arg(host, regs, 2), int_at(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetROP2(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetROP2(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_SetStretchBltMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               (uint16_t) SetStretchBltMode(w16_hdc_arg(host, regs, 2), int_at(host, regs, 0)));

    return CpuGoOn;
}

/* GetStretchBltMode(hdc). */
cpu_next_t g16_GetStretchBltMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetStretchBltMode(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* GetPolyFillMode(hdc) and SetPolyFillMode(hdc, fnMode). */
cpu_next_t g16_GetPolyFillMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetPolyFillMode(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_SetPolyFillMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) SetPolyFillMode(w16_hdc_arg(host, regs, 2), int_at(host, regs, 0)));

    return CpuGoOn;
}

/* GetCharWidth(hdc, uFirstChar, uLastChar, lpnWidths): 256 letters at most, their widths words. */
cpu_next_t g16_GetCharWidth(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t last = w16_arg16(host, regs, 4);
    uint32_t first = w16_arg16(host, regs, 6);
    int wide[LETTERS];
    uint16_t widths[LETTERS];
    uint32_t count = last >= first && last < LETTERS ? last - first + 1U : 0U;
    bool done = count != 0 && GetCharWidthA(w16_hdc_arg(host, regs, 8), first, last, wide);

    for (uint32_t at = 0; done && at < count; at++) {
        widths[at] = (uint16_t) wide[at];
    }
    done = done && cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, widths,
                             count * sizeof(widths[0]));
    w16_set_ax(regs, done ? 1U : 0U);

    return CpuGoOn;
}

/* GetAspectRatioFilter(hdc): there is none. */
cpu_next_t g16_GetAspectRatioFilter(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, 0);

    return CpuGoOn;
}

/* UpdateColors(hdc): 0, whether it did anything or not. */
cpu_next_t g16_UpdateColors(W16Host *host, GuestRegs *regs)
{
    (void) UpdateColors(w16_hdc_arg(host, regs, 0));
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

/*
 * AddFontResource(lpszFilename), RemoveFontResource(lpszFilename) and
 * CreateScalableFontResource(fHidden, lpszResourceFile, lpszFontFile,
 * lpszCurrentPath): no font was added, none was there, none was made, as for a
 * file that holds none. STAND-IN: GDI32 takes no fonts from files yet.
 */
static cpu_next_t no_font(GuestRegs *regs)
{
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

cpu_next_t g16_AddFontResource(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return no_font(regs);
}

cpu_next_t g16_RemoveFontResource(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return no_font(regs);
}

cpu_next_t g16_CreateScalableFontResource(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return no_font(regs);
}

cpu_next_t g16_SetTextAlign(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) SetTextAlign(w16_hdc_arg(host, regs, 2), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetTextAlign(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetTextAlign(w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* GetNearestColor(hdc, crColor). */
cpu_next_t g16_GetNearestColor(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, GetNearestColor(w16_hdc_arg(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t g16_GetNearestPaletteIndex(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetNearestPaletteIndex(
                         (HANDLE) (uintptr_t) w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* ExtFloodFill(hdc, nXStart, nYStart, crColor, fuFillType). */
cpu_next_t g16_ExtFloodFill(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, ExtFloodFill(w16_hdc_arg(host, regs, 10), int_at(host, regs, 8),
                                  int_at(host, regs, 6), w16_arg32(host, regs, 2),
                                  w16_arg16(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* TabbedTextOut(hDC, x, y, lpString, nCount, nTabs, lpTabs, nOrigin): the text's extent. */
cpu_next_t u16_TabbedTextOut(W16Host *host, GuestRegs *regs)
{
    int count = int_at(host, regs, 8);
    int tabs = int_at(host, regs, 6);
    const char *text = text_at(host, w16_arg32(host, regs, 10), count);
    const int *stops = ints_at(host, w16_arg32(host, regs, 2), tabs);

    w16_set_dx_ax(regs, text != NULL ? (uint32_t) TabbedTextOutA(
                                           w16_hdc_arg(host, regs, 18), int_at(host, regs, 16),
                                           int_at(host, regs, 14), text, count,
                                           stops != NULL ? tabs : 0, stops, int_at(host, regs, 0))
                                     : 0U);

    return CpuGoOn;
}

/* GetTabbedTextExtent(hDC, lpString, nCount, nTabs, lpTabs). */
cpu_next_t u16_GetTabbedTextExtent(W16Host *host, GuestRegs *regs)
{
    int count = int_at(host, regs, 6);
    int tabs = int_at(host, regs, 4);
    const char *text = text_at(host, w16_arg32(host, regs, 8), count);
    const int *stops = ints_at(host, w16_arg32(host, regs, 0), tabs);

    w16_set_dx_ax(
        regs, text != NULL ? (uint32_t) GetTabbedTextExtentA(w16_hdc_arg(host, regs, 12), text,
                                                             count, stops != NULL ? tabs : 0, stops)
                           : 0U);

    return CpuGoOn;
}

static BOOL WINAPI gray_output(HDC hdc, LPARAM data, int count)
{
    const W16Callback *callback = (const W16Callback *) data;
    const uint16_t words[4] = {
        w16_object16(callback->host, W16HandleDc, (uint32_t) (uintptr_t) hdc),
        (uint16_t) (callback->data >> 16), (uint16_t) callback->data, (uint16_t) count};

    return (w16_call_back(callback, words, 4) & DOS_OFFSET_MASK) != 0;
}

/*
 * GrayString(hDC, hBrush, lpOutputFunc, lpData, nCount, X, Y, nWidth,
 * nHeight): drawn by the program's procedure, or with none TextOut's own, of
 * the text @p lpData then is.
 */
cpu_next_t u16_GrayString(W16Host *host, GuestRegs *regs)
{
    uint32_t data = w16_arg32(host, regs, 10);
    int count = int_at(host, regs, 8);
    W16Callback callback = w16_callback(host, regs, w16_arg32(host, regs, 14), data);
    uint32_t length = 0;
    LPARAM given = (LPARAM) &callback;

    if (callback.proc == 0) {
        given = (LPARAM) (count != 0 ? text_at(host, data, count)
                                     : cpu_string_at(host->vm, (uint16_t) (data >> 16),
                                                     data & DOS_OFFSET_MASK, &length));
    }
    w16_set_ax(regs, given != 0 && GrayStringA(w16_hdc_arg(host, regs, 20),
                                               (HBRUSH) (uintptr_t) w16_arg16(host, regs, 18),
                                               callback.proc != 0 ? gray_output : NULL, given,
                                               count, int_at(host, regs, 6), int_at(host, regs, 4),
                                               int_at(host, regs, 2), int_at(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}
