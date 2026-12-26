/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ScrollWindowEx and ScrollWindow (ADR-134): what can be seen of a window's
 * scroll rectangle inside the clip rectangle moves by dx, dy as pixels,
 * landing only inside the clip rectangle and only where the window can be
 * seen; what the move leaves uncovered is owed a paint, piece by piece, so
 * that only the children those pieces reach are owed one too. An update
 * already owed inside the scroll rectangle goes along, and is part of what
 * the call answers (Q30DRAW, scr_both, scr_covered and scr_pending). The
 * caret stays where it was (scr_caret).
 */

#include "user32.h"

#include "draw.h"
#include "gdi32.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_region.h"
#include "process.h"
#include "user32_internal.h"

/* What ScrollWindowEx answers: the kind of region left to paint. */
#define SCROLL_ERROR 0
#define SCROLL_NULLREGION 1
#define SCROLL_SIMPLEREGION 2
#define SCROLL_COMPLEXREGION 3

#define SW_SCROLLCHILDREN 0x0001U
#define SW_INVALIDATE 0x0002U
#define SW_ERASE 0x0004U

/* As many pieces as a copy is cut into before the whole area is owed instead (PROVISIONAL). */
#define SCROLL_PIECES 64U

typedef struct
{
    RECT pieces[SCROLL_PIECES];
    uint32_t count;
    bool overflowed;
} Pieces;

/* Each piece of the window's visible scroll rectangle where it lands, inside the clip and seen. */
static void landing_pieces(const GuiRegion *visible, RECT scroll, RECT clip, int32_t dx, int32_t dy,
                           Pieces *out)
{
    out->count = 0;
    out->overflowed = false;

    for (uint32_t from = 0; from < visible->count; from++) {
        RECT source = gui_rect_intersect(visible->rects[from], scroll);
        RECT target = gui_rect_intersect(gui_rect_offset(source, dx, dy), clip);

        for (uint32_t to = 0; !gui_rect_is_empty(target) && to < visible->count; to++) {
            RECT piece = gui_rect_intersect(target, visible->rects[to]);

            if (gui_rect_is_empty(piece)) {
                continue;
            }
            if (out->count == SCROLL_PIECES) {
                out->overflowed = true;
                return;
            }
            out->pieces[out->count++] = piece;
        }
    }
}

/* How far along the scroll a piece lands: the farthest is copied first, so no source is lost. */
static int32_t along(RECT piece, int32_t dx, int32_t dy)
{
    return piece.left * dx + piece.top * dy;
}

static void sort_pieces(Pieces *pieces, int32_t dx, int32_t dy)
{
    for (uint32_t index = 1; index < pieces->count; index++) {
        RECT held = pieces->pieces[index];
        uint32_t at = index;

        while (at > 0 && along(pieces->pieces[at - 1], dx, dy) < along(held, dx, dy)) {
            pieces->pieces[at] = pieces->pieces[at - 1];
            at--;
        }
        pieces->pieces[at] = held;
    }
}

static void copy_pieces(const Pieces *pieces, int32_t dx, int32_t dy)
{
    GfxSurface *surface = user32_surface();

    for (uint32_t index = 0; surface != NULL && index < pieces->count; index++) {
        RECT target = pieces->pieces[index];
        RECT source = gui_rect_offset(target, -dx, -dy);
        GuiRegion drawn;

        gui_region_init(&drawn, gui_rect_union(source, target));
        user32_draw_begin(&drawn);
        gfx_copy_rect(surface, gfx_rect(source.left, source.top, source.right, source.bottom), dx,
                      dy);
        user32_draw_end();
    }
}

/* What the copy did not cover of the scroll rectangle inside the clip: one rectangle or more. */
static uint32_t region_kind(const GuiRegion *left)
{
    if (gui_region_is_empty(left)) {
        return SCROLL_NULLREGION;
    }

    RECT bounds = gui_region_bounds(left);
    int32_t area = 0;

    for (uint32_t index = 0; index < left->count; index++) {
        RECT rect = left->rects[index];

        area += (rect.right - rect.left) * (rect.bottom - rect.top);
    }

    return area == (bounds.right - bounds.left) * (bounds.bottom - bounds.top)
               ? SCROLL_SIMPLEREGION
               : SCROLL_COMPLEXREGION;
}

/*
 * The children a scroll takes along: those in the scroll rectangle, or every
 * one when it is the client. Each is told WM_MOVE, and nothing more
 * (Q30DRAW, scr_children and scr_old).
 */
