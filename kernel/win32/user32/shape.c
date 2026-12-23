/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SetWindowRgn and GetWindowRgn (ADR-672): a window with a shape shows, covers
 * and is clicked only where the shape has pixels (Q36RGN winrgn, Q113RGNA to
 * Q113RGNP). The window keeps a copy of the shape's rectangles, in its own
 * coordinates, so that they follow it and outlive the program's region
 * object. It takes that object too, as Windows 95 does: the object goes with
 * the next shape, or with the window, and until then GetWindowRgn answers
 * what the object holds (Q113RGNO: moved by the program, its new place).
 */

#include "user32.h"

#include "gdi32_internal.h"
#include "user32_internal.h"

/*
 * What a change of shape is told as: a frame changed in place, its client
 * neither moved nor sized (Q113RGNM).
 */
#define SHAPE_FLAGS                                                                                \
    (SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED |                  \
     SWP_NOCLIENTSIZE | SWP_NOCLIENTMOVE)

uint32_t user32_shape_at(const GuiWindow *window, RECT place)
{
    RECT whole = {0, 0, place.right - place.left, place.bottom - place.top};
    uint32_t region = user32_region_new();

    if (region == 0 || !user32_region_set_rect(region, whole) ||
        (window->shape_region != 0 &&
         !user32_region_combine(region, region, window->shape_region, GUI_RGN_AND))) {
        user32_region_free(region);
        return 0;
    }
    user32_region_offset(region, place.left, place.top);

    return region;
}

void user32_shape_forget(GuiWindow *window)
{
    user32_region_free(window->shape_region);
    window->shape_region = 0;
    window->shape = NULL;
    if (user32_region_object(window->shape_object) != 0) {
        gui_gdi_delete(&user32_desktop()->gdi, window->shape_object, false, user32_gdi_freed, NULL);
    }
    window->shape_object = 0;
}

void user32_shape_release_owner(uint32_t pid)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;

    for (GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        if (window->owner_pid == pid) {
            user32_shape_forget(window);
        }
    }
}

/* The region @p object given to the window, or none; the one it had goes, unless it is the same. */
static bool give_shape(GuiWindow *window, uint32_t object)
{
    const GuiRgn *shape = user32_region(user32_region_object(object));
    uint32_t region = 0;

    if (shape != NULL) {
        region = user32_region_new();
        if (region == 0 || !user32_region_copy_rgn(region, shape)) {
            user32_region_free(region);
            return false;
        }
    }
    if (window->shape_object == object) {
        window->shape_object = 0;
    }
    user32_shape_forget(window);
    window->shape_region = region;
    window->shape = user32_region(region);
    window->shape_object = object;

    return true;
}

/* Two regions combined into a new one; 0 when it cannot be had. */
static uint32_t combined(uint32_t a, uint32_t b, uint32_t mode)
{
    uint32_t region = user32_region_new();

    if (region != 0 && !user32_region_combine(region, a, b, mode)) {
        user32_region_free(region);
        return 0;
    }

    return region;
}

/* Whether any pixel of @p region shows as the window's. */
static bool shows(const GuiWindow *window, uint32_t region)
{
    const GuiRgn *looked_at = user32_region(region);
    GuiRegion visible;

    user32_visible(window, window->window, &visible);
    for (uint32_t index = 0; looked_at != NULL && index < visible.count; index++) {
        if (gui_rgn_overlaps(looked_at, visible.rects[index])) {
            return true;
        }
    }

    return false;
}

/*
 * The window itself drawn again where it is to be: its frame told of
 * @p told, which goes with the message, and its background erased, though it
 * may have none to erase (Q113RGNC, shape).
 */
static void draw_own(const GuiCall *call, GuiWindow *window, uint32_t told)
{
    uint32_t hwnd = window->hwnd;

    if (window->owner_tid != call->context.tid) {
        /* Its own thread draws what is owed, after the last message of this. */
        window->frame_dirty = true;
        window->frame_area = gui_rect_union(window->frame_area, user32_region(told)->box);
        user32_region_free(told);
        return;
    }

    uint32_t object = gui_gdi_create_region(&user32_desktop()->gdi, window->owner_pid, told);

    if (object == 0) {
        user32_region_free(told);
        object = USER32_NCPAINT_PART_REGION;
    }
    window->frame_whole = false;
    window->frame_dirty = false;
    window->frame_area = (RECT) {0, 0, 0, 0};
    user32_send(call, hwnd, WM_NCPAINT, object, 0, NULL);
    user32_frame_region_done(object);
    (void) user32_erase(call, hwnd);
}

