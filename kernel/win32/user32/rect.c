/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Rectangle arithmetic for programs. Nothing here touches a window, so no
 * call enters the gateway: each copies its rectangles in, works on them with
 * the window system's own helpers, and copies the answer out. The calls
 * that only write a rectangle answer -1 for TRUE, as SetRect does, and the
 * ones that answer a question 1 (Q29BASE rects).
 */

#include "user32.h"

#include "gui_region.h"
#include "libk.h"
#include "process.h"

static bool read_rect(const RECT *from, RECT *out)
{
    return process_copy_in(out, from, sizeof(*out));
}

static BOOL write_rect(RECT *to, const RECT *rect)
{
    return process_copy_out(to, rect, sizeof(*rect)) ? TRUE : FALSE;
}

/* Windows 95's TRUE for a call that only writes a rectangle. */
static BOOL written(RECT *to, const RECT *rect)
{
    return write_rect(to, rect) ? (BOOL) -1 : FALSE;
}

BOOL WINAPI u32_SetRectEmpty(RECT *lprc)
{
    RECT empty = {0, 0, 0, 0};

    return written(lprc, &empty);
}

BOOL WINAPI u32_CopyRect(RECT *lprcDst, const RECT *lprcSrc)
{
    RECT rect;

    return read_rect(lprcSrc, &rect) ? written(lprcDst, &rect) : FALSE;
}

BOOL WINAPI u32_InflateRect(RECT *lprc, LONG dx, LONG dy)
{
    RECT rect;

    if (!read_rect(lprc, &rect)) {
        return FALSE;
    }
    rect.left -= dx;
    rect.top -= dy;
    rect.right += dx;
    rect.bottom += dy;

    return written(lprc, &rect);
}

BOOL WINAPI u32_OffsetRect(RECT *lprc, LONG dx, LONG dy)
{
    RECT rect;

    if (!read_rect(lprc, &rect)) {
        return FALSE;
    }
    rect = gui_rect_offset(rect, dx, dy);

    return written(lprc, &rect);
}

BOOL WINAPI u32_IsRectEmpty(const RECT *lprc)
{
    RECT rect;

    return !read_rect(lprc, &rect) || gui_rect_is_empty(rect) ? TRUE : FALSE;
}

BOOL WINAPI u32_EqualRect(const RECT *lprc1, const RECT *lprc2)
{
    RECT first;
    RECT second;

    return read_rect(lprc1, &first) && read_rect(lprc2, &second) && gui_rect_equal(first, second)
               ? TRUE
               : FALSE;
}

/* The answer is whether they meet; where they do not, the rectangle out is empty. */
BOOL WINAPI u32_IntersectRect(RECT *lprcDst, const RECT *lprcSrc1, const RECT *lprcSrc2)
{
    RECT first;
    RECT second;

    if (!read_rect(lprcSrc1, &first) || !read_rect(lprcSrc2, &second)) {
        return FALSE;
    }

    RECT meet = gui_rect_is_empty(first) || gui_rect_is_empty(second)
                    ? (RECT) {0, 0, 0, 0}
                    : gui_rect_intersect(first, second);

    return write_rect(lprcDst, &meet) && !gui_rect_is_empty(meet) ? TRUE : FALSE;
}

/* An empty rectangle adds nothing; two empty ones make an empty one and FALSE. */
BOOL WINAPI u32_UnionRect(RECT *lprcDst, const RECT *lprcSrc1, const RECT *lprcSrc2)
{
    RECT first;
    RECT second;

    if (!read_rect(lprcSrc1, &first) || !read_rect(lprcSrc2, &second)) {
        return FALSE;
    }

    RECT both = gui_rect_union(first, second);

    if (gui_rect_is_empty(both)) {
        both = (RECT) {0, 0, 0, 0};
    }

    return write_rect(lprcDst, &both) && !gui_rect_is_empty(both) ? TRUE : FALSE;
}

/*
 * What is left of the first rectangle once the second is taken away, which
 * can only be a rectangle when the second covers it whole along one axis
 * and reaches past one of its edges; otherwise the first comes back as it
 * was. Wholly covered, it is empty and the answer FALSE.
 */
BOOL WINAPI u32_SubtractRect(RECT *lprcDst, const RECT *lprcSrc1, const RECT *lprcSrc2)
{
    RECT rest;
    RECT taken;

    if (!read_rect(lprcSrc1, &rest) || !read_rect(lprcSrc2, &taken)) {
        return FALSE;
    }
    if (gui_rect_is_empty(rest)) {
        RECT empty = {0, 0, 0, 0};

        (void) write_rect(lprcDst, &empty);
        return FALSE;
    }

    RECT meet = gui_rect_intersect(rest, taken);

    if (!gui_rect_is_empty(meet)) {
        if (gui_rect_equal(meet, rest)) {
            RECT empty = {0, 0, 0, 0};

            (void) write_rect(lprcDst, &empty);
            return FALSE;
        }
        if (meet.left == rest.left && meet.right == rest.right) {
            if (meet.top == rest.top) {
                rest.top = meet.bottom;
            } else if (meet.bottom == rest.bottom) {
                rest.bottom = meet.top;
            }
        } else if (meet.top == rest.top && meet.bottom == rest.bottom) {
            if (meet.left == rest.left) {
                rest.left = meet.right;
            } else if (meet.right == rest.right) {
                rest.right = meet.left;
            }
        }
    }

    return write_rect(lprcDst, &rest);
}
