/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's painting (ADR-283), in W16HOST's own Win32 calls. Win16's
 * PAINTSTRUCT is 32 bytes, its DC, flags and rectangle words; EndPaint
 * takes back from it what BeginPaint gave, its DC widened through the
 * host's map. DrawText's rectangle is a RECT16 it may change.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define PAINTSTRUCT16_BYTES 32U

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static int16_t word_at(const uint8_t *at)
{
    return (int16_t) ((uint32_t) at[0] | (uint32_t) at[1] << 8);
}

static HBRUSH brush_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HBRUSH) (uintptr_t) w16_arg16(host, regs, at);
}

static cpu_next_t answer_dc(W16Host *host, GuestRegs *regs, HDC dc)
{
    w16_set_ax(regs, w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) dc));

    return CpuGoOn;
}

/* BeginPaint(hWnd, lpPaint): the DC, and PAINTSTRUCT16 filled. */
cpu_next_t u16_BeginPaint(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t paint16[PAINTSTRUCT16_BYTES] = {0};
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(w16_hwnd_arg(host, regs, 4), &paint);
    uint16_t dc16 = w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) dc);

    put16(paint16 + 0, dc16);
    put16(paint16 + 2, paint.fErase ? 1U : 0U);
    put16(paint16 + 4, (uint32_t) paint.rcPaint.left);
    put16(paint16 + 6, (uint32_t) paint.rcPaint.top);
    put16(paint16 + 8, (uint32_t) paint.rcPaint.right);
    put16(paint16 + 10, (uint32_t) paint.rcPaint.bottom);
    put16(paint16 + 12, paint.fRestore ? 1U : 0U);
    put16(paint16 + 14, paint.fIncUpdate ? 1U : 0U);
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, paint16,
                     sizeof(paint16));
    w16_set_ax(regs, dc16);

    return CpuGoOn;
}

/* EndPaint(hWnd, lpPaint): what BeginPaint gave, read back from PAINTSTRUCT16. */
cpu_next_t u16_EndPaint(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t paint16[PAINTSTRUCT16_BYTES];
    PAINTSTRUCT paint = {0};

    if (cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, paint16,
                 sizeof(paint16))) {
        paint.hdc =
            (HDC) (uintptr_t) w16_object32(host, W16HandleDc, (uint16_t) word_at(paint16 + 0));
        paint.fErase = word_at(paint16 + 2);
        paint.rcPaint.left = word_at(paint16 + 4);
        paint.rcPaint.top = word_at(paint16 + 6);
        paint.rcPaint.right = word_at(paint16 + 8);
        paint.rcPaint.bottom = word_at(paint16 + 10);
        paint.fRestore = word_at(paint16 + 12);
        paint.fIncUpdate = word_at(paint16 + 14);
        (void) EndPaint(w16_hwnd_arg(host, regs, 4), &paint);
    }
    w16_set_ax(regs, 1);

    return CpuGoOn;
}

cpu_next_t u16_GetDC(W16Host *host, GuestRegs *regs)
{
    return answer_dc(host, regs, GetDC(w16_hwnd_arg(host, regs, 0)));
}

cpu_next_t u16_GetWindowDC(W16Host *host, GuestRegs *regs)
{
    return answer_dc(host, regs, GetWindowDC(w16_hwnd_arg(host, regs, 0)));
}

/* GetDCEx(hWnd, hrgnClip, flags): none for no window (run.w16_winplace). */
cpu_next_t u16_GetDCEx(W16Host *host, GuestRegs *regs)
{
    HWND hwnd = w16_hwnd_arg(host, regs, 6);

    return answer_dc(host, regs,
                     hwnd != NULL ? GetDCEx(hwnd, (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 4),
                                            w16_arg32(host, regs, 0))
                                  : NULL);
}

/* ReleaseDC(hWnd, hDC). */
cpu_next_t u16_ReleaseDC(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) ReleaseDC(w16_hwnd_arg(host, regs, 2), w16_hdc_arg(host, regs, 0)));

    return CpuGoOn;
}

/* A RECT16 an entry may be given NULL for: false only for a bad pointer. */
static bool optional_rect(W16Host *host, uint32_t far, RECT *rect, const RECT **out)
{
    *out = NULL;
    if (far == 0) {
        return true;
    }
    if (!w16_read_rect(host, far, rect)) {
        return false;
    }
    *out = rect;

    return true;
}

/* InvalidateRect(hWnd, lprc, bErase): NULL for the whole client area. */
cpu_next_t u16_InvalidateRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;
    const RECT *which;

    if (optional_rect(host, w16_arg32(host, regs, 2), &rect, &which)) {
        (void) InvalidateRect(w16_hwnd_arg(host, regs, 6), which, w16_arg16(host, regs, 0));
    }

    return CpuGoOn;
}

