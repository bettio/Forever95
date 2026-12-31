/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's origins and extents for 16-bit code, over GDI32's. Each call comes
 * twice in Win16: the old form answers the pair it replaced in DX:AX; the
 * newer writes that same pair where it is asked to and answers TRUE, or FALSE
 * and nothing written where there is no DC. What only reads a DC answers TRUE
 * and zeros even then (run.w16_coords).
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define POINT16_BYTES 4U
/* The points LPtoDP takes over at once. */
#define POINTS_PIECE 32U

/* An origin or an extent set: the pair before in @p pair_out, left alone when it could not be; what
 * the newer form answers. */
typedef BOOL (*PairCall)(HDC hdc, int x, int y, POINT *pair_out);

static int int_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (int16_t) w16_arg16(host, regs, at);
}

static BOOL set_window_org(HDC hdc, int x, int y, POINT *pair_out)
{
    return SetWindowOrgEx(hdc, x, y, pair_out);
}

static BOOL set_viewport_org(HDC hdc, int x, int y, POINT *pair_out)
{
    return SetViewportOrgEx(hdc, x, y, pair_out);
}

static BOOL offset_window_org(HDC hdc, int x, int y, POINT *pair_out)
{
    return OffsetWindowOrgEx(hdc, x, y, pair_out);
}

static BOOL move_to(HDC hdc, int x, int y, POINT *pair_out)
{
    return MoveToEx(hdc, x, y, pair_out);
}

/* GDI32 refuses a zero extent as Windows 95 does: a window's by a pair of zeros and TRUE, a
 * viewport's by FALSE. */
static BOOL set_window_ext(HDC hdc, int x, int y, POINT *pair_out)
{
    SIZE size = {0, 0};

    if (!SetWindowExtEx(hdc, x, y, &size)) {
        return FALSE;
    }
    *pair_out = (POINT) {size.cx, size.cy};

    return TRUE;
}

static BOOL set_viewport_ext(HDC hdc, int x, int y, POINT *pair_out)
{
    SIZE size = {0, 0};

    if (!SetViewportExtEx(hdc, x, y, &size)) {
        return FALSE;
    }
    *pair_out = (POINT) {size.cx, size.cy};

    return TRUE;
}

static void put_word(uint8_t *at, LONG value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) ((uint32_t) value >> 8);
}

static void answer_packed(GuestRegs *regs, const POINT *pair)
{
    w16_set_dx_ax(regs, ((uint32_t) pair->x & DOS_OFFSET_MASK) | (uint32_t) pair->y << 16);
}

/* The old form, (hdc, x, y): the pair before, x in AX and y in DX. */
static cpu_next_t old_form(W16Host *host, GuestRegs *regs, PairCall call)
{
    POINT pair = {0, 0};

    (void) call(w16_hdc_arg(host, regs, 4), int_at(host, regs, 2), int_at(host, regs, 0), &pair);
    answer_packed(regs, &pair);

    return CpuGoOn;
}

/* The pair written where the last argument says, if anywhere, and TRUE. */
static cpu_next_t answer_pair(W16Host *host, GuestRegs *regs, LONG x, LONG y)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t bytes[POINT16_BYTES];

    put_word(bytes + 0, x);
    put_word(bytes + 2, y);
    if (far != 0) {
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes,
                         sizeof(bytes));
    }
    w16_set_ax(regs, 1);

    return CpuGoOn;
}

/* The newer form, (hdc, x, y, lpPair). */
static cpu_next_t new_form(W16Host *host, GuestRegs *regs, PairCall call)
{
    POINT pair = {0, 0};

    if (!call(w16_hdc_arg(host, regs, 8), int_at(host, regs, 6), int_at(host, regs, 4), &pair)) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }

    return answer_pair(host, regs, pair.x, pair.y);
}

static HGDIOBJ bitmap_at(W16Host *host, const GuestRegs *regs, uint32_t at)
{
    return (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, at);
}

/* GetBitmapDimensionEx(hbm, lpSize): the size its program gave it; FALSE for no bitmap. */
cpu_next_t g16_GetBitmapDimensionEx(W16Host *host, GuestRegs *regs)
{
    SIZE size = {0, 0};

    if (!GetBitmapDimensionEx(bitmap_at(host, regs, 4), &size)) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }

    return answer_pair(host, regs, size.cx, size.cy);
}

/* SetBitmapDimensionEx(hbm, nX, nY, lpSize): the one before where lpSize says. */
cpu_next_t g16_SetBitmapDimensionEx(W16Host *host, GuestRegs *regs)
{
    SIZE size = {0, 0};

    if (!SetBitmapDimensionEx(bitmap_at(host, regs, 8), int_at(host, regs, 6),
                              int_at(host, regs, 4), &size)) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }

    return answer_pair(host, regs, size.cx, size.cy);
}

cpu_next_t g16_SetWindowOrg(W16Host *host, GuestRegs *regs)
{
    return old_form(host, regs, set_window_org);
}

cpu_next_t g16_SetViewportOrg(W16Host *host, GuestRegs *regs)
{
    return old_form(host, regs, set_viewport_org);
}

