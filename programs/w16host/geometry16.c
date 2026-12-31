/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's positions, rectangles and points (ADR-283), in W16HOST's own
 * Win32 calls: RECT16 and POINT16 are words where Win32's are longs, so
 * each is read, given to USER32 as Win32's, and written back. Rectangle
 * arithmetic is USER32's too, so its rules are one in both widths.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define RECT16_BYTES 8U
#define POINT16_BYTES 4U

static int16_t word_at(const uint8_t *at)
{
    return (int16_t) ((uint32_t) at[0] | (uint32_t) at[1] << 8);
}

static void put_word(uint8_t *at, int32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) ((uint32_t) value >> 8);
}

HWND w16_hwnd_arg(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HWND) (uintptr_t) w16_window32(host, w16_arg16(host, regs, at));
}

bool w16_read_rect(W16Host *host, uint32_t far, RECT *rect)
{
    uint8_t bytes[RECT16_BYTES];

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, sizeof(bytes))) {
        return false;
    }
    rect->left = word_at(bytes + 0);
    rect->top = word_at(bytes + 2);
    rect->right = word_at(bytes + 4);
    rect->bottom = word_at(bytes + 6);

    return true;
}

void w16_write_rect(W16Host *host, uint32_t far, const RECT *rect)
{
    uint8_t bytes[RECT16_BYTES];

    put_word(bytes + 0, rect->left);
    put_word(bytes + 2, rect->top);
    put_word(bytes + 4, rect->right);
    put_word(bytes + 6, rect->bottom);
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, sizeof(bytes));
}

static bool read_point(W16Host *host, uint32_t far, POINT *point)
{
    uint8_t bytes[POINT16_BYTES];

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, sizeof(bytes))) {
        return false;
    }
    point->x = word_at(bytes + 0);
    point->y = word_at(bytes + 2);

    return true;
}

static void write_point(W16Host *host, uint32_t far, const POINT *point)
{
    uint8_t bytes[POINT16_BYTES];

    put_word(bytes + 0, point->x);
    put_word(bytes + 2, point->y);
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, sizeof(bytes));
}

/* A POINT passed by value: x in the low word, y in the high. */
static POINT point_of(uint32_t value)
{
    POINT point = {(int16_t) (value & DOS_OFFSET_MASK), (int16_t) (value >> 16)};

    return point;
}

/* SetWindowPos's hwndInsertAfter: HWND_TOP and HWND_BOTTOM, -1 and -2 as Win32 spells them. */
static HWND after_of(W16Host *host, uint16_t after)
{
    if (after <= 1U || after >= 0xFFFEU) {
        return (HWND) (intptr_t) (int16_t) after;
    }

    return (HWND) (uintptr_t) w16_window32(host, after);
}

