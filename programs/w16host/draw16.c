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
#define TEXTMETRIC16_BYTES 31U
#define TEXT16_MAX 256U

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

/* A line's walk handed to 16-bit code: its procedure, its data, the task's registers. */
typedef struct
{
    W16Host *host;
    GuestRegs call;
    uint32_t proc;
    uint32_t data;
} LineWalk;

static void WINAPI line_point(int x, int y, LPARAM data)
{
    LineWalk *walk = (LineWalk *) data;
    GuestRegs call = walk->call;
    const uint16_t words[4] = {(uint16_t) x, (uint16_t) y, (uint16_t) (walk->data >> 16),
                               (uint16_t) walk->data};

    (void) w16_call_far(walk->host, &call, (uint16_t) (walk->proc >> 16), (uint16_t) walk->proc,
                        words, 4);
}

/*
 * LineDDA(nXStart, nYStart, nXEnd, nYEnd, lpLineFunc, lpData): GDI32's walk,
 * the points LineTo lights, each handed to the 16-bit procedure as it comes.
 */
cpu_next_t g16_LineDDA(W16Host *host, GuestRegs *regs)
{
    LineWalk walk = {host, *regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)};
    uint16_t dgroup = (uint16_t) (host->task.hinstance + 1U);

    walk.call.eax = dgroup;
    walk.call.ds = dgroup;
    walk.call.es = 0;
    if (walk.proc != 0) {
        (void) LineDDA(int_at(host, regs, 14), int_at(host, regs, 12), int_at(host, regs, 10),
                       int_at(host, regs, 8), line_point, (LPARAM) &walk);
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

/*
 * ExtTextOut(hdc, x, y, fuOptions, lprc, lpString, cbString, lpDx): the
 * rectangle a RECT16, the widths words, as many as GDI32 draws characters.
 */
cpu_next_t g16_ExtTextOut(W16Host *host, GuestRegs *regs)
{
    uint32_t rect_far = w16_arg32(host, regs, 10);
    uint32_t widths_far = w16_arg32(host, regs, 0);
    int count = (int) w16_arg16(host, regs, 4);
    const char *text = text_at(host, w16_arg32(host, regs, 6), count);
    int widths[TEXT16_MAX];
    RECT rect;

    if (count > (int) TEXT16_MAX) {
        count = (int) TEXT16_MAX;
    }
    if (text == NULL || (rect_far != 0 && !w16_read_rect(host, rect_far, &rect))) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    if (widths_far != 0 && count > 0) {
        const uint8_t *words =
            cpu_host_at(host->vm, (uint16_t) (widths_far >> 16), widths_far & DOS_OFFSET_MASK,
                        (uint32_t) count * 2U, false);

        if (words == NULL) {
            w16_set_ax(regs, 0);
            return CpuGoOn;
        }
        for (int i = 0; i < count; i++) {
            widths[i] = word_at(words + 2 * i);
        }
    }
    w16_set_ax(regs, ExtTextOutA(w16_hdc_arg(host, regs, 20), int_at(host, regs, 18),
                                 int_at(host, regs, 16), w16_arg16(host, regs, 14),
                                 rect_far != 0 ? &rect : NULL, text, (UINT) count,
                                 widths_far != 0 ? widths : NULL)
                         ? 1U
                         : 0U);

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

/* GetTextMetrics(hdc, lptm): TEXTMETRIC16, its words then its bytes then its last words. */
cpu_next_t g16_GetTextMetrics(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t tm16[TEXTMETRIC16_BYTES];
    TEXTMETRICA tm;
    BOOL done = GetTextMetricsA(w16_hdc_arg(host, regs, 4), &tm);

    if (done) {
        put16(tm16 + 0, (uint32_t) tm.tmHeight);
        put16(tm16 + 2, (uint32_t) tm.tmAscent);
        put16(tm16 + 4, (uint32_t) tm.tmDescent);
        put16(tm16 + 6, (uint32_t) tm.tmInternalLeading);
        put16(tm16 + 8, (uint32_t) tm.tmExternalLeading);
        put16(tm16 + 10, (uint32_t) tm.tmAveCharWidth);
        put16(tm16 + 12, (uint32_t) tm.tmMaxCharWidth);
        put16(tm16 + 14, (uint32_t) tm.tmWeight);
        tm16[16] = tm.tmItalic;
        tm16[17] = tm.tmUnderlined;
        tm16[18] = tm.tmStruckOut;
        tm16[19] = tm.tmFirstChar;
        tm16[20] = tm.tmLastChar;
        tm16[21] = tm.tmDefaultChar;
        tm16[22] = tm.tmBreakChar;
        tm16[23] = tm.tmPitchAndFamily;
        tm16[24] = tm.tmCharSet;
        put16(tm16 + 25, (uint32_t) tm.tmOverhang);
        put16(tm16 + 27, (uint32_t) tm.tmDigitizedAspectX);
        put16(tm16 + 29, (uint32_t) tm.tmDigitizedAspectY);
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

/* The most points Polygon and Polyline widen at once (PROVISIONAL: more are refused). */
#define POINTS16_MAX 512U

/* Polygon and Polyline (hdc, lpPoints, nCount): POINT16s widened. */
static cpu_next_t points(W16Host *host, GuestRegs *regs, bool polygon)
{
    static POINT widened[POINTS16_MAX];
    int count = int_at(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    const uint8_t *words = count > 0 && (uint32_t) count <= POINTS16_MAX
                               ? cpu_host_at(host->vm, (uint16_t) (far >> 16),
                                             far & DOS_OFFSET_MASK, (uint32_t) count * 4U, false)
                               : NULL;
    HDC dc = w16_hdc_arg(host, regs, 6);

    if (words == NULL) {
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

cpu_next_t g16_SetStretchBltMode(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               (uint16_t) SetStretchBltMode(w16_hdc_arg(host, regs, 2), int_at(host, regs, 0)));

    return CpuGoOn;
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