cpu_next_t g16_SetViewportExt(W16Host *host, GuestRegs *regs)
{
    return old_form(host, regs, set_viewport_ext);
}

cpu_next_t g16_SetWindowExt(W16Host *host, GuestRegs *regs)
{
    return old_form(host, regs, set_window_ext);
}

cpu_next_t g16_OffsetWindowOrg(W16Host *host, GuestRegs *regs)
{
    return old_form(host, regs, offset_window_org);
}

cpu_next_t g16_SetWindowOrgEx(W16Host *host, GuestRegs *regs)
{
    return new_form(host, regs, set_window_org);
}

cpu_next_t g16_SetViewportOrgEx(W16Host *host, GuestRegs *regs)
{
    return new_form(host, regs, set_viewport_org);
}

cpu_next_t g16_SetWindowExtEx(W16Host *host, GuestRegs *regs)
{
    return new_form(host, regs, set_window_ext);
}

cpu_next_t g16_SetViewportExtEx(W16Host *host, GuestRegs *regs)
{
    return new_form(host, regs, set_viewport_ext);
}

cpu_next_t g16_OffsetWindowOrgEx(W16Host *host, GuestRegs *regs)
{
    return new_form(host, regs, offset_window_org);
}

cpu_next_t g16_MoveToEx(W16Host *host, GuestRegs *regs)
{
    return new_form(host, regs, move_to);
}

cpu_next_t g16_GetWindowOrg(W16Host *host, GuestRegs *regs)
{
    POINT at = {0, 0};

    (void) GetWindowOrgEx(w16_hdc_arg(host, regs, 0), &at);
    answer_packed(regs, &at);

    return CpuGoOn;
}

/* GetViewportExtEx(hdc, lpSize) and GetWindowExtEx(hdc, lpSize). */
cpu_next_t g16_GetCurrentPositionEx(W16Host *host, GuestRegs *regs)
{
    POINT point = {0, 0};

    (void) GetCurrentPositionEx(w16_hdc_arg(host, regs, 4), &point);

    return answer_pair(host, regs, point.x, point.y);
}

cpu_next_t g16_GetWindowOrgEx(W16Host *host, GuestRegs *regs)
{
    POINT point = {0, 0};

    (void) GetWindowOrgEx(w16_hdc_arg(host, regs, 4), &point);

    return answer_pair(host, regs, point.x, point.y);
}

cpu_next_t g16_GetViewportExtEx(W16Host *host, GuestRegs *regs)
{
    SIZE size = {0, 0};

    (void) GetViewportExtEx(w16_hdc_arg(host, regs, 4), &size);

    return answer_pair(host, regs, size.cx, size.cy);
}

cpu_next_t g16_GetWindowExtEx(W16Host *host, GuestRegs *regs)
{
    SIZE size = {0, 0};

    (void) GetWindowExtEx(w16_hdc_arg(host, regs, 4), &size);

    return answer_pair(host, regs, size.cx, size.cy);
}

/* ScaleViewportExtEx(hdc, xNum, xDenom, yNum, yDenom, lpSize). */
cpu_next_t g16_ScaleViewportExtEx(W16Host *host, GuestRegs *regs)
{
    SIZE size = {0, 0};

    if (!ScaleViewportExtEx(w16_hdc_arg(host, regs, 12), int_at(host, regs, 10),
                            int_at(host, regs, 8), int_at(host, regs, 6), int_at(host, regs, 4),
                            &size)) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }

    return answer_pair(host, regs, size.cx, size.cy);
}

/* LPtoDP(hdc, lpPoints, nCount): each point of 16-bit code's array, in place. */
cpu_next_t g16_LPtoDP(W16Host *host, GuestRegs *regs)
{
    int count = int_at(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    HDC hdc = w16_hdc_arg(host, regs, 6);
    uint16_t selector = (uint16_t) (far >> 16);
    uint32_t offset = far & DOS_OFFSET_MASK;
    BOOL done = TRUE;

    for (int at = 0; done && at < count; at += (int) POINTS_PIECE) {
        uint32_t piece =
            (uint32_t) (count - at) < POINTS_PIECE ? (uint32_t) (count - at) : POINTS_PIECE;
        POINT points[POINTS_PIECE];
        uint8_t bytes[POINTS_PIECE * POINT16_BYTES];

        done = cpu_read(host->vm, selector, offset, bytes, piece * POINT16_BYTES);
        for (uint32_t index = 0; index < piece; index++) {
            const uint8_t *in = bytes + index * POINT16_BYTES;

            points[index].x = (int16_t) (in[0] | in[1] << 8);
            points[index].y = (int16_t) (in[2] | in[3] << 8);
        }
        done = done && LPtoDP(hdc, points, (int) piece);
        for (uint32_t index = 0; index < piece; index++) {
            put_word(bytes + index * POINT16_BYTES, points[index].x);
            put_word(bytes + index * POINT16_BYTES + 2U, points[index].y);
        }
        done = done && cpu_write(host->vm, selector, offset, bytes, piece * POINT16_BYTES);
        offset += piece * POINT16_BYTES;
    }
    w16_set_ax(regs, done ? 1U : 0U);

    return CpuGoOn;
}