/* ValidateRect(hWnd, lprc). */
cpu_next_t u16_ValidateRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;
    const RECT *which;

    if (optional_rect(host, w16_arg32(host, regs, 0), &rect, &which)) {
        (void) ValidateRect(w16_hwnd_arg(host, regs, 4), which);
    }

    return CpuGoOn;
}

/* GetUpdateRect(hWnd, lprc, bErase): whether anything is to paint, and where. */
cpu_next_t u16_GetUpdateRect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    RECT rect = {0, 0, 0, 0};
    BOOL any = GetUpdateRect(w16_hwnd_arg(host, regs, 6), &rect, w16_arg16(host, regs, 0));

    if (far != 0) {
        w16_write_rect(host, far, &rect);
    }
    w16_set_ax(regs, any ? 1U : 0U);

    return CpuGoOn;
}

/* GetUpdateRgn(hWnd, hRgn, bErase): the kind of region it is. */
cpu_next_t u16_GetUpdateRgn(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetUpdateRgn(w16_hwnd_arg(host, regs, 4),
                                             (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 2),
                                             w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/*
 * ExcludeUpdateRgn(hdc, hwnd): what is to be painted anew taken out of what
 * the DC draws in; the kind of region that leaves. The window's region counts
 * from its client area, the DC's from its own origin.
 */
cpu_next_t u16_ExcludeUpdateRgn(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 2);
    HWND hwnd = w16_hwnd_arg(host, regs, 0);
    HGDIOBJ update = CreateRectRgn(0, 0, 0, 0);
    POINT client = {0, 0};
    POINT origin = {0, 0};
    int kind = 0;

    if (GetUpdateRgn(hwnd, update, FALSE) != 0 && ClientToScreen(hwnd, &client) &&
        GetDCOrgEx(dc, &origin)) {
        (void) OffsetRgn(update, client.x - origin.x, client.y - origin.y);
        kind = ExtSelectClipRgn(dc, update, RGN_DIFF);
    }
    (void) DeleteObject(update);
    w16_set_ax(regs, (uint16_t) kind);

    return CpuGoOn;
}

/* FillRect and FrameRect (hDC, lprc, hbr). */
static cpu_next_t brush_rect(W16Host *host, GuestRegs *regs, bool frame)
{
    RECT rect;
    int answer = 0;

    if (w16_read_rect(host, w16_arg32(host, regs, 2), &rect)) {
        HDC dc = w16_hdc_arg(host, regs, 6);
        HBRUSH brush = brush_at(host, regs, 0);

        answer = frame ? FrameRect(dc, &rect, brush) : FillRect(dc, &rect, brush);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

cpu_next_t u16_FillRect(W16Host *host, GuestRegs *regs)
{
    return brush_rect(host, regs, false);
}

cpu_next_t u16_FrameRect(W16Host *host, GuestRegs *regs)
{
    return brush_rect(host, regs, true);
}

/* InvertRect(hDC, lprc). */
cpu_next_t u16_InvertRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    if (w16_read_rect(host, w16_arg32(host, regs, 0), &rect)) {
        (void) InvertRect(w16_hdc_arg(host, regs, 4), &rect);
    }

    return CpuGoOn;
}

/*
 * DrawText(hDC, lpString, nCount, lpRect, uFormat): -1 counts to the NUL;
 * the rectangle is written back, as DT_CALCRECT changes it.
 */
cpu_next_t u16_DrawText(W16Host *host, GuestRegs *regs)
{
    uint32_t text_far = w16_arg32(host, regs, 8);
    uint32_t rect_far = w16_arg32(host, regs, 2);
    int count = (int16_t) w16_arg16(host, regs, 6);
    const char *text;
    RECT rect;
    int height = 0;

    if (count < 0) {
        uint32_t length = 0;

        text = cpu_string_at(host->vm, (uint16_t) (text_far >> 16), text_far & DOS_OFFSET_MASK,
                             &length);
        count = (int) length;
    } else {
        text = count == 0 ? ""
                          : cpu_host_at(host->vm, (uint16_t) (text_far >> 16),
                                        text_far & DOS_OFFSET_MASK, (uint32_t) count, false);
    }
    if (text != NULL && w16_read_rect(host, rect_far, &rect)) {
        height =
            DrawTextA(w16_hdc_arg(host, regs, 12), text, count, &rect, w16_arg16(host, regs, 0));
        w16_write_rect(host, rect_far, &rect);
    }
    w16_set_ax(regs, (uint16_t) height);

    return CpuGoOn;
}