/* The client a window gained is owed a paint. */
static void owe_gained(GuiWindow *window, uint32_t gained)
{
    const GuiRgn *more = user32_region(gained);

    for (uint32_t index = 0; index < more->count; index++) {
        user32_invalidate(window, more->rects[index], true, (window->style & WS_CLIPCHILDREN) == 0);
    }
}

/*
 * What changes on the screen as a window goes from one shape to another: the
 * window is told of all of both but the client it had and keeps, when any of
 * that shows, and then the windows below of what it no longer holds (Q113RGNM
 * and Q113RGNC, each region by its checksum). @p before and @p after are
 * freed, before any message is sent.
 */
static void repaint(const GuiCall *call, GuiWindow *window, uint32_t before, uint32_t after)
{
    uint32_t hwnd = window->hwnd;
    uint32_t kept = combined(before, after, GUI_RGN_AND);
    uint32_t told = combined(before, after, GUI_RGN_OR);
    uint32_t gained = combined(after, before, GUI_RGN_DIFF);
    uint32_t lost = combined(before, after, GUI_RGN_DIFF);
    bool made = kept != 0 && told != 0 && gained != 0 && lost != 0 &&
                user32_region_combine_rect(kept, window->client, GUI_RGN_AND) &&
                user32_region_combine(told, told, kept, GUI_RGN_DIFF);
    bool own = made && shows(window, told);

    if (own) {
        owe_gained(window, gained);
    }
    user32_region_free(before);
    user32_region_free(after);
    user32_region_free(kept);
    user32_region_free(gained);
    if (!own) {
        user32_region_free(told);
    }
    if (!made) {
        user32_region_free(lost);
        return;
    }

    user32_region_with_call(lost, true);
    if (own) {
        draw_own(call, window, told);
    }
    user32_uncover_region(call, lost, hwnd);
}

/*
 * A change of the frame in place, with a region (PROVISIONAL): the window is
 * asked, its frame calculated, the shape changed and drawn, and the window
 * told. What the window answers to WM_NCCALCSIZE is not taken (PROVISIONAL).
 */
static bool set_shape(const GuiCall *call, uint32_t hwnd, uint32_t object, bool redraw)
{
    uint32_t flags = SHAPE_FLAGS | (redraw ? 0U : SWP_NOREDRAW);

    user32_ask_in_place(call, hwnd, flags);

    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    bool shown = gui_window_shown(&user32_desktop()->windows, window);
    uint32_t before = user32_shape_at(window, window->window);
    bool given = give_shape(window, object);
    uint32_t after = user32_shape_at(window, window->window);

    if (given && shown && redraw && before != 0 && after != 0) {
        repaint(call, window, before, after);
    } else {
        user32_region_free(before);
        user32_region_free(after);
    }

    /* One that does not show is told nothing was drawn, as by any placement (Q113RGNM hidden). */
    user32_tell_in_place(call, hwnd, shown ? flags : flags | SWP_NOREDRAW);
    if (shown) {
        user32_pointer_moved_under();
    }

    return given;
}

/* A handle that names no region is refused, and the shape stays (PROVISIONAL). */
LONG WINAPI u32_SetWindowRgn(DWORD hWnd, DWORD hRgn, BOOL bRedraw)
{
    GuiCall call;
    LONG set = 0;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && !window->destroy_told && (hRgn == 0 || user32_region_object(hRgn) != 0) &&
        set_shape(&call, hWnd, hRgn, bRedraw != FALSE)) {
        set = 1;
    }

    gui_gateway_leave(&call);

    return set;
}

LONG WINAPI u32_GetWindowRgn(DWORD hWnd, DWORD hRgn)
{
    GuiCall call;
    LONG kind = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    uint32_t into = user32_region_object(hRgn);

    if (window != NULL && window->shape != NULL && into != 0) {
        const GuiRgn *object = user32_region(user32_region_object(window->shape_object));
        const GuiRgn *shape = object != NULL ? object : window->shape;

        if (user32_region_copy_rgn(into, shape)) {
            kind = (LONG) gui_rgn_type(shape);
        }
    }

    gui_gateway_leave(&call);

    return kind;
}