static void carry_children(const GuiCall *call, const GuiWindow *window, const RECT *scroll,
                           int32_t dx, int32_t dy)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList carried;

    gui_window_list_start(windows, &carried);
    for (uint32_t depth = 0;; depth++) {
        GuiWindow *child = gui_window_child_at(windows, window, depth);

        if (child == NULL) {
            break;
        }
        if (scroll == NULL || !gui_rect_is_empty(gui_rect_intersect(child->window, *scroll))) {
            user32_carry_window(child, dx, dy);
            gui_window_list_add(windows, &carried, child);
        }
    }

    for (uint32_t index = 0; index < carried.count; index++) {
        const GuiWindow *child = gui_window_list_at(windows, &carried, index);
        const GuiWindow *parent = child != NULL ? user32_window(child->parent) : NULL;

        if (parent != NULL) {
            uint32_t x = (uint32_t) (child->client.left - parent->client.left) & 0xFFFFU;
            uint32_t y = (uint32_t) (child->client.top - parent->client.top) & 0xFFFFU;

            user32_send(call, child->hwnd, WM_MOVE, 0, (y << 16) | x, NULL);
        }
    }
}

/*
 * A pending update inside the scroll rectangle goes along with what it
 * covered, in client coordinates; what it now owes that it did not before
 * is answered (Q30DRAW, scr_pending; a scroll by nothing answers nothing,
 * scr_complex).
 */
static RECT carry_update(GuiWindow *window, RECT scroll_client, int32_t dx, int32_t dy)
{
    RECT client = {0, 0, window->client.right - window->client.left,
                   window->client.bottom - window->client.top};
    RECT before = window->update;

    if (gui_rect_is_empty(before) ||
        !gui_rect_equal(gui_rect_intersect(before, scroll_client), before)) {
        return (RECT) {0, 0, 0, 0};
    }

    user32_update_offset(window, dx, dy);
    user32_update_clip(window, client);

    return gui_rect_subtract(window->update, before);
}

static bool read_rect(const RECT *pointer, RECT *out)
{
    return pointer == NULL || process_copy_in(out, pointer, sizeof(*out));
}

static uint32_t scroll_window(const GuiCall *call, DWORD hWnd, LONG dx, LONG dy,
                              const RECT *prcScroll, const RECT *prcClip, RECT *prcUpdate,
                              uint32_t update_region, DWORD flags)
{
    GuiWindow *window = user32_window(hWnd);

    if (window == NULL || window->owner_tid != call->context.tid) {
        return SCROLL_ERROR;
    }

    RECT client = {0, 0, window->client.right - window->client.left,
                   window->client.bottom - window->client.top};
    RECT scroll = client;
    RECT clip = client;

    if (!read_rect(prcScroll, &scroll) || !read_rect(prcClip, &clip)) {
        return SCROLL_ERROR;
    }
    scroll = gui_rect_intersect(scroll, client);
    clip = gui_rect_intersect(clip, client);

    int32_t left = window->client.left;
    int32_t top = window->client.top;
    /* Only what the clip rectangle holds of the scroll rectangle moves (Q30DRAW, scr_both). */
    RECT source = gui_rect_intersect(scroll, clip);
    RECT source_screen = gui_rect_offset(source, left, top);
    RECT clip_screen = gui_rect_offset(clip, left, top);
    static Pieces pieces;
    GuiRegion visible;
    GuiRegion uncovered;

    user32_visible(window, window->client, &visible);
    landing_pieces(&visible, source_screen, clip_screen, dx, dy, &pieces);
    gui_region_init(&uncovered, source_screen);
    if (!pieces.overflowed) {
        sort_pieces(&pieces, dx, dy);
        copy_pieces(&pieces, dx, dy);
        for (uint32_t index = 0; index < pieces.count; index++) {
            gui_region_subtract(&uncovered, pieces.pieces[index]);
        }
    }

    if ((flags & SW_SCROLLCHILDREN) != 0) {
        carry_children(call, window, prcScroll == NULL ? NULL : &source_screen, dx, dy);
        window = user32_window(hWnd);
        if (window == NULL) {
            return SCROLL_ERROR;
        }
    }

    RECT carried = carry_update(window, scroll, dx, dy);

    if (!gui_rect_is_empty(carried)) {
        gui_region_add(&uncovered, gui_rect_offset(carried, left, top));
    }

    uint32_t kind = region_kind(&uncovered);
    RECT owed = gui_rect_is_empty(gui_region_bounds(&uncovered))
                    ? (RECT) {0, 0, 0, 0}
                    : gui_rect_offset(gui_region_bounds(&uncovered), -left, -top);

    if ((flags & SW_INVALIDATE) != 0 && kind != SCROLL_NULLREGION) {
        for (uint32_t index = 0; index < uncovered.count; index++) {
            user32_invalidate(window, uncovered.rects[index], (flags & SW_ERASE) != 0,
                              (window->style & WS_CLIPCHILDREN) == 0);
        }
        user32_queue_changed(window->owner_tid);
    }
    if (prcUpdate != NULL) {
        (void) process_copy_out(prcUpdate, &owed, sizeof(owed));
    }
    if (update_region != 0 &&
        user32_region_from_pieces(update_region, uncovered.rects, uncovered.count)) {
        user32_region_offset(update_region, -left, -top);
    }

    return kind;
}