/* SetWindowPos(hWnd, hWndInsertAfter, X, Y, cx, cy, uFlags). */
cpu_next_t u16_SetWindowPos(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               SetWindowPos(w16_hwnd_arg(host, regs, 12), after_of(host, w16_arg16(host, regs, 10)),
                            (int16_t) w16_arg16(host, regs, 8), (int16_t) w16_arg16(host, regs, 6),
                            (int16_t) w16_arg16(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                            w16_arg16(host, regs, 0))
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

cpu_next_t u16_BeginDeferWindowPos(W16Host *host, GuestRegs *regs)
{
    HANDLE moves = BeginDeferWindowPos((int16_t) w16_arg16(host, regs, 0));

    w16_set_ax(regs, w16_object16(host, W16HandleMoves, (uint32_t) (uintptr_t) moves));

    return CpuGoOn;
}

/* DeferWindowPos(hWinPosInfo, hWnd, hWndInsertAfter, x, y, cx, cy, flags). */
cpu_next_t u16_DeferWindowPos(W16Host *host, GuestRegs *regs)
{
    HANDLE moves = DeferWindowPos(
        (HANDLE) (uintptr_t) w16_object32(host, W16HandleMoves, w16_arg16(host, regs, 14)),
        w16_hwnd_arg(host, regs, 12), after_of(host, w16_arg16(host, regs, 10)),
        (int16_t) w16_arg16(host, regs, 8), (int16_t) w16_arg16(host, regs, 6),
        (int16_t) w16_arg16(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
        w16_arg16(host, regs, 0));

    w16_set_ax(regs, w16_object16(host, W16HandleMoves, (uint32_t) (uintptr_t) moves));

    return CpuGoOn;
}

cpu_next_t u16_EndDeferWindowPos(W16Host *host, GuestRegs *regs)
{
    HANDLE moves =
        (HANDLE) (uintptr_t) w16_object32(host, W16HandleMoves, w16_arg16(host, regs, 0));

    w16_set_ax(regs, EndDeferWindowPos(moves) ? 1U : 0U);

    return CpuGoOn;
}

/* MoveWindow(hWnd, X, Y, nWidth, nHeight, bRepaint). */
cpu_next_t u16_MoveWindow(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               MoveWindow(w16_hwnd_arg(host, regs, 10), (int16_t) w16_arg16(host, regs, 8),
                          (int16_t) w16_arg16(host, regs, 6), (int16_t) w16_arg16(host, regs, 4),
                          (int16_t) w16_arg16(host, regs, 2), w16_arg16(host, regs, 0))
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

cpu_next_t u16_GetWindowRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    if (GetWindowRect(w16_hwnd_arg(host, regs, 4), &rect)) {
        w16_write_rect(host, w16_arg32(host, regs, 0), &rect);
    }

    return CpuGoOn;
}

cpu_next_t u16_GetClientRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    if (GetClientRect(w16_hwnd_arg(host, regs, 4), &rect)) {
        w16_write_rect(host, w16_arg32(host, regs, 0), &rect);
    }

    return CpuGoOn;
}

/* WINDOWPLACEMENT16: length, flags, showCmd, the two points and the rectangle, all words. */
#define WINDOWPLACEMENT16_BYTES 22U

/*
 * GetWindowPlacement(hWnd, lpwndpl): USER32's answer in 16-bit words. A
 * structure whose length is not its 22 is refused, as USER32 refuses one not
 * its 44, and nothing is written; the length stays as the program set it
 * (ADR-511; PROVISIONAL until Q108V16).
 */
cpu_next_t u16_GetWindowPlacement(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    HWND hwnd = w16_hwnd_arg(host, regs, 4);
    uint8_t bytes[WINDOWPLACEMENT16_BYTES];
    WINDOWPLACEMENT place;
    bool answer = false;

    if (cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, sizeof(bytes)) &&
        (uint16_t) word_at(bytes) == WINDOWPLACEMENT16_BYTES) {
        place.length = sizeof(place);
        if (GetWindowPlacement(hwnd, &place)) {
            put_word(bytes + 2, (int32_t) place.flags);
            put_word(bytes + 4, (int32_t) place.showCmd);
            put_word(bytes + 6, place.ptMinPosition.x);
            put_word(bytes + 8, place.ptMinPosition.y);
            put_word(bytes + 10, place.ptMaxPosition.x);
            put_word(bytes + 12, place.ptMaxPosition.y);
            put_word(bytes + 14, place.rcNormalPosition.left);
            put_word(bytes + 16, place.rcNormalPosition.top);
            put_word(bytes + 18, place.rcNormalPosition.right);
            put_word(bytes + 20, place.rcNormalPosition.bottom);
            answer = cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes,
                               sizeof(bytes));
        }
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

/*
 * SetWindowPlacement(hWnd, lpwndpl): the same words given, by the same rule of
 * their length. STAND-IN: USER32 makes an icon of a window for
 * SW_SHOWMINIMIZED alone, Windows 95 for the two other ways to ask too.
 */
cpu_next_t u16_SetWindowPlacement(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t bytes[WINDOWPLACEMENT16_BYTES];
    HWND hwnd = w16_hwnd_arg(host, regs, 4);
    WINDOWPLACEMENT place = {sizeof(place)};
    bool answer = false;

    if (cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, sizeof(bytes)) &&
        (uint16_t) word_at(bytes) == WINDOWPLACEMENT16_BYTES) {
        place.flags = (uint16_t) word_at(bytes + 2);
        place.showCmd = (uint16_t) word_at(bytes + 4);
        place.ptMinPosition = (POINT) {word_at(bytes + 6), word_at(bytes + 8)};
        place.ptMaxPosition = (POINT) {word_at(bytes + 10), word_at(bytes + 12)};
        place.rcNormalPosition = (RECT) {word_at(bytes + 14), word_at(bytes + 16),
                                         word_at(bytes + 18), word_at(bytes + 20)};
        answer = SetWindowPlacement(hwnd, &place) != FALSE;
        if ((place.showCmd == SW_MINIMIZE || place.showCmd == SW_SHOWMINNOACTIVE) &&
            !IsIconic(hwnd)) {
            (void) ShowWindow(hwnd, (int) place.showCmd);
        }
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

static cpu_next_t map_point(W16Host *host, GuestRegs *regs, bool to_client)
{
    uint32_t far = w16_arg32(host, regs, 0);
    HWND hwnd = w16_hwnd_arg(host, regs, 4);
    POINT point;

    if (read_point(host, far, &point) &&
        (to_client ? ScreenToClient(hwnd, &point) : ClientToScreen(hwnd, &point))) {
        write_point(host, far, &point);
    }

    return CpuGoOn;
}

cpu_next_t u16_ScreenToClient(W16Host *host, GuestRegs *regs)
{
    return map_point(host, regs, true);
}

cpu_next_t u16_ClientToScreen(W16Host *host, GuestRegs *regs)
{
    return map_point(host, regs, false);
}

/* WindowFromPoint(pt): the window there, a POINT by value. */
cpu_next_t u16_WindowFromPoint(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) WindowFromPoint(
                                            point_of(w16_arg32(host, regs, 0)))));

    return CpuGoOn;
}

/* SetRect(lprc, xLeft, yTop, xRight, yBottom). */
cpu_next_t u16_SetRect(W16Host *host, GuestRegs *regs)
{
    RECT rect = {(int16_t) w16_arg16(host, regs, 6), (int16_t) w16_arg16(host, regs, 4),
                 (int16_t) w16_arg16(host, regs, 2), (int16_t) w16_arg16(host, regs, 0)};

    w16_write_rect(host, w16_arg32(host, regs, 8), &rect);

    return CpuGoOn;
}

cpu_next_t u16_SetRectEmpty(W16Host *host, GuestRegs *regs)
{
    RECT rect = {0, 0, 0, 0};

    w16_write_rect(host, w16_arg32(host, regs, 0), &rect);

    return CpuGoOn;
}

/* CopyRect(lprcDst, lprcSrc). */
cpu_next_t u16_CopyRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    if (w16_read_rect(host, w16_arg32(host, regs, 0), &rect)) {
        w16_write_rect(host, w16_arg32(host, regs, 4), &rect);
    }

    return CpuGoOn;
}

cpu_next_t u16_IsRectEmpty(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    w16_set_ax(regs, !w16_read_rect(host, w16_arg32(host, regs, 0), &rect) || IsRectEmpty(&rect)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* PtInRect(lprc, pt). */
cpu_next_t u16_PtInRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    w16_set_ax(regs, w16_read_rect(host, w16_arg32(host, regs, 4), &rect) &&
                             PtInRect(&rect, point_of(w16_arg32(host, regs, 0)))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* OffsetRect and InflateRect (lprc, x, y): the rectangle moved or grown in place. */
static cpu_next_t change_rect(W16Host *host, GuestRegs *regs, bool inflate)
{
    uint32_t far = w16_arg32(host, regs, 4);
    int x = (int16_t) w16_arg16(host, regs, 2);
    int y = (int16_t) w16_arg16(host, regs, 0);
    RECT rect;

    if (w16_read_rect(host, far, &rect) &&
        (inflate ? InflateRect(&rect, x, y) : OffsetRect(&rect, x, y))) {
        w16_write_rect(host, far, &rect);
    }

    return CpuGoOn;
}

cpu_next_t u16_OffsetRect(W16Host *host, GuestRegs *regs)
{
    return change_rect(host, regs, false);
}

cpu_next_t u16_InflateRect(W16Host *host, GuestRegs *regs)
{
    return change_rect(host, regs, true);
}

typedef enum
{
    RectIntersect,
    RectUnion,
    RectSubtract
} rect_op_t;

/* IntersectRect, UnionRect and SubtractRect (lprcDst, lprcSrc1, lprcSrc2). */
static cpu_next_t combine_rects(W16Host *host, GuestRegs *regs, rect_op_t op)
{
    RECT first;
    RECT second;
    RECT result = {0, 0, 0, 0};
    BOOL answer = FALSE;

    if (w16_read_rect(host, w16_arg32(host, regs, 4), &first) &&
        w16_read_rect(host, w16_arg32(host, regs, 0), &second)) {
        switch (op) {
        case RectIntersect:
            answer = IntersectRect(&result, &first, &second);
            break;
        case RectUnion:
            answer = UnionRect(&result, &first, &second);
            break;
        case RectSubtract:
        default:
            answer = SubtractRect(&result, &first, &second);
            break;
        }
    }
    w16_write_rect(host, w16_arg32(host, regs, 8), &result);
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t u16_IntersectRect(W16Host *host, GuestRegs *regs)
{
    return combine_rects(host, regs, RectIntersect);
}

cpu_next_t u16_UnionRect(W16Host *host, GuestRegs *regs)
{
    return combine_rects(host, regs, RectUnion);
}

cpu_next_t u16_SubtractRect(W16Host *host, GuestRegs *regs)
{
    return combine_rects(host, regs, RectSubtract);
}

/* EqualRect(lprc1, lprc2). */
cpu_next_t u16_EqualRect(W16Host *host, GuestRegs *regs)
{
    RECT first;
    RECT second;

    w16_set_ax(regs, w16_read_rect(host, w16_arg32(host, regs, 4), &first) &&
                             w16_read_rect(host, w16_arg32(host, regs, 0), &second) &&
                             EqualRect(&first, &second)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/*
 * MapWindowPoints(hWndFrom, hWndTo, lpPoints, cPoints): how far each moved,
 * x in AX and y in DX, as Windows 95 answers, where Windows 3.1 said nothing.
 */
cpu_next_t u16_MapWindowPoints(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    uint32_t count = w16_arg16(host, regs, 0);
    POINT from = {0, 0};
    int moved = MapWindowPoints(w16_hwnd_arg(host, regs, 8), w16_hwnd_arg(host, regs, 6), &from, 1);

    for (uint32_t index = 0; index < count; index++) {
        POINT point;

        if (!read_point(host, far + index * POINT16_BYTES, &point)) {
            break;
        }
        point.x += from.x;
        point.y += from.y;
        write_point(host, far + index * POINT16_BYTES, &point);
    }
    w16_set_dx_ax(regs, (uint32_t) moved);

    return CpuGoOn;
}