/* The pieces copied on the DC's own surface, the screen's or a memory DC's bitmap. */
static void copy_dc_pieces(const GuiDc *dc, const GuiRegion *visible, const Pieces *pieces,
                           int32_t dx, int32_t dy, RECT reach)
{
    GfxSurface *surface = user32_dc_surface(dc);

    user32_dc_drawing(dc, reach);
    if (surface == NULL) {
        return;
    }
    user32_dc_begin(dc, visible);
    for (uint32_t index = 0; index < pieces->count; index++) {
        RECT source = gui_rect_offset(pieces->pieces[index], -dx, -dy);

        gfx_copy_rect(surface, gfx_rect(source.left, source.top, source.right, source.bottom), dx,
                      dy);
    }
    user32_dc_end(dc, visible, reach);
}

/*
 * ScrollWindowEx's move on a DC: what the DC can reach of the scroll
 * rectangle inside the clip rectangle moves by dx, dy, landing only inside
 * the clip and where the DC draws; nothing is invalidated. A NULL rectangle is
 * the DC's whole reach. What the move left uncovered is a rectangle in the
 * DC's logical units and a region in its pixels (Q100SDC m_org).
 *
 * PROVISIONAL: no probe scrolls a DC whose units are not pixels. The
 * distances are taken as logical there, as the rectangles are.
 */
BOOL WINAPI u32_ScrollDC(DWORD hDC, LONG dx, LONG dy, const RECT *lprcScroll, const RECT *lprcClip,
                         DWORD hrgnUpdate, RECT *lprcUpdate)
{
    GuiCall call;
    BOOL done = FALSE;
    RECT scroll;
    RECT clip;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hDC);
    GuiRegion visible;

    if (dc != NULL && read_rect(lprcScroll, &scroll) && read_rect(lprcClip, &clip) &&
        user32_dc_visible(dc, dc->clip, &visible)) {
        RECT scroll_screen = lprcScroll != NULL ? gui_dc_screen_area(dc, scroll) : dc->clip;
        RECT clip_screen = gui_rect_intersect(
            lprcClip != NULL ? gui_dc_screen_area(dc, clip) : dc->clip, dc->clip);
        RECT source = gui_rect_intersect(scroll_screen, clip_screen);
        static Pieces pieces;
        GuiRegion uncovered;

        dx = gui_axis_device_distance(&dc->mapping.x, dx);
        dy = gui_axis_device_distance(&dc->mapping.y, dy);
        landing_pieces(&visible, source, clip_screen, dx, dy, &pieces);
        gui_region_init(&uncovered, source);
        if (!pieces.overflowed) {
            sort_pieces(&pieces, dx, dy);
            copy_dc_pieces(dc, &visible, &pieces, dx, dy,
                           gui_rect_union(source, gui_rect_offset(source, dx, dy)));
            for (uint32_t index = 0; index < pieces.count; index++) {
                gui_region_subtract(&uncovered, pieces.pieces[index]);
            }
        }

        RECT bounds = gui_region_bounds(&uncovered);
        RECT owed =
            gui_rect_is_empty(bounds) ? (RECT) {0, 0, 0, 0} : gui_dc_logical_rect(dc, bounds);
        uint32_t region = user32_region_object(hrgnUpdate);

        if (lprcUpdate != NULL) {
            (void) process_copy_out(lprcUpdate, &owed, sizeof(owed));
        }
        if (region != 0 && user32_region_from_pieces(region, uncovered.rects, uncovered.count)) {
            user32_region_offset(region, -dc->origin_x, -dc->origin_y);
        }
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

/* A region given is made what the scroll left to paint, in client coordinates. */
LONG WINAPI u32_ScrollWindowEx(DWORD hWnd, LONG dx, LONG dy, const RECT *prcScroll,
                               const RECT *prcClip, DWORD hrgnUpdate, RECT *prcUpdate, DWORD flags)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpScrollWindow);

    uint32_t kind = scroll_window(&call, hWnd, dx, dy, prcScroll, prcClip, prcUpdate,
                                  user32_region_object(hrgnUpdate), flags);

    gui_gateway_leave(&call);

    return (LONG) kind;
}

void user32_scroll_children(const GuiCall *call, uint32_t hwnd, int32_t dx, int32_t dy)
{
    (void) scroll_window(call, hwnd, dx, dy, NULL, NULL, NULL, 0,
                         SW_INVALIDATE | SW_ERASE | SW_SCROLLCHILDREN);
}

/*
 * The older call: what is uncovered is owed with an erase, and the children
 * go along when the whole client scrolls. Its answer is the kind of region
 * left, as ScrollWindowEx's is (Q30DRAW, scr_old and scr_old_rect).
 */
BOOL WINAPI u32_ScrollWindow(DWORD hWnd, LONG XAmount, LONG YAmount, const RECT *lpRect,
                             const RECT *lpClipRect)
{
    GuiCall call;
    uint32_t flags = SW_INVALIDATE | SW_ERASE | (lpRect == NULL ? SW_SCROLLCHILDREN : 0U);

    gui_gateway_enter(&call, GuiOpScrollWindow);

    uint32_t kind =
        scroll_window(&call, hWnd, XAmount, YAmount, lpRect, lpClipRect, NULL, 0, flags);

    gui_gateway_leave(&call);

    return (BOOL) kind;
}
